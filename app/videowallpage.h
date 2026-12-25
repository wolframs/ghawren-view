/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef VIDEOWALLPAGE_H
#define VIDEOWALLPAGE_H
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QPoint>
#include <QPointer>
#include <QUrl>
#include <QWidget>
#include <functional>
#include <optional>
#include <utility>
class QAction;
class QKeyEvent;
class QGridLayout;
class QLabel;
class QVBoxLayout;
class QWidgetAction;
class KSqueezedTextLabel;
class QSplitter;
class QToolButton;
class QSlider;
class QTimer;
class QMenu;
class QMimeData;
class QPushButton;
namespace Gwenview
{
class VideoPane;
struct WallEntries;
class VideoWallPage : public QWidget
{
    Q_OBJECT
public:
    static constexpr int MaxPaneCount = 6;
    explicit VideoWallPage(QWidget *parent = nullptr);
    ~VideoWallPage() override;
    void attachBrowser(QWidget *browser);
    void detachBrowser();
    void setAddAction(QAction *action);
    void setActive(bool active);
    void setAction(const QString &key, QAction *action);
    // Each video gets a pane of its own, each folder one playing its videos.
    // done hears how many panes that opened, once folders are listed.
    void addUrls(const QList<QUrl> &urls, const std::function<void(int panes)> &done = {});
    // One pane plays them all, the videos of folders included.
    void addPlaylist(const QList<QUrl> &urls);
    // Lists the videos directly inside the folders among urls without
    // blocking: done gets one list per url, for a folder its videos in the
    // browser's order, and which of the urls are folders that could not be
    // read. Without one, folders are left out.
    using FoldersListed = std::function<void(const QList<QList<QUrl>> &listed, const QList<int> &unreadable)>;
    using FolderExpander = std::function<void(const QList<QUrl> &urls, QObject *context, const FoldersListed &done)>;
    void setFolderExpander(const FolderExpander &expander)
    {
        mExpandFolders = expander;
    }
    // Deals the videos into count playlists of consecutive entries whose sizes
    // differ by at most one.
    static QList<QList<QUrl>> splitIntoChunks(const QList<QUrl> &urls, int count);
    // Whether a split into count panes fits beside the panes already open;
    // otherwise splitting replaces the wall.
    bool splitFits(int count) const
    {
        return mPanes.size() + count <= MaxPaneCount;
    }
    // urls are already known to be videos, in the order they should play.
    void splitIntoPanes(const QList<QUrl> &urls, int count);
    // One pane per playlist, each on repeat; like a split, they replace the
    // wall when they do not fit beside the open panes.
    void addPlaylistPanes(const QList<QList<QUrl>> &playlists);
    // At position in the pane's playlist, or at its end.
    void appendToPane(VideoPane *pane, const QList<QUrl> &urls, int position = -1);
    // Moves rows of one pane's playlist into another's, at position or at
    // its end, or into a new pane when to is null. A pane left without a
    // video closes.
    bool moveEntries(VideoPane *from, const QList<int> &rows, VideoPane *to, int position = -1);
    // Files moved on disk: panes, Undo and the saved session follow them.
    void relocate(const QList<std::pair<QUrl, QUrl>> &moves);
    // Files trashed or deleted: panes playing them stop holding them open.
    void forget(const QList<QUrl> &urls);
    int paneCount() const;
    QList<QUrl> urls() const;
    QList<VideoPane *> panes() const
    {
        return mPanes;
    }
    VideoPane *audioPane() const
    {
        return mAudioPane;
    }
    bool browserVisible() const
    {
        return mBrowserVisible;
    }
    int enlargedPaneNumber() const;
    bool isEnlarged() const
    {
        return !mEnlargedPane.isNull();
    }
    bool isImmersive() const
    {
        return mImmersive;
    }
    bool chromeHidden() const
    {
        return mChromeHidden;
    }
    // Lists a command in the shortcut reference under "Wall". Actions given
    // to setAction() and setAddAction() are listed already.
    void addShortcutReference(QAction *action);
    void setSelectedBrowserUrl(const QUrl &url)
    {
        mSelectedBrowserUrl = url;
    }
    QUrl selectedBrowserUrl() const
    {
        return mSelectedBrowserUrl;
    }
    // The header's place in a horizontal toolbar. While the windowed wall is
    // shown and the toolbar holding this action is visible, the header sits
    // in that toolbar; otherwise, and always in fullscreen, above the panes.
    QWidgetAction *headerAction() const
    {
        return mHeaderAction;
    }
    bool headerInToolBar() const;
    // Runs once a drag of rows out of one of the playlist windows has
    // returned; false, and nothing, when none is under way. The window that
    // holds the wall must not go before.
    bool afterRowDrag(const std::function<void()> &run);
public Q_SLOTS:
    void pauseAll();
    void togglePauseAll();
    void pauseForHiddenMode();
    void clear();
    void setMuted(bool muted);
    void setVolume(qreal linear);
    void setSourcePlayback(bool playing);
    void setBrowserVisible(bool visible);
    void selectAudioNumber(int number);
    // Picking a pane gives it the keyboard and the sound at once; a
    // maximized wall shows the picked pane instead.
    void pickPaneNumber(int number);
    // From inside the wall, picks the pane `step` places on from the current
    // one, wrapping around; from outside it, returns to the picked pane.
    void pickAdjacentPane(int step);
    void undo();
    // The playing video of the pane with the sound goes to that pane's
    // playlist; one past the last pane makes a new pane for it.
    void moveCurrentVideoTo(int number);
    void toggleEnlargedPane(int number = 0);
    void restoreGrid();
    // Fullscreen presentation: the header and pane controls appear only
    // while the pointer moves.
    void setImmersive(bool immersive);
    void setAutoHideControls(bool autoHide);
    // A key reference in the wall's corner; independent of the auto-hiding
    // controls and remembered across restarts.
    void setShortcutHelpVisible(bool visible);
Q_SIGNALS:
    void exitFullScreenRequested();
    void paneCountChanged(int count);
    void audioSourceChanged(VideoPane *pane);
    void enlargedChanged(bool enlarged);
    void showInBrowserRequested(const QUrl &url);
    void openInViewRequested(const QUrl &url);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct Snapshot {
        QList<QUrl> playlist;
        int currentIndex;
        qint64 position;
        bool playing;
        int repeatMode;
        qreal rate;
        int slot;
        bool selected;
        bool fill = false;
        bool shuffle = false;
    };
    Snapshot snapshot(VideoPane *pane) const;
    VideoPane *createPane(const QUrl &url, bool playing);
    // A pane as the snapshot has it, back in its place on the wall.
    VideoPane *reopen(const Snapshot &entry);
    // Deletes a pane that is off the wall already, once that is safe.
    void discard(VideoPane *pane);
    void selectAudio(VideoPane *pane, bool userChoice = true);
    void pickPane(VideoPane *pane);
    // The wall's own plain keys for the widget that holds focus; empty when
    // the key keeps its usual meaning there.
    std::function<void()> wallKey(QObject *watched, const QKeyEvent *event);
    // Header, vacant-slot and pane title or transport controls.
    bool isControl(const QWidget *widget) const;
    void focusAdjacentControl(bool forward);
    void routeAudio();
    // Without forUndo the pane goes quietly: its videos live on elsewhere.
    void removePane(VideoPane *pane, bool forUndo = true);
    // What a selection or a drop holds: a video, or the videos of a folder.
    struct Batch {
        QList<QUrl> videos;
        bool folder;
        bool unreadable = false;
    };
    // Calls use with the videos among urls, folders listed first; at once
    // when there is no folder. skipped counts what is neither.
    void withVideos(const QList<QUrl> &urls, const std::function<void(const QList<Batch> &batches, int skipped)> &use);
    // Returns the number of panes it opened.
    int addBatches(const QList<Batch> &batches, int skipped);
    // What of a selection came to nothing, a sentence each.
    QStringList leftOut(const QList<Batch> &batches, int skipped) const;
    void addPlaylistOf(const QList<QUrl> &videos, const QStringList &remarks);
    void openPlaylists(const QList<QList<QUrl>> &playlists, const QString &message);
    bool dropEntries(const WallEntries &entries, VideoPane *to, int position);
    void moveToNumber(VideoPane *from, const QList<int> &rows, int number);
    // playlistKeys: the menu belongs to a playlist window, where Alt and a
    // digit do the same; elsewhere it names the wall's own shortcut.
    void fillMoveMenu(QMenu *menu, VideoPane *from, const QList<int> &rows, bool playlistKeys);
    // The latest move between panes, for Undo. It stands for as long as
    // both playlists are what the move left.
    struct MoveUndo {
        QPointer<VideoPane> source;
        // The source, when the move left it empty and closed it.
        std::optional<Snapshot> closed;
        QPointer<VideoPane> target;
        // The move opened the target pane.
        bool created = false;
        // Where the videos were in the source, ascending, and where they
        // are in the target.
        QList<int> rows;
        QList<QUrl> urls;
        int position = 0;
        quint64 sourceRevision = 0;
        quint64 targetRevision = 0;
        // What the source was playing, if that went along.
        int playedRow = -1;
        qint64 playedPosition = 0;
        quint64 audioRevision = 0;
        // The move made a single looping video the first of a repeating
        // playlist.
        bool targetLooped = false;
        // What the source went on with, and the order its shuffled round
        // had: both only matter when the playing video went along.
        int successorRow = -1;
        QList<int> sourceOrder;
    };
    bool moveUndoStands() const;
    void undoMove();
    // A drop of this on the strip or an empty cell would open a pane.
    bool makesNewPane(const QMimeData *data) const;
    // A drag of videos anywhere in the program shows where a new pane can
    // be dropped, while the grid itself has no empty cell for it.
    void trackDrag(QObject *watched, QEvent *event);
    bool entriesStayPut(const QDropEvent *event) const;
    void setNewPaneDropVisible(bool visible);
    void showPaneMenu(VideoPane *pane, const QPoint &point);
    void updateLayout();
    void updateStatus();
    void updateHeader();
    // Moves the header between the toolbar and the top of the wall.
    void placeHeader();
    void schedulePlaceHeader();
    void setHeaderHost(QWidget *host);
    // The header's width with button labels: 0 all, 1 Add selected only, 2 none.
    int headerWidth(int collapse) const;
    // Header widgets count as the wall's own while the header is elsewhere.
    bool inHeader(const QWidget *widget) const;
    void setFill(VideoPane *pane, bool fill);
    // lasting: until the next notice, for work that is still going on.
    void notice(const QString &text, bool lasting = false);
    void saveSplitter();
    void scheduleSessionSave();
    void saveSession();
    void restoreSession();
    void revealChrome();
    void hideChromeIfIdle();
    void scheduleShortcutHelpUpdate();
    void updateShortcutHelp();
    void placeShortcutHelp();
    bool autoHide() const
    {
        return mImmersive || mAutoHide;
    }
    QSplitter *mSplitter;
    QWidget *mWall;
    QGridLayout *mGrid;
    QVBoxLayout *mWallLayout = nullptr;
    QWidget *mHeader;
    QWidgetAction *mHeaderAction = nullptr;
    QPointer<QWidget> mHeaderHost;
    QSize mHeaderIconSize;
    bool mHeaderPlacePending = false;
    int mHeaderCollapse = 0;
    KSqueezedTextLabel *mStatus;
    QToolButton *mAddButton;
    QToolButton *mPauseButton;
    QToolButton *mClearButton;
    QToolButton *mMuteButton;
    QToolButton *mUndoButton;
    QToolButton *mRestoreGridButton;
    QToolButton *mFocusButton;
    QMenu *mWallMenu;
    QMenu *mAddMenu;
    QAction *mDetailsAction;
    QWidget *mVacant;
    QWidget *mNewPaneDrop;
    QLabel *mNewPaneHint;
    QTimer *mDropHideTimer;
    // How many videos or folders the drag over the page carries.
    int mDraggedCount = 0;
    FolderExpander mExpandFolders;
    QPushButton *mRestoreSessionButton;
    QPointer<VideoPane> mEnlargedPane;
    QSlider *mVolume;
    QTimer *mNoticeTimer;
    QTimer *mSaveTimer;
    QTimer *mChromeTimer;
    QTimer *mEscapeTimer;
    QString mStatusText;
    QString mNoticeText;
    QPoint mLastPointer;
    QElapsedTimer mLastActivity;
    QPointer<QWidget> mBrowser;
    QByteArray mSplitterState;
    QList<VideoPane *> mPanes;
    VideoPane *mAudioPane = nullptr;
    QHash<QString, QPointer<QAction>> mActions;
    // Wall commands in registration order, for the shortcut reference.
    QList<QPointer<QAction>> mShortcutActions;
    QWidget *mShortcutHelp = nullptr;
    bool mShowShortcutHelp = false;
    bool mShortcutHelpPending = false;
    QList<Snapshot> mUndo;
    QList<Snapshot> mSavedSession;
    // Panes that Undo removes before restoring the snapshot.
    QList<QPointer<VideoPane>> mUndoReplacements;
    std::optional<MoveUndo> mMoveUndo;
    QUrl mSelectedBrowserUrl;
    bool mMuted = false;
    bool mSuspended = false;
    bool mBrowserVisible = true;
    bool mSessionDirty = false;
    bool mSessionActivated = false;
    bool mActive = true;
    bool mReportedEnlarged = false;
    bool mImmersive = false;
    bool mAutoHide = false;
    bool mChromeHidden = false;
    bool mLoopNewVideos = true;
    quint64 mAudioRevision = 0;
    quint64 mUndoAudioRevision = 0;
};
}
#endif
