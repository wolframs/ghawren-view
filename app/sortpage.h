/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef SORTPAGE_H
#define SORTPAGE_H
#include "sortoperations.h"
#include <QElapsedTimer>
#include <QList>
#include <QPointer>
#include <QUrl>
#include <QWidget>
#include <functional>
class KSqueezedTextLabel;
class QButtonGroup;
class QKeyEvent;
class QLabel;
class QProgressBar;
class QSlider;
class QSplitter;
class QTimer;
class QToolButton;
namespace Gwenview
{
class DuplicatesView;
class SortPane;
// Sort mode: two to four folders side by side, each with a player for the
// file picked in it, and the keys to move, trash and rename files between
// them without losing track of anything.
class SortPage : public QWidget
{
    Q_OBJECT
public:
    static constexpr int MinPanes = 2;
    static constexpr int MaxPanes = 4;
    explicit SortPage(QWidget *parent = nullptr);
    ~SortPage() override;
    // Shown or hidden as the window's mode. Leaving stops the players.
    void setActive(bool active);
    bool isActive() const
    {
        return mActive;
    }
    // The folder the browser showed when Sort mode was entered. A new one
    // opens in the active pane.
    void setBrowserFolder(const QUrl &folder);
    // Opens folders from the first pane on, adding panes as needed.
    void openFolders(const QList<QUrl> &folders);
    void setPaneCount(int count);
    int paneCount() const
    {
        return mPanes.size();
    }
    QList<SortPane *> panes() const
    {
        return mPanes;
    }
    SortPane *activePane() const;
    void setActivePane(SortPane *pane);
    SortOperations *operations() const
    {
        return mOperations;
    }
    bool isMuted() const
    {
        return mMuted;
    }
    void setMuted(bool muted);
    void setVideosOnly(bool videosOnly);
    void setShowHidden(bool show);
    void setKeyHintsVisible(bool visible);
    // The copies found in the panes' folders, in place of the panes.
    void setDuplicatesVisible(bool visible);
    bool isDuplicatesVisible() const;
    DuplicatesView *duplicates() const
    {
        return mDuplicates;
    }
    QString statusText() const;
    // The fixed keys of Sort mode, for the key hints and the docs.
    struct KeyHint {
        QString keys;
        QString action;
    };
    static QList<KeyHint> keyHints();
    // Folders, pane count and sizes, as they are now.
    void saveConfig() const;
    // Files that now live elsewhere: players and panes showing them follow.
    // Repeating a move already followed changes nothing.
    void filesMoved(const UrlMoves &moves);
Q_SIGNALS:
    void playOnWallRequested(const QList<QUrl> &urls);
    // Escape pressed twice.
    void leaveRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    SortPane *createPane();
    SortPane *paneOf(const QWidget *widget) const;
    std::function<void()> sortKey(QWidget *focus, const QKeyEvent *event);
    void moveSelection(SortPane *from, int target, bool copy);
    void chooseFolder(SortPane *from, bool copy);
    void trashSelection(SortPane *pane, bool permanently);
    void renameSelection(SortPane *pane);
    void showContextMenu(SortPane *pane, const QPoint &globalPos);
    void focusPane(int index);
    void syncFocusToActivePane();
    void releaseFiles(const QList<QUrl> &urls, bool keepPosition = true);
    void filesRemoved(const QList<QUrl> &urls);
    void selectCreated(const QList<QUrl> &urls);
    void notice(const QString &text);
    void updateAudio();
    void updateHeader();
    void updateProgress();
    void updateKeyHints();
    void loadConfig();
    void scheduleSave();
    SortOperations *mOperations;
    QSplitter *mSplitter;
    DuplicatesView *mDuplicates;
    QList<SortPane *> mPanes;
    QPointer<SortPane> mActivePane;
    // The pane whose selection a running operation took files from, so
    // what it creates or returns can be selected there.
    QPointer<SortPane> mOrigin;
    QButtonGroup *mPaneCountGroup;
    QToolButton *mVideosOnlyButton;
    QToolButton *mDuplicatesButton;
    QToolButton *mUndoButton;
    QToolButton *mRedoButton;
    QToolButton *mMuteButton;
    QToolButton *mKeysButton;
    QToolButton *mCancelButton;
    QSlider *mVolume;
    QProgressBar *mProgress;
    KSqueezedTextLabel *mStatus;
    QLabel *mKeyHints;
    QTimer *mNoticeTimer;
    QTimer *mEscapeTimer;
    QTimer *mSaveTimer;
    QString mNotice;
    QElapsedTimer mNoticeAge;
    QUrl mLastBrowserFolder;
    bool mActive = false;
    bool mLoaded = false;
    bool mMuted = false;
    bool mVideosOnly = false;
    bool mShowHidden = false;
    bool mPlayAll = false;
    QToolButton *mPlayAllButton;
};
}
#endif
