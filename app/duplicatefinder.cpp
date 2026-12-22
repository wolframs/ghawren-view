/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "duplicatefinder.h"
#include <KLocalizedString>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <algorithm>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <functional>
#include <numeric>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <tuple>
#include <unistd.h>
namespace Gwenview
{
namespace
{
// czkawka picks the files for its similarity searches itself; its search
// for identical files takes every kind unless told.
const QStringList &mediaExtensions()
{
    static const QStringList extensions = QStringLiteral(
                                              "mp4,m4v,mkv,avi,mov,webm,flv,wmv,mpeg,mpg,mpe,m2ts,mts,vob,3gp,3g2,f4v,qt,ogv,rm,rmvb,asf,divx,mxf,gifv,"
                                              "jpg,jpeg,jpe,jfif,png,apng,gif,bmp,tiff,tif,tga,webp,jxl,avif,heif,heic,hif,svg,psd,xcf,kra,"
                                              "dng,cr2,cr3,nef,arw,raf,orf,rw2,pef,srw")
                                              .split(QLatin1Char(','));
    return extensions;
}
// Largest difference czkawka still calls similar. Measured with 12.0.2 on
// 198 real clips: at 10 every re-encoded, halved copy was found and nothing
// else; 12 grouped 6 pairs of the originals with each other, 15 dozens.
int videoTolerance(DuplicateSearch::Closeness closeness)
{
    return closeness == DuplicateSearch::Strict ? 5 : closeness == DuplicateSearch::Loose ? 12 : 10;
}
// For 16×16 hashes, out of 40.
int pictureDifference(DuplicateSearch::Closeness closeness)
{
    return closeness == DuplicateSearch::Strict ? 5 : closeness == DuplicateSearch::Loose ? 20 : 10;
}
// The folders as czkawka should walk them: no symlinks, so one file never
// shows up under two names, and none inside another.
QStringList searchRoots(const DuplicateSearch &search)
{
    QStringList roots;
    for (const QUrl &folder : search.folders) {
        const QString path = folder.isLocalFile() ? QFileInfo(folder.toLocalFile()).canonicalFilePath() : QString();
        if (!path.isEmpty() && QFileInfo(path).isDir() && !roots.contains(path))
            roots.append(path);
    }
    if (!search.subfolders)
        return roots;
    QStringList top;
    for (const QString &path : std::as_const(roots))
        if (std::none_of(roots.cbegin(), roots.cend(), [&path](const QString &other) {
                return other != path && path.startsWith(other.endsWith(QLatin1Char('/')) ? other : other + QLatin1Char('/'));
            }))
            top.append(path);
    return top;
}
// Names a browser or file manager gives the second copy: "clip (1).mp4",
// "clip - Copy.mp4", "clip (Kopie).mp4".
bool looksLikeACopy(const DuplicateFile &file)
{
    static const QRegularExpression pattern(QStringLiteral("(\\(\\d+\\)|\\bcopy( \\d+)?\\)?|\\bkopie( \\d+)?\\)?)$"), QRegularExpression::CaseInsensitiveOption);
    return pattern.match(QFileInfo(file.url.path()).completeBaseName().trimmed()).hasMatch();
}
// Which of two equally good files to keep.
bool preferred(const DuplicateFile &a, const DuplicateFile &b)
{
    const auto rank = [](const DuplicateFile &file) {
        const QString name = file.url.fileName();
        return std::make_tuple(looksLikeACopy(file), file.modified, name.size(), file.url.path());
    };
    return rank(a) < rank(b);
}
bool sameBytes(const DuplicateFile &a, const DuplicateFile &b)
{
    return !a.hash.isEmpty() && a.hash == b.hash;
}
// A cut or a longer version is not a spare copy, however alike it looks.
bool sameLength(const DuplicateFile &a, const DuplicateFile &b)
{
    if (sameBytes(a, b))
        return true;
    if ((a.seconds > 0) != (b.seconds > 0))
        return false;
    return qAbs(a.seconds - b.seconds) <= qMax(1.0, 0.02 * qMax(a.seconds, b.seconds));
}
}
bool DuplicateFile::isUnchanged() const
{
    const QFileInfo info(url.toLocalFile());
    return info.isFile() && info.size() == size && info.lastModified().toSecsSinceEpoch() == modified;
}
DuplicateFinder::DuplicateFinder(QObject *parent)
    : QObject(parent)
{
}
DuplicateFinder::~DuplicateFinder()
{
    if (mProcess) {
        mProcess->disconnect(this);
        interrupt();
        // Its progress is no longer read, which must not hold it up.
        closeTerminal();
        if (!mProcess->waitForFinished(2000))
            mProcess->kill();
        mProcess->waitForFinished(1000);
    }
    closeTerminal();
}
QString DuplicateFinder::program()
{
    const QString name = QStringLiteral("czkawka_cli");
    const QString beside = QStandardPaths::findExecutable(name, {QCoreApplication::applicationDirPath()});
    return beside.isEmpty() ? QStandardPaths::findExecutable(name) : beside;
}
QString DuplicateFinder::stepText() const
{
    switch (mStep) {
    case Videos:
        return i18n("Comparing videos");
    case Pictures:
        return i18n("Comparing pictures");
    case Identical:
        break;
    }
    return i18n("Looking for identical files");
}
void DuplicateFinder::start(const DuplicateSearch &search)
{
    if (mProcess)
        return;
    mSearch = search;
    mFound.clear();
    mStopping = false;
    if (program().isEmpty()) {
        Q_EMIT failed(i18n("czkawka_cli, which does the comparing, is not installed. Run scripts/fetch-czkawka.sh in Ghawren View's source folder."));
        return;
    }
    if (searchRoots(search).isEmpty()) {
        Q_EMIT failed(i18n("Choose at least one folder on this computer to search"));
        return;
    }
    mSteps = {Identical};
    if (search.similarVideos) {
        for (const QString &tool : {QStringLiteral("ffmpeg"), QStringLiteral("ffprobe")})
            if (QStandardPaths::findExecutable(tool).isEmpty()) {
                Q_EMIT failed(i18n("%1 is not installed; comparing videos needs it", tool));
                return;
            }
        mSteps.append(Videos);
    }
    if (search.similarPictures)
        mSteps.append(Pictures);
    mResults = std::make_unique<QTemporaryDir>();
    if (!mResults->isValid()) {
        Q_EMIT failed(mResults->errorString());
        return;
    }
    startNext();
}
void DuplicateFinder::startNext()
{
    mStep = mSteps.takeFirst();
    mResultFile = mResults->filePath(QStringLiteral("%1.json").arg(int(mStep)));
    QStringList arguments;
    switch (mStep) {
    case Identical:
        arguments << QStringLiteral("dup") << QStringLiteral("--minimal-file-size") << QStringLiteral("1") << QStringLiteral("--allowed-extensions")
                  << mediaExtensions().join(QLatin1Char(','));
        break;
    case Videos:
        arguments << QStringLiteral("video") << QStringLiteral("--minimal-file-size") << QStringLiteral("1") << QStringLiteral("--tolerance")
                  << QString::number(videoTolerance(mSearch.closeness));
        break;
    case Pictures:
        // czkawka's own default filter, Nearest, misses most resized
        // copies: of 37 pictures with three smaller versions each it found
        // 3 complete sets where Lanczos3 found 33, neither mixing pictures.
        arguments << QStringLiteral("image") << QStringLiteral("--minimal-file-size") << QStringLiteral("1024") << QStringLiteral("--image-filter")
                  << QStringLiteral("Lanczos3") << QStringLiteral("--max-difference") << QString::number(pictureDifference(mSearch.closeness));
        break;
    }
    for (const QString &root : searchRoots(mSearch))
        arguments << QStringLiteral("--directories") << root;
    for (const QString &trash : {QStringLiteral("*/.Trash-*/*"), QStringLiteral("*/.Trash/*"), QStringLiteral("*/share/Trash/*")})
        arguments << QStringLiteral("--excluded-items") << trash;
    if (!mSearch.subfolders)
        arguments << QStringLiteral("--not-recursive");
    arguments << QStringLiteral("--ignore-error-code-on-found") << QStringLiteral("--do-not-print-results") << QStringLiteral("-C") << mResultFile;

    mProcess = new QProcess(this);
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/czkawka");
    QDir().mkpath(cache);
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("CZKAWKA_CACHE_PATH"), cache);
    environment.insert(QStringLiteral("CZKAWKA_CONFIG_PATH"), cache);
    environment.insert(QStringLiteral("TERM"), QStringLiteral("xterm"));
    mProcess->setProcessEnvironment(environment);
    mProcess->setStandardInputFile(QProcess::nullDevice());
    mProcess->setStandardErrorFile(QProcess::nullDevice());
    openTerminal();
    mProcess->setChildProcessModifier([terminal = mTerminalChild] {
        if (terminal >= 0)
            ::dup2(terminal, STDERR_FILENO);
        // Players and the desktop come first.
        ::setpriority(PRIO_PROCESS, 0, 10);
        ::prctl(PR_SET_PDEATHSIG, SIGINT);
    });
    connect(mProcess, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        stepDone(exitCode, status != QProcess::NormalExit);
    });
    connect(mProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        // Every other error still ends in finished().
        if (error == QProcess::FailedToStart) {
            const QString reason = mProcess->errorString();
            end();
            Q_EMIT failed(i18n("czkawka_cli did not start: %1", reason));
        }
    });
    Q_EMIT progress(i18n("%1…", stepText()), -1);
    mProcess->start(program(), arguments);
    if (mTerminalChild >= 0) {
        ::close(mTerminalChild);
        mTerminalChild = -1;
    }
}
void DuplicateFinder::stop()
{
    if (!mProcess || mStopping)
        return;
    mStopping = true;
    // As Ctrl+C would: it saves its cache and ends.
    interrupt();
}
void DuplicateFinder::interrupt()
{
    // Never kill(0, …), which would reach this program too.
    if (const qint64 pid = mProcess->processId(); pid > 0)
        ::kill(pid_t(pid), SIGINT);
}
void DuplicateFinder::end()
{
    closeTerminal();
    if (mProcess) {
        mProcess->disconnect(this);
        mProcess->deleteLater();
        mProcess = nullptr;
    }
    mSteps.clear();
    mResults.reset();
}
void DuplicateFinder::stepDone(int exitCode, bool crashed)
{
    // A stopped search leaves an empty result that says nothing.
    if (mStopping) {
        end();
        Q_EMIT stopped();
        return;
    }
    QFile file(mResultFile);
    QByteArray json;
    if (!crashed && exitCode == 0 && file.open(QIODevice::ReadOnly))
        json = file.readAll();
    if (json.isEmpty() || QJsonDocument::fromJson(json).isNull()) {
        const QString output = QString::fromUtf8(mProcess->readAllStandardOutput()).trimmed().right(400);
        const QString step = stepText();
        end();
        Q_EMIT failed(i18n("%1 failed (czkawka_cli ended with code %2). %3", step, exitCode, output));
        return;
    }
    mFound += parse(json);
    closeTerminal();
    mProcess->disconnect(this);
    mProcess->deleteLater();
    mProcess = nullptr;
    if (!mSteps.isEmpty()) {
        startNext();
        return;
    }
    const QList<DuplicateGroup> groups = merged(mFound);
    end();
    Q_EMIT finished(groups);
}
void DuplicateFinder::openTerminal()
{
    mTerminalText.clear();
    mTerminal = ::posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC | O_NONBLOCK);
    if (mTerminal < 0)
        return;
    char name[64];
    if (::grantpt(mTerminal) == 0 && ::unlockpt(mTerminal) == 0 && ::ptsname_r(mTerminal, name, sizeof name) == 0)
        mTerminalChild = ::open(name, O_RDWR | O_NOCTTY | O_CLOEXEC);
    if (mTerminalChild < 0) {
        // The search works without; only the numbers are missing.
        closeTerminal();
        return;
    }
    winsize size{};
    size.ws_row = 24;
    size.ws_col = 160;
    ::ioctl(mTerminal, TIOCSWINSZ, &size);
    mTerminalReady = new QSocketNotifier(mTerminal, QSocketNotifier::Read, this);
    connect(mTerminalReady, &QSocketNotifier::activated, this, &DuplicateFinder::readTerminal);
}
void DuplicateFinder::closeTerminal()
{
    if (mTerminalReady) {
        // Possibly called from its own signal.
        mTerminalReady->setEnabled(false);
        mTerminalReady->deleteLater();
        mTerminalReady = nullptr;
    }
    for (int *end : {&mTerminal, &mTerminalChild})
        if (*end >= 0) {
            ::close(*end);
            *end = -1;
        }
}
void DuplicateFinder::readTerminal()
{
    char buffer[4096];
    ssize_t count;
    while ((count = ::read(mTerminal, buffer, sizeof buffer)) > 0)
        mTerminalText += QString::fromUtf8(buffer, count);
    if (count == 0 || (errno != EAGAIN && errno != EINTR)) {
        // The child closed its end.
        mTerminalReady->setEnabled(false);
        return;
    }
    // "Hashed 12/198 videos [===>      ]", redrawn in place, the numbers
    // wrapped in direction marks.
    static const QRegularExpression marks(QStringLiteral("[\\x{2066}-\\x{2069}]"));
    static const QRegularExpression bar(QStringLiteral("(\\d+)/(\\d+)[^\\[\\r\\n]*\\[[=> ]*\\]"));
    mTerminalText.remove(marks);
    int done = -1, total = 0;
    qsizetype seen = 0;
    for (auto match = bar.globalMatch(mTerminalText); match.hasNext();) {
        const auto one = match.next();
        done = one.captured(1).toInt();
        total = one.captured(2).toInt();
        seen = one.capturedEnd();
    }
    mTerminalText = mTerminalText.mid(seen).right(1000);
    if (done < 0 || total <= 0 || mStopping)
        return;
    Q_EMIT progress(i18n("%1: %2 of %3", stepText(), done, total), int(100.0 * done / total));
}
QList<DuplicateGroup> DuplicateFinder::parse(const QByteArray &json)
{
    const QJsonDocument document = QJsonDocument::fromJson(json);
    // Similar files: a list of groups. Identical ones: groups by file size.
    QJsonArray lists;
    if (document.isArray()) {
        lists = document.array();
    } else {
        const QJsonObject sizes = document.object();
        for (const QJsonValue &size : sizes)
            for (const QJsonValue &group : size.toArray())
                lists.append(group);
    }
    QList<DuplicateGroup> groups;
    for (const QJsonValue &list : std::as_const(lists)) {
        DuplicateGroup group;
        for (const QJsonValue &value : list.toArray()) {
            const QJsonObject entry = value.toObject();
            DuplicateFile file;
            const QString path = entry.value(QLatin1String("path")).toString();
            if (path.isEmpty())
                continue;
            file.url = QUrl::fromLocalFile(path);
            file.size = entry.value(QLatin1String("size")).toInteger();
            file.modified = entry.value(QLatin1String("modified_date")).toInteger();
            file.hash = entry.value(QLatin1String("hash")).toString();
            file.dimensions = QSize(entry.value(QLatin1String("width")).toInt(), entry.value(QLatin1String("height")).toInt());
            file.seconds = entry.value(QLatin1String("duration")).toDouble();
            group.append(file);
        }
        if (group.size() > 1)
            groups.append(group);
    }
    return groups;
}
QList<DuplicateGroup> DuplicateFinder::merged(const QList<DuplicateGroup> &groups)
{
    DuplicateGroup files;
    QList<int> parents;
    QHash<QUrl, int> known;
    const std::function<int(int)> root = [&parents](int index) {
        while (parents[index] != index)
            index = parents[index] = parents[parents[index]];
        return index;
    };
    for (const DuplicateGroup &group : groups) {
        int first = -1;
        for (const DuplicateFile &file : group) {
            auto place = known.constFind(file.url);
            if (place == known.constEnd()) {
                place = known.insert(file.url, files.size());
                parents.append(files.size());
                files.append(file);
            } else {
                // Each search knows something the others do not.
                DuplicateFile &same = files[*place];
                if (same.hash.isEmpty())
                    same.hash = file.hash;
                if (same.dimensions.isEmpty())
                    same.dimensions = file.dimensions;
                if (same.seconds <= 0)
                    same.seconds = file.seconds;
            }
            if (first < 0)
                first = root(*place);
            else
                parents[root(*place)] = root(first);
        }
    }
    QHash<int, int> positions;
    QList<DuplicateGroup> result;
    for (int i = 0; i < files.size(); ++i) {
        const int top = root(i);
        const auto place = positions.constFind(top);
        if (place == positions.constEnd()) {
            positions.insert(top, result.size());
            result.append({files[i]});
        } else {
            result[*place].append(files[i]);
        }
    }
    // The most to gain first; the best file first in each group.
    const auto spare = [](const DuplicateGroup &group) {
        qint64 sum = 0, biggest = 0;
        for (const DuplicateFile &file : group) {
            sum += file.size;
            biggest = qMax(biggest, file.size);
        }
        return sum - biggest;
    };
    for (DuplicateGroup &group : result)
        std::stable_sort(group.begin(), group.end(), [](const DuplicateFile &a, const DuplicateFile &b) {
            return a.size != b.size ? a.size > b.size : preferred(a, b);
        });
    std::stable_sort(result.begin(), result.end(), [&spare](const DuplicateGroup &a, const DuplicateGroup &b) {
        return spare(a) > spare(b);
    });
    return result;
}
bool DuplicateFinder::isIdentical(const DuplicateGroup &group)
{
    return !group.isEmpty() && std::all_of(group.cbegin(), group.cend(), [&group](const DuplicateFile &file) {
        return sameBytes(file, group.first());
    });
}
QList<bool> DuplicateFinder::marks(const DuplicateGroup &group, Keep keep, const QUrl &folder)
{
    QList<bool> marked(group.size(), false);
    if (group.size() < 2)
        return marked;
    if (keep == Keep::OneOfIdentical) {
        for (int i = 0; i < group.size(); ++i)
            for (int other = 0; other < group.size(); ++other)
                if (other != i && sameBytes(group[i], group[other]) && preferred(group[other], group[i]))
                    marked[i] = true;
        return marked;
    }
    if (keep == Keep::InFolder) {
        const QUrl inside = QUrl::fromLocalFile(QFileInfo(folder.toLocalFile()).canonicalFilePath());
        QList<int> staying;
        for (int i = 0; i < group.size(); ++i)
            if (inside.isParentOf(group[i].url))
                staying.append(i);
        for (int i = 0; i < group.size(); ++i)
            marked[i] = !staying.contains(i) && std::any_of(staying.cbegin(), staying.cend(), [&group, i](int stays) {
                return sameLength(group[i], group[stays]);
            });
        return marked;
    }
    const auto better = [keep](const DuplicateFile &a, const DuplicateFile &b) {
        const auto pixels = [](const DuplicateFile &file) {
            return qint64(file.dimensions.width()) * file.dimensions.height();
        };
        if (keep == Keep::BestQuality && pixels(a) != pixels(b))
            return pixels(a) > pixels(b);
        if (keep == Keep::Newest && a.modified != b.modified)
            return a.modified > b.modified;
        if (keep == Keep::Oldest && a.modified != b.modified)
            return a.modified < b.modified;
        if (a.size != b.size)
            return a.size > b.size;
        return preferred(a, b);
    };
    int best = 0;
    for (int i = 1; i < group.size(); ++i)
        if (better(group[i], group[best]))
            best = i;
    for (int i = 0; i < group.size(); ++i)
        marked[i] = i != best && sameLength(group[i], group[best]);
    return marked;
}
}
#include "moc_duplicatefinder.cpp"
