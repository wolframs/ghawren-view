/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef SORTOPERATIONS_H
#define SORTOPERATIONS_H
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QUrl>
#include <utility>
class KJob;
class KNewFileMenu;
class QDropEvent;
class QWidget;
namespace KIO
{
class CopyJob;
}
namespace Gwenview
{
// Where files went: (old url, new url), a moved folder standing for
// everything inside it.
using UrlMoves = QList<std::pair<QUrl, QUrl>>;

// The file operations of Sort mode. Everything goes through KIO and is
// recorded for Undo; conflicts are KIO's own questions. Files a running job
// is moving count as busy until it ends, and later operations leave them out.
class SortOperations : public QObject
{
    Q_OBJECT
public:
    explicit SortOperations(QWidget *window);
    ~SortOperations() override;
    // Each returns false, after a notice, when there is nothing to do.
    // With select, what arrives is announced as created.
    bool move(const QList<QUrl> &urls, const QUrl &folder, bool select = false);
    bool copy(const QList<QUrl> &urls, const QUrl &folder, bool select = false);
    bool trash(const QList<QUrl> &urls);
    bool deletePermanently(const QList<QUrl> &urls);
    bool rename(const QUrl &url, const QString &name);
    void createFolder(const QUrl &parent);
    void putOnClipboard(const QList<QUrl> &urls, bool cut);
    bool canPaste() const;
    void paste(const QUrl &folder);
    void drop(QDropEvent *event, const QUrl &folder);
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;
    QString undoText() const;
    QString redoText() const;
    // Stops every running job; KIO removes what it had half copied.
    void cancelAll();
    bool isBusy(const QUrl &url) const;
    // Whether changing url would disturb a running job: it is, holds or lies
    // inside a file on its way, or is or holds a folder being written into.
    bool touchesRunningWork(const QUrl &url) const;
    // Jobs, and an Undo or Redo under way.
    int runningCount() const
    {
        return mJobs.size() + (mUndoing || mRedoing ? 1 : 0);
    }
    // Whether an Undo or Redo is under way (KIO cannot cancel it).
    bool isStepping() const
    {
        return mUndoing || mRedoing;
    }
    // Whether Stop can end what runs: KIO offers no way to stop an Undo.
    bool canCancel() const
    {
        return !mJobs.isEmpty();
    }
    // The newest running job's description and percentage.
    QString progressText() const;
    int progressPercent() const;
    // Why a name cannot be given to an entry of folder; empty when it can.
    static QString nameProblem(const QString &name);
    // url's place after moves, or url itself.
    static QUrl relocated(const QUrl &url, const UrlMoves &moves);
    // Whether two local paths live on different disks or mount points.
    static bool onDifferentDisk(const QUrl &from, const QUrl &to);
    // Whether KIO can trash a local file: some network shares cannot hold
    // the private folder it wants, and trashing there only fails.
    static bool hasTrash(const QUrl &url);
Q_SIGNALS:
    // Before a job touches these files: whatever holds them open lets go.
    // When they are leaving their folder, views step past them.
    void aboutToChange(const QList<QUrl> &urls, bool leaving);
    void busyChanged();
    void progressChanged();
    // Files that now live elsewhere, after moves, renames, Undo and Redo.
    void moved(const UrlMoves &moves);
    // New entries the user will want selected: renamed, pasted, dropped
    // or created.
    void created(const QList<QUrl> &urls);
    // Files that went to the trash or were deleted.
    void removed(const QList<QUrl> &urls);
    void notice(const QString &text);
    void undoChanged();

private:
    struct Running {
        QString description;
        QList<QUrl> busy;
        QUrl target;
        // Copied from: left where they are, but not to be touched meanwhile.
        QList<QUrl> reading;
    };
    // What a recorded command did, for Undo and Redo to report.
    struct Record {
        UrlMoves moves;
        QList<QUrl> restoredByUndo;
        // Copies, which Undo deletes.
        QList<QUrl> copies;
    };
    // Whether a folder is itself on its way somewhere.
    bool folderOnItsWay(const QUrl &folder);
    // Narrows urls to what can go into folder, with a notice for the rest.
    QList<QUrl> usable(const QList<QUrl> &urls, const QUrl &folder, bool moving);
    void startMove(const QList<QUrl> &sources, const QUrl &folder, bool select);
    void track(KIO::CopyJob *job, const QString &description, bool select = false);
    void started(KJob *job, const QString &description, const QList<QUrl> &busy, const QUrl &target = {});
    void finished(KJob *job);
    QWidget *mWindow;
    QHash<KJob *, Running> mJobs;
    QList<QPointer<KJob>> mOrder;
    QSet<QUrl> mBusy;
    // By FileUndoManager command serial number.
    QHash<quint64, Record> mHistory;
    QList<quint64> mRedoSerials;
    // The command FileUndoManager added while a job's result is delivered.
    quint64 mJustRecorded = 0;
    quint64 mUndoing = 0;
    bool mRedoing = false;
    bool mStepWorked = false;
    // What an Undo or Redo under way works on.
    QList<QUrl> mStepping;
    KNewFileMenu *mNewFolder = nullptr;
};
}
#endif
