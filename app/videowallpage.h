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
#include <utility>
class QAction;
class QKeyEvent;
class QGridLayout;
class QVBoxLayout;
class QWidgetAction;
class KSqueezedTextLabel;
class QSplitter;
class QToolButton;
class QSlider;
class QTimer;
class QMenu;
class QPushButton;
namespace Gwenview
{
class VideoPane;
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
    void addUrls(const QList<QUrl> &urls);
    void addPlaylist(const QList<QUrl> &urls);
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
    void appendToPane(VideoPane *pane, const QList<QUrl> &urls);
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
    void selectAudio(VideoPane *pane, bool userChoice = true);
    void pickPane(VideoPane *pane);
    // The wall's own plain keys for the widget that holds focus; empty when
    // the key keeps its usual meaning there.
    std::function<void()> wallKey(QObject *watched, const QKeyEvent *event);
    // Header, vacant-slot and pane title or transport controls.
    bool isControl(const QWidget *widget) const;
    void focusAdjacentControl(bool forward);
    void routeAudio();
    void removePane(VideoPane *pane);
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
    void notice(const QString &text);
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
