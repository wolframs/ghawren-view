/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "sortoperations.h"
#include <KIO/CopyJob>
#include <KIO/DeleteOrTrashJob>
#include <KIO/DropJob>
#include <KIO/FileUndoManager>
#include <KIO/JobUiDelegate>
#include <KIO/Paste>
#include <KIO/PasteJob>
#include <KIO/SimpleJob>
#include <KJobWidgets>
#include <KLocalizedString>
#include <KMountPoint>
#include <KNewFileMenu>
#include <kio_version.h>
#include <KUrlMimeData>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QMimeData>
#include <QStorageInfo>
#include <QTimer>
#include <QWidget>
#include <memory>
#include <sys/stat.h>
#include <unistd.h>
namespace Gwenview
{
namespace
{
QUrl parentOf(const QUrl &url)
{
    return url.adjusted(QUrl::StripTrailingSlash).adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
}
bool sameUrl(const QUrl &a, const QUrl &b)
{
    return a.matches(b, QUrl::StripTrailingSlash);
}
bool hasAncestorIn(const QUrl &url, const QSet<QUrl> &ancestors)
{
    QUrl current = url.adjusted(QUrl::StripTrailingSlash);
    for (;;) {
        const QUrl parent = parentOf(current);
        if (sameUrl(parent, current) || parent.path().size() >= current.path().size())
            return false;
        if (ancestors.contains(parent))
            return true;
        current = parent;
    }
}
// Entries whose ancestor is not also listed: a moved folder stands for its contents.
QList<QUrl> topLevel(const QList<QUrl> &urls)
{
    if (urls.size() <= 1)
        return urls;
    QSet<QUrl> all;
    all.reserve(urls.size());
    for (const QUrl &url : urls)
        all.insert(url.adjusted(QUrl::StripTrailingSlash));
    QList<QUrl> result;
    for (const QUrl &url : urls)
        if (!hasAncestorIn(url, all))
            result.append(url);
    return result;
}
QString folderName(const QUrl &folder)
{
    const QString name = folder.adjusted(QUrl::StripTrailingSlash).fileName();
    return name.isEmpty() ? folder.toDisplayString(QUrl::PreferLocalFile) : name;
}
// "clip.mp4" for one file, "3 files" for more.
QString what(const QList<QUrl> &urls)
{
    return urls.size() == 1 ? urls.first().adjusted(QUrl::StripTrailingSlash).fileName() : i18np("%1 file", "%1 files", urls.size());
}
// Whether the file system answered. Only local files can be checked cheaply.
bool present(const QUrl &url)
{
    return !url.isLocalFile() || QFileInfo::exists(url.toLocalFile());
}
QStorageInfo storageFor(const QUrl &url)
{
    if (!url.isLocalFile())
        return {};
    const QString local = url.toLocalFile();
    if (local.isEmpty())
        return {};
    QString path = QDir::cleanPath(QFileInfo(local).absolutePath());
    while (!path.isEmpty() && !QFileInfo(path).isDir()) {
        const QString parent = QFileInfo(path).path();
        if (parent == path)
            break;
        path = parent;
    }
    return QFileInfo(path).isDir() ? QStorageInfo(path) : QStorageInfo();
}
KIO::FileUndoManager *undoManager()
{
    return KIO::FileUndoManager::self();
}
}
SortOperations::SortOperations(QWidget *window)
    : QObject(window)
    , mWindow(window)
{
    // FileUndoManager adds a command in the slot it connected to a job's
    // result, ahead of this class's own slot for that job. What it just added
    // is known for the rest of that delivery only.
    connect(undoManager(), &KIO::FileUndoManager::jobRecordingFinished, this, [this] {
        mJustRecorded = undoManager()->currentCommandSerialNumber();
        mRedoSerials.clear();
        QTimer::singleShot(0, this, [this] {
            mJustRecorded = 0;
        });
        Q_EMIT undoChanged();
    });
    connect(undoManager(), &KIO::FileUndoManager::undoAvailable, this, &SortOperations::undoChanged);
    connect(undoManager(), &KIO::FileUndoManager::undoTextChanged, this, &SortOperations::undoChanged);
    connect(undoManager(), &KIO::FileUndoManager::redoAvailable, this, &SortOperations::undoChanged);
    connect(undoManager(), &KIO::FileUndoManager::redoTextChanged, this, &SortOperations::undoChanged);
    // An Undo that worked puts its command on the redo stack, a Redo on the
    // undo stack; one that failed puts it nowhere, yet still reports finishing.
    connect(undoManager(), &KIO::FileUndoManager::redoTextChanged, this, [this] {
        if (mUndoing)
            mStepWorked = true;
    });
    connect(undoManager(), &KIO::FileUndoManager::undoTextChanged, this, [this] {
        if (mRedoing)
            mStepWorked = true;
    });
    connect(undoManager(), &KIO::FileUndoManager::undoJobFinished, this, [this] {
        mStepping.clear();
        if (mUndoing && !mStepWorked) {
            mUndoing = 0;
            Q_EMIT notice(i18n("Undo did not finish; nothing more was changed"));
        } else if (mRedoing && !mStepWorked) {
            mRedoing = false;
            // Its command is gone from KIO's redo stack too.
            if (!mRedoSerials.isEmpty())
                mRedoSerials.removeLast();
            Q_EMIT notice(i18n("Redo did not finish"));
        } else if (mUndoing) {
            const Record record = mHistory.value(mUndoing);
            mRedoSerials.append(mUndoing);
            mUndoing = 0;
            UrlMoves back;
            QList<QUrl> returned;
            for (const auto &[from, to] : record.moves)
                if (present(from)) {
                    back.append({to, from});
                    returned.append(from);
                }
            for (const QUrl &url : record.restoredByUndo)
                if (present(url))
                    returned.append(url);
            if (!back.isEmpty())
                Q_EMIT moved(back);
            QList<QUrl> deleted;
            for (const QUrl &copy : record.copies)
                if (!present(copy))
                    deleted.append(copy);
            if (!deleted.isEmpty())
                Q_EMIT removed(deleted);
            returned = topLevel(returned);
            if (!returned.isEmpty())
                Q_EMIT created(returned);
            Q_EMIT notice(returned.isEmpty() ? i18n("Undone") : i18n("Undone: %1 back where it was", what(returned)));
        } else if (mRedoing) {
            mRedoing = false;
            const quint64 serial = mRedoSerials.isEmpty() ? 0 : mRedoSerials.takeLast();
            const Record record = mHistory.value(serial);
            UrlMoves again;
            QSet<QUrl> sources;
            sources.reserve(record.moves.size());
            for (const auto &move : record.moves)
                if (present(move.second)) {
                    again.append(move);
                    sources.insert(move.first.adjusted(QUrl::StripTrailingSlash));
                }
            if (!again.isEmpty())
                Q_EMIT moved(again);
            QList<QUrl> arrived;
            bool renames = true;
            for (const auto &move : std::as_const(again)) {
                if (hasAncestorIn(move.first, sources))
                    continue;
                arrived.append(move.second);
                renames = renames && sameUrl(parentOf(move.first), parentOf(move.second));
            }
            // A renamed file is selected under its name again.
            if (!arrived.isEmpty() && renames)
                Q_EMIT created(arrived);
            QList<QUrl> trashed;
            for (const QUrl &url : record.restoredByUndo)
                if (!present(url))
                    trashed.append(url);
            if (!trashed.isEmpty())
                Q_EMIT removed(trashed);
            Q_EMIT notice(i18n("Redone"));
        }
        Q_EMIT busyChanged();
        Q_EMIT progressChanged();
        Q_EMIT undoChanged();
    });
}
SortOperations::~SortOperations()
{
    // Running jobs finish on their own; their windows may be gone.
    for (auto it = mJobs.cbegin(); it != mJobs.cend(); ++it)
        it.key()->disconnect(this);
}
QString SortOperations::nameProblem(const QString &name)
{
    if (name.trimmed().isEmpty())
        return i18n("A name cannot be empty.");
    if (name == QLatin1String(".") || name == QLatin1String(".."))
        return i18n("\"%1\" is not allowed as a name.", name);
    if (name.contains(QLatin1Char('/')))
        return i18n("A name cannot contain \"/\".");
    return {};
}
QUrl SortOperations::relocated(const QUrl &url, const UrlMoves &moves)
{
    for (const auto &[from, to] : moves)
        if (sameUrl(from, url))
            return to;
    // Inside a moved folder: the deepest moved folder decides.
    const std::pair<QUrl, QUrl> *best = nullptr;
    for (const auto &move : moves)
        if (move.first.isParentOf(url) && (!best || best->first.isParentOf(move.first)))
            best = &move;
    if (!best)
        return url;
    QUrl result = best->second.adjusted(QUrl::StripTrailingSlash);
    const QString base = best->first.adjusted(QUrl::StripTrailingSlash).path();
    result.setPath(result.path() + url.path().mid(base.size()));
    return result;
}
bool SortOperations::onDifferentDisk(const QUrl &from, const QUrl &to)
{
    const QStorageInfo fromStorage = storageFor(from);
    const QStorageInfo toStorage = storageFor(to);
    return fromStorage.isValid() && toStorage.isValid()
        && (fromStorage.device() != toStorage.device() || fromStorage.rootPath() != toStorage.rootPath());
}
bool SortOperations::hasTrash(const QUrl &url)
{
    // The steps KIO's trash takes, with its own mount lookup. For a share
    // mounted by systemd on first use that finds the autofs entry at the
    // same path, and KIO keeps no trash there (6.24).
    const KMountPoint::Ptr mount = KMountPoint::currentMountPoints().findByPath(url.toLocalFile());
    struct stat home;
    if (!mount || ::stat(QFile::encodeName(QDir::homePath()).constData(), &home) != 0)
        return false;
    // Files on the disk of the home folder go to the trash there.
    if (mount->deviceId() == home.st_dev)
        return true;
#if KIO_VERSION >= QT_VERSION_CHECK(6, 24, 0)
    if (mount->isPseudoFs() && !mount->isEncryptedFs())
        return false;
#endif
    const QByteArray root = QFile::encodeName(mount->mountPoint());
    struct stat shared;
    if (::lstat((root + "/.Trash").constData(), &shared) == 0 && S_ISDIR(shared.st_mode) && (shared.st_mode & S_ISVTX)
        && ::access((root + "/.Trash").constData(), W_OK) == 0)
        return true;
    const QByteArray own = root + "/.Trash-" + QByteArray::number(::getuid());
    struct stat trash;
    if (::lstat(own.constData(), &trash) == 0)
        return S_ISDIR(trash.st_mode) && ::access(own.constData(), W_OK | X_OK) == 0;
    // KIO makes the folder when it is first needed; see whether it could.
    if (::mkdir(own.constData(), 0700) != 0)
        return false;
    ::rmdir(own.constData());
    return true;
}
bool SortOperations::touchesRunningWork(const QUrl &url) const
{
    for (auto it = mJobs.cbegin(); it != mJobs.cend(); ++it) {
        for (const QUrl &busy : it->busy)
            if (sameUrl(busy, url) || busy.isParentOf(url) || url.isParentOf(busy))
                return true;
        if (it->target.isValid() && (sameUrl(it->target, url) || url.isParentOf(it->target)))
            return true;
        for (const QUrl &source : it->reading)
            if (sameUrl(source, url) || source.isParentOf(url) || url.isParentOf(source))
                return true;
    }
    for (const QUrl &stepping : mStepping)
        if (sameUrl(stepping, url) || stepping.isParentOf(url) || url.isParentOf(stepping))
            return true;
    return false;
}
bool SortOperations::folderOnItsWay(const QUrl &folder)
{
    if (!isBusy(folder))
        return false;
    Q_EMIT notice(i18n("%1 is on its way somewhere; wait until it has arrived", folderName(folder)));
    return true;
}
bool SortOperations::isBusy(const QUrl &url) const
{
    for (const QUrl &stepping : mStepping)
        if (sameUrl(stepping, url) || stepping.isParentOf(url))
            return true;
    if (mBusy.contains(url.adjusted(QUrl::StripTrailingSlash)))
        return true;
    return std::any_of(mBusy.cbegin(), mBusy.cend(), [&url](const QUrl &busy) {
        return busy.isParentOf(url);
    });
}
QList<QUrl> SortOperations::usable(const QList<QUrl> &urls, const QUrl &folder, bool moving)
{
    if (folderOnItsWay(folder))
        return {};
    QList<QUrl> result;
    int busy = 0, here = 0;
    QString intoItself;
    for (const QUrl &url : urls) {
        if (touchesRunningWork(url)) {
            ++busy;
        } else if (moving && sameUrl(parentOf(url), folder)) {
            ++here;
        } else if (sameUrl(url, folder) || url.isParentOf(folder)) {
            intoItself = url.fileName();
        } else {
            result.append(url);
        }
    }
    QStringList reasons;
    if (!intoItself.isEmpty())
        reasons << i18n("\"%1\" cannot go inside itself", intoItself);
    if (here > 0)
        reasons << i18np("%1 file is already in %2", "%1 files are already in %2", here, folderName(folder));
    if (busy > 0)
        reasons << i18np("%1 file is still in use by a running move or copy", "%1 files are still in use by a running move or copy", busy);
    if (!reasons.isEmpty())
        Q_EMIT notice(reasons.join(QStringLiteral("; ")));
    return result;
}
void SortOperations::started(KJob *job, const QString &description, const QList<QUrl> &busy, const QUrl &target)
{
    mJobs.insert(job, {description, busy, target, {}});
    mOrder.append(job);
    for (const QUrl &url : busy)
        mBusy.insert(url.adjusted(QUrl::StripTrailingSlash));
    connect(job, &KJob::percentChanged, this, &SortOperations::progressChanged);
    Q_EMIT busyChanged();
    Q_EMIT progressChanged();
}
void SortOperations::finished(KJob *job)
{
    mJobs.remove(job);
    mOrder.removeAll(job);
    mOrder.removeAll(nullptr);
    mBusy.clear();
    for (auto it = mJobs.cbegin(); it != mJobs.cend(); ++it)
        for (const QUrl &url : it->busy)
            mBusy.insert(url.adjusted(QUrl::StripTrailingSlash));
    Q_EMIT busyChanged();
    Q_EMIT progressChanged();
}
void SortOperations::track(KIO::CopyJob *job, const QString &description, bool select)
{
    const bool moving = job->operationMode() == KIO::CopyJob::Move;
    const bool linking = job->operationMode() == KIO::CopyJob::Link;
    const QList<QUrl> sources = job->srcUrls();
    const QUrl folder = job->destUrl();
    auto done = std::make_shared<UrlMoves>();
    connect(job, &KIO::CopyJob::copyingDone, this, [done](KIO::Job *, const QUrl &from, const QUrl &to) {
        done->append({from, to});
    });
    connect(job, &KIO::CopyJob::copyingLinkDone, this, [done](KIO::Job *, const QUrl &from, const QString &, const QUrl &to) {
        done->append({from, to});
    });
    connect(job, &KJob::result, this, [=, this](KJob *) {
        const quint64 serial = mJustRecorded;
        mJustRecorded = 0;
        // Only the top-level entries: a moved folder reports its contents too.
        UrlMoves top;
        for (const auto &move : std::as_const(*done))
            if (std::any_of(sources.cbegin(), sources.cend(), [&move](const QUrl &source) {
                    return sameUrl(source, move.first);
                }))
                top.append(move);
        if (moving && !done->isEmpty()) {
            if (serial)
                mHistory[serial].moves = *done;
            Q_EMIT moved(*done);
        } else if (!moving && serial) {
            for (const auto &copied : std::as_const(*done))
                mHistory[serial].copies.append(copied.second);
        }
        QList<QUrl> names, arrived;
        for (const auto &move : std::as_const(top)) {
            names.append(move.first);
            arrived.append(move.second);
        }
        if (select && !arrived.isEmpty())
            Q_EMIT created(arrived);
        const int skipped = sources.size() - top.size();
        QString text;
        if (job->error() == KIO::ERR_USER_CANCELED)
            text = top.isEmpty() ? i18n("Cancelled; nothing changed") : i18n("Cancelled after %1", what(names));
        else if (job->error())
            text = i18n("Stopped: %1", job->errorString());
        else if (top.isEmpty())
            text = i18n("Nothing changed");
        else if (moving)
            text = skipped > 0 ? i18n("Moved %1 to %2; %3 skipped", what(names), folderName(folder), skipped)
                               : i18n("Moved %1 to %2", what(names), folderName(folder));
        else if (linking)
            text = i18n("Linked %1 in %2", what(names), folderName(folder));
        else
            text = skipped > 0 ? i18n("Copied %1 to %2; %3 skipped", what(names), folderName(folder), skipped)
                               : i18n("Copied %1 to %2", what(names), folderName(folder));
        Q_EMIT notice(text);
        finished(job);
    });
    started(job, description, moving ? sources : QList<QUrl>(), folder);
    if (!moving)
        mJobs[job].reading = sources;
}
void SortOperations::startMove(const QList<QUrl> &sources, const QUrl &folder, bool select)
{
    Q_EMIT aboutToChange(sources, true);
    auto job = KIO::move(sources, folder);
    KJobWidgets::setWindow(job, mWindow);
    job->uiDelegate()->setAutoErrorHandlingEnabled(true);
    undoManager()->recordCopyJob(job);
    track(job, i18n("Moving %1 to %2", what(sources), folderName(folder)), select);
}
bool SortOperations::move(const QList<QUrl> &urls, const QUrl &folder, bool select)
{
    const QList<QUrl> sources = usable(urls, folder, true);
    if (sources.isEmpty())
        return false;
    startMove(sources, folder, select);
    return true;
}
bool SortOperations::copy(const QList<QUrl> &urls, const QUrl &folder, bool select)
{
    const QList<QUrl> sources = usable(urls, folder, false);
    if (sources.isEmpty())
        return false;
    auto job = KIO::copy(sources, folder);
    KJobWidgets::setWindow(job, mWindow);
    job->uiDelegate()->setAutoErrorHandlingEnabled(true);
    undoManager()->recordCopyJob(job);
    track(job, i18n("Copying %1 to %2", what(sources), folderName(folder)), select);
    return true;
}
bool SortOperations::trash(const QList<QUrl> &urls)
{
    QList<QUrl> sources;
    for (const QUrl &url : urls)
        if (!touchesRunningWork(url))
            sources.append(url);
    if (sources.size() < urls.size())
        Q_EMIT notice(i18np("%1 file is still in use by a running move or copy", "%1 files are still in use by a running move or copy", urls.size() - sources.size()));
    if (sources.isEmpty())
        return false;
    auto job = new KIO::DeleteOrTrashJob(sources, KIO::AskUserActionInterface::Trash, KIO::AskUserActionInterface::DefaultConfirmation, this);
    KJobWidgets::setWindow(job, mWindow);
    // After a confirmation, if KDE asks for one.
    connect(job, &KIO::DeleteOrTrashJob::started, this, [=, this] {
        Q_EMIT aboutToChange(sources, true);
        started(job, i18n("Moving %1 to the trash", what(sources)), sources);
    });
    connect(job, &KJob::result, this, [=, this] {
        const quint64 serial = mJustRecorded;
        mJustRecorded = 0;
        if (!mJobs.contains(job)) {
            // Declined when KDE asked: nothing is on its way after all.
            Q_EMIT busyChanged();
            return;
        }
        if (serial && !job->error())
            mHistory[serial].restoredByUndo = sources;
        if (job->error() && job->error() != KIO::ERR_USER_CANCELED)
            Q_EMIT notice(i18n("Stopped: %1", job->errorString()));
        else if (!job->error())
            Q_EMIT notice(i18n("Moved %1 to the trash; Ctrl+Z brings it back", what(sources)));
        finished(job);
        if (!job->error())
            Q_EMIT removed(sources);
    });
    job->start();
    return true;
}
bool SortOperations::deletePermanently(const QList<QUrl> &urls)
{
    QList<QUrl> sources;
    for (const QUrl &url : urls)
        if (!touchesRunningWork(url))
            sources.append(url);
    if (sources.size() < urls.size())
        Q_EMIT notice(i18np("%1 file is still in use by a running move or copy", "%1 files are still in use by a running move or copy", urls.size() - sources.size()));
    if (sources.isEmpty())
        return false;
    // No Undo brings these back: always ask, whatever KDE's setting says.
    auto job = new KIO::DeleteOrTrashJob(sources, KIO::AskUserActionInterface::Delete, KIO::AskUserActionInterface::ForceConfirmation, this);
    KJobWidgets::setWindow(job, mWindow);
    connect(job, &KIO::DeleteOrTrashJob::started, this, [=, this] {
        Q_EMIT aboutToChange(sources, true);
        started(job, i18n("Deleting %1", what(sources)), sources);
    });
    connect(job, &KJob::result, this, [=, this] {
        if (!mJobs.contains(job)) {
            // Declined when KDE asked: nothing is on its way after all.
            Q_EMIT busyChanged();
            return;
        }
        if (job->error() && job->error() != KIO::ERR_USER_CANCELED)
            Q_EMIT notice(i18n("Stopped: %1", job->errorString()));
        else if (!job->error())
            Q_EMIT notice(i18n("Deleted %1", what(sources)));
        finished(job);
        if (!job->error())
            Q_EMIT removed(sources);
    });
    job->start();
    return true;
}
bool SortOperations::rename(const QUrl &url, const QString &name)
{
    if (const QString problem = nameProblem(name); !problem.isEmpty()) {
        Q_EMIT notice(problem);
        return false;
    }
    if (name == url.fileName())
        return false;
    if (touchesRunningWork(url)) {
        Q_EMIT notice(i18n("\"%1\" is still being moved", url.fileName()));
        return false;
    }
    QUrl target = parentOf(url);
    const QString dir = target.path();
    target.setPath(dir.endsWith(QLatin1Char('/')) ? dir + name : dir + QLatin1Char('/') + name);
    // A case-only change on a case-insensitive disk finds the file itself.
    if (target.isLocalFile() && QFileInfo::exists(target.toLocalFile()) && name.compare(url.fileName(), Qt::CaseInsensitive) != 0) {
        Q_EMIT notice(i18n("\"%1\" already exists here", name));
        return false;
    }
    Q_EMIT aboutToChange({url}, false);
    // A move to the new name, not KIO::rename: FileUndoManager records a
    // plain rename job without its steps (KIO 6.24), and its Undo then
    // does nothing.
    auto job = KIO::moveAs(url, target, KIO::HideProgressInfo);
    KJobWidgets::setWindow(job, mWindow);
    job->uiDelegate()->setAutoErrorHandlingEnabled(true);
    undoManager()->recordCopyJob(job);
    // Where it really went: KIO may have asked, and the answer was Skip or
    // another name.
    auto done = std::make_shared<QUrl>();
    connect(job, &KIO::CopyJob::copyingDone, this, [done, url](KIO::Job *, const QUrl &from, const QUrl &to) {
        if (sameUrl(from, url))
            *done = to;
    });
    connect(job, &KJob::result, this, [=, this] {
        const quint64 serial = mJustRecorded;
        mJustRecorded = 0;
        if (!job->error() && done->isValid()) {
            const UrlMoves moves{{url, *done}};
            if (serial)
                mHistory[serial].moves = moves;
            Q_EMIT moved(moves);
            Q_EMIT created({*done});
            Q_EMIT notice(i18n("Renamed to %1", done->fileName()));
        } else if (!job->error()) {
            Q_EMIT notice(i18n("Not renamed"));
            Q_EMIT created({url});
        } else {
            // KIO has told the reason; the old file is still in place.
            Q_EMIT created({url});
        }
        finished(job);
    });
    started(job, i18n("Renaming %1", url.fileName()), {url});
    return true;
}
void SortOperations::createFolder(const QUrl &parent)
{
    if (folderOnItsWay(parent))
        return;
    if (!mNewFolder) {
        mNewFolder = new KNewFileMenu(this);
        mNewFolder->setParentWidget(mWindow);
        mNewFolder->setSelectDirWhenAlreadyExist(true);
        connect(mNewFolder, &KNewFileMenu::directoryCreated, this, [this](const QUrl &url) {
            Q_EMIT created({url});
            Q_EMIT notice(i18n("Created folder %1", url.fileName()));
        });
    }
    mNewFolder->setWorkingDirectory(parent);
    mNewFolder->createDirectory();
}
void SortOperations::putOnClipboard(const QList<QUrl> &urls, bool cut)
{
    if (urls.isEmpty())
        return;
    auto data = new QMimeData;
    KUrlMimeData::setUrls(urls, urls, data);
    KIO::setClipboardDataCut(data, cut);
    QApplication::clipboard()->setMimeData(data);
    Q_EMIT notice(cut ? i18n("Cut %1; paste it into a folder to move it", what(urls)) : i18n("Copied %1 to the clipboard", what(urls)));
}
bool SortOperations::canPaste() const
{
    return KIO::canPasteMimeData(QApplication::clipboard()->mimeData());
}
void SortOperations::paste(const QUrl &folder)
{
    const QMimeData *data = QApplication::clipboard()->mimeData();
    if (!KIO::canPasteMimeData(data)) {
        Q_EMIT notice(i18n("Nothing to paste"));
        return;
    }
    // Files go through the same checks as any move or copy: nothing on its
    // way elsewhere, nothing into itself.
    const QList<QUrl> urls = KUrlMimeData::urlsFromMimeData(data);
    if (!urls.isEmpty()) {
        if (!KIO::isClipboardDataCut(data)) {
            copy(urls, folder, true);
        } else {
            const QList<QUrl> sources = usable(urls, folder, true);
            if (!sources.isEmpty()) {
                startMove(sources, folder, true);
                QList<QUrl> remaining;
                for (const QUrl &url : urls)
                    if (std::none_of(sources.cbegin(), sources.cend(), [&url](const QUrl &moved) {
                            return sameUrl(moved, url);
                        }))
                        remaining.append(url);
                if (remaining.isEmpty()) {
                    // Cut files are pasted once.
                    QApplication::clipboard()->clear();
                } else {
                    auto kept = new QMimeData;
                    KUrlMimeData::setUrls(remaining, remaining, kept);
                    KIO::setClipboardDataCut(kept, true);
                    QApplication::clipboard()->setMimeData(kept);
                }
            }
        }
        return;
    }
    // Other content, such as an image, is saved as a new file.
    if (folderOnItsWay(folder))
        return;
    auto job = KIO::paste(data, folder);
    KJobWidgets::setWindow(job, mWindow);
    auto arrived = std::make_shared<QList<QUrl>>();
    connect(job, &KIO::PasteJob::itemCreated, this, [arrived](const QUrl &url) {
        arrived->append(url);
    });
    connect(job, &KJob::result, this, [this, job, arrived] {
        if (job->error() && job->error() != KIO::ERR_USER_CANCELED)
            Q_EMIT notice(i18n("Stopped: %1", job->errorString()));
        finished(job);
        if (!arrived->isEmpty())
            Q_EMIT created(*arrived);
    });
    started(job, i18n("Pasting into %1", folderName(folder)), {}, folder);
}
void SortOperations::drop(QDropEvent *event, const QUrl &folder)
{
    const QList<QUrl> urls = KUrlMimeData::urlsFromMimeData(event->mimeData());
    if (urls.isEmpty())
        return;
    const bool explicitCopy = event->modifiers() & Qt::ControlModifier;
    if (!explicitCopy
        && std::all_of(urls.cbegin(), urls.cend(), [&folder](const QUrl &url) {
               return sameUrl(parentOf(url), folder) || sameUrl(url, folder);
           })) {
        // Dropped back where it came from.
        return;
    }
    if (std::any_of(urls.cbegin(), urls.cend(), [&folder](const QUrl &url) {
            return url.isParentOf(folder) || sameUrl(url, folder);
        })) {
        Q_EMIT notice(i18n("A folder cannot go inside itself"));
        return;
    }
    if (folderOnItsWay(folder))
        return;
    const int inUse = std::count_if(urls.cbegin(), urls.cend(), [this](const QUrl &url) {
        return touchesRunningWork(url);
    });
    if (inUse > 0) {
        Q_EMIT notice(i18np("%1 file is still in use by a running move or copy", "%1 files are still in use by a running move or copy", inUse));
        return;
    }
    auto job = KIO::drop(event, folder);
    KJobWidgets::setWindow(job, mWindow);
    connect(job, &KIO::DropJob::copyJobStarted, this, [this, job, folder](KIO::CopyJob *copy) {
        const QList<QUrl> sources = copy->srcUrls();
        const auto abortDrop = [job] {
            job->kill(KJob::Quietly);
        };
        if (folderOnItsWay(folder)) {
            abortDrop();
            return;
        }
        const int busy = std::count_if(sources.cbegin(), sources.cend(), [this](const QUrl &url) {
            return touchesRunningWork(url);
        });
        if (busy > 0) {
            Q_EMIT notice(i18np("%1 file is still in use by a running move or copy", "%1 files are still in use by a running move or copy", busy));
            abortDrop();
            return;
        }
        if (copy->operationMode() == KIO::CopyJob::Move)
            Q_EMIT aboutToChange(sources, true);
        const QString text = copy->operationMode() == KIO::CopyJob::Move ? i18n("Moving %1 to %2", what(sources), folderName(folder))
            : copy->operationMode() == KIO::CopyJob::Link                ? i18n("Linking %1 in %2", what(sources), folderName(folder))
                                                                         : i18n("Copying %1 to %2", what(sources), folderName(folder));
        track(copy, text);
    });
    // What arrived is selected once, when the drop is done.
    auto top = std::make_shared<QList<QUrl>>();
    auto arrived = std::make_shared<QList<QUrl>>();
    connect(job, &KIO::DropJob::itemCreated, this, [top, arrived, folder](const QUrl &url) {
        if (sameUrl(parentOf(url), folder))
            top->append(url);
        arrived->append(url);
    });
    connect(job, &KJob::result, this, [this, top, arrived] {
        const QList<QUrl> &createdUrls = !top->isEmpty() ? *top : *arrived;
        if (!createdUrls.isEmpty())
            Q_EMIT created(createdUrls);
    });
}
bool SortOperations::canUndo() const
{
    return undoManager()->isUndoAvailable() && !mUndoing && !mRedoing;
}
bool SortOperations::canRedo() const
{
    return undoManager()->isRedoAvailable() && !mUndoing && !mRedoing;
}
QString SortOperations::undoText() const
{
    return undoManager()->undoText();
}
QString SortOperations::redoText() const
{
    return undoManager()->redoText();
}
void SortOperations::undo()
{
    // Undo takes back the last finished step; a running one would be
    // mistaken for it.
    if (!mJobs.isEmpty()) {
        Q_EMIT notice(i18n("Still working. Stop it first, or undo once it is done."));
        return;
    }
    if (!canUndo()) {
        Q_EMIT notice(i18n("Nothing to undo"));
        return;
    }
    const quint64 serial = undoManager()->currentCommandSerialNumber();
    const Record record = mHistory.value(serial);
    QList<QUrl> touched;
    bool leaving = false;
    for (const auto &[from, to] : record.moves) {
        touched.append(to);
        leaving = leaving || !sameUrl(parentOf(from), parentOf(to));
    }
    if (!touched.isEmpty())
        Q_EMIT aboutToChange(touched, leaving);
    // Undoing a copy deletes the copies.
    if (!record.copies.isEmpty())
        Q_EMIT aboutToChange(record.copies, true);
    mStepping = touched + record.copies + record.restoredByUndo;
    for (const auto &move : record.moves)
        mStepping.append(move.first);
    mUndoing = serial ? serial : quint64(-1);
    undoManager()->uiInterface()->setParentWidget(mWindow);
    undoManager()->undo();
    // Set after the call: starting takes the command off a stack, which
    // reports a change too.
    mStepWorked = false;
    Q_EMIT undoChanged();
    Q_EMIT busyChanged();
    Q_EMIT progressChanged();
}
void SortOperations::redo()
{
    if (!mJobs.isEmpty()) {
        Q_EMIT notice(i18n("Still working. Stop it first, or redo once it is done."));
        return;
    }
    if (!canRedo()) {
        Q_EMIT notice(i18n("Nothing to redo"));
        return;
    }
    QList<QUrl> touched;
    bool leaving = false;
    const Record record = mRedoSerials.isEmpty() ? Record() : mHistory.value(mRedoSerials.last());
    for (const auto &[from, to] : record.moves) {
        touched.append(from);
        leaving = leaving || !sameUrl(parentOf(from), parentOf(to));
    }
    if (!touched.isEmpty())
        Q_EMIT aboutToChange(touched, leaving);
    // Redoing a trash trashes again.
    if (!record.restoredByUndo.isEmpty())
        Q_EMIT aboutToChange(record.restoredByUndo, true);
    mStepping = touched + record.restoredByUndo + record.copies;
    for (const auto &move : record.moves)
        mStepping.append(move.second);
    mRedoing = true;
    undoManager()->uiInterface()->setParentWidget(mWindow);
    undoManager()->redo();
    mStepWorked = false;
    Q_EMIT undoChanged();
    Q_EMIT busyChanged();
    Q_EMIT progressChanged();
}
void SortOperations::cancelAll()
{
    const auto jobs = mJobs.keys();
    for (KJob *job : jobs)
        job->kill(KJob::EmitResult);
}
QString SortOperations::progressText() const
{
    if (mUndoing || mRedoing)
        return mUndoing ? i18n("Undoing…") : i18n("Redoing…");
    for (auto it = mOrder.crbegin(); it != mOrder.crend(); ++it) {
        if (!*it || !mJobs.contains(*it))
            continue;
        const QString text = i18n("%1…", mJobs.value(*it).description);
        return mJobs.size() > 1 ? i18np("%2 (and %1 more)", "%2 (and %1 more)", mJobs.size() - 1, text) : text;
    }
    return {};
}
int SortOperations::progressPercent() const
{
    for (auto it = mOrder.crbegin(); it != mOrder.crend(); ++it)
        if (*it && mJobs.contains(*it))
            return int((*it)->percent());
    return -1;
}
}
#include "moc_sortoperations.cpp"
