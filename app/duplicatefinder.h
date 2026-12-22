/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef DUPLICATEFINDER_H
#define DUPLICATEFINDER_H
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <memory>
class QProcess;
class QSocketNotifier;
class QTemporaryDir;
namespace Gwenview
{
struct DuplicateFile {
    QUrl url;
    qint64 size = 0;
    // As the search saw it; a file changed since is no longer known to be a copy.
    qint64 modified = 0;
    // Set for files that have a byte-identical copy in their group.
    QString hash;
    // Unknown for groups found only by their bytes.
    QSize dimensions;
    qreal seconds = 0;
    // Whether the file on disk is still the one the search saw.
    bool isUnchanged() const;
};
using DuplicateGroup = QList<DuplicateFile>;

struct DuplicateSearch {
    enum Closeness {
        Strict,
        Normal,
        Loose,
    };
    QList<QUrl> folders;
    bool subfolders = true;
    // Identical pictures and videos are always looked for.
    bool similarVideos = true;
    bool similarPictures = true;
    Closeness closeness = Normal;
};

// Finds copies with czkawka's command line program, run as a child process:
// first files with the same bytes, then similar videos, then similar
// pictures. It only ever reads; nothing here asks czkawka to delete.
class DuplicateFinder : public QObject
{
    Q_OBJECT
public:
    explicit DuplicateFinder(QObject *parent = nullptr);
    ~DuplicateFinder() override;
    // czkawka_cli beside this program, or on PATH; empty when there is none.
    static QString program();
    void start(const DuplicateSearch &search);
    // What was read so far stays in czkawka's cache for the next search.
    void stop();
    bool isRunning() const
    {
        return mProcess != nullptr;
    }

    // Which files of a group to mark for the trash. Except for identical
    // copies, a file is only marked when it is as long as the one that stays.
    enum class Keep {
        // One of each set of identical files; similar ones all stay.
        OneOfIdentical,
        BestQuality,
        Biggest,
        Newest,
        Oldest,
        // Those in a folder, when there are any.
        InFolder,
    };
    static QList<bool> marks(const DuplicateGroup &group, Keep keep, const QUrl &folder = {});
    static bool isIdentical(const DuplicateGroup &group);
    // Groups sharing a file become one.
    static QList<DuplicateGroup> merged(const QList<DuplicateGroup> &groups);
    static QList<DuplicateGroup> parse(const QByteArray &json);
Q_SIGNALS:
    // percent is -1 while the amount of work is not known.
    void progress(const QString &text, int percent);
    void finished(const QList<Gwenview::DuplicateGroup> &groups);
    void stopped();
    void failed(const QString &reason);

private:
    enum Step {
        Identical,
        Videos,
        Pictures,
    };
    void startNext();
    void stepDone(int exitCode, bool crashed);
    void interrupt();
    void end();
    void openTerminal();
    void closeTerminal();
    void readTerminal();
    QString stepText() const;
    DuplicateSearch mSearch;
    QList<Step> mSteps;
    Step mStep = Identical;
    QList<DuplicateGroup> mFound;
    QProcess *mProcess = nullptr;
    std::unique_ptr<QTemporaryDir> mResults;
    QString mResultFile;
    bool mStopping = false;
    // czkawka reports progress only to a terminal: a pseudo-terminal's two ends.
    int mTerminal = -1;
    int mTerminalChild = -1;
    QSocketNotifier *mTerminalReady = nullptr;
    QString mTerminalText;
};
}
#endif
