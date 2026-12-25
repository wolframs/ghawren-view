/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef VIDEOPANE_H
#define VIDEOPANE_H
#include <QFrame>
#include <QList>
#include <QPointer>
#include <QUrl>
#include <QIcon>
#include <functional>
#include <initializer_list>
class QAudioOutput;
class QDialog;
class QDropEvent;
class QLabel;
class QMediaPlayer;
class QMenu;
class QMimeData;
class QSlider;
class QToolButton;
class QVideoWidget;
class QStackedWidget;
class QTimer;
namespace Gwenview
{
// Theme icons drawn in the palette's text colour, so wall controls keep their
// contrast whatever colours the icon theme was designed for.
QIcon wallIcon(const QIcon &icon);
QIcon wallIcon(std::initializer_list<const char *> names);
class VideoPane;
// Entries dragged out of a pane's playlist: the pane, their rows, and as a
// check that the playlist is still what it was, the videos themselves and
// the playlist's revision.
struct WallEntries {
    quintptr pane = 0;
    quint64 revision = 0;
    QList<int> rows;
    QList<QUrl> urls;
    bool isValid() const
    {
        return pane != 0 && !rows.isEmpty() && rows.size() == urls.size();
    }
};
// What can be dropped on the wall.
namespace WallDrag
{
bool isVideo(const QUrl &url);
bool isFolder(const QUrl &url);
// Videos, folders (for the videos in them) or playlist entries.
bool accepts(const QMimeData *data);
// The same for a drag as it is offered: files must be on offer to be copied
// or linked to.
bool offers(const QDropEvent *event);
// Playlist entries travel under a type of their own, without the urls of
// their files: dropped on a file manager, they must not move any file.
void setEntries(QMimeData *data, const VideoPane *pane, const QList<int> &rows);
WallEntries entries(const QMimeData *data);
// Accepts a drop the wall can use. Playlist entries move; files are only
// ever referred to, so the wall answers Copy or Link whatever the source
// proposes, and a source that offers nothing but Move is turned away: it
// would take the files for gone.
bool take(QDropEvent *event);
}
class VideoPane : public QFrame
{
    Q_OBJECT
public:
    explicit VideoPane(const QUrl &url, QWidget *parent = nullptr, bool initialPlaying = true);
    enum RepeatMode {
        NoRepeat,
        RepeatOne,
        RepeatPlaylist
    };
    Q_ENUM(RepeatMode)
    QUrl url() const;
    QList<QUrl> playlist() const;
    // Goes up whenever entries arrive, leave or change places: a row number
    // taken before means another entry after.
    quint64 playlistRevision() const;
    int currentIndex() const;
    void setPlaylist(const QList<QUrl> &urls, int index = 0);
    // Files that moved on disk: the entries follow them, and what plays
    // keeps playing.
    bool relocate(const std::function<QUrl(const QUrl &)> &where);
    // The playing file is gone from where it was: the player lets go of it
    // and the pane shows why; Retry opens it again should it come back.
    bool letGo(const QList<QUrl> &urls, const QString &reason);
    void appendUrls(const QList<QUrl> &urls);
    void selectTrack(int index);
    void previousTrack();
    void nextTrack();
    bool canGoPrevious() const;
    bool canGoNext() const;
    RepeatMode repeatMode() const;
    void setRepeatMode(RepeatMode mode);
    void cycleRepeatMode();
    bool shuffle() const;
    void setShuffle(bool shuffle);
    // The order a shuffled round plays the playlist in, as its rows; empty
    // unless shuffling. Setting takes back an order that was read from this
    // very playlist, and nothing else.
    QList<int> shuffleOrder() const;
    void setShuffleOrder(const QList<int> &order);
    // order[i] is the previous index of the entry that moves to position i.
    void reorderPlaylist(const QList<int> &order);
    void insertUrls(int position, const QList<QUrl> &urls);
    void removeTracks(QList<int> indexes);
    void togglePlayback();
    void seekBy(qint64 milliseconds);
    void setEnlarged(bool enlarged);
    void setChromeVisible(bool visible);
    bool chromeVisible() const;
    bool chromeBusy() const;
    // Keyboard focus is on a title or transport control.
    bool chromeHasFocus() const;
    void showPlaylist();
    // A drag of rows out of the playlist window is under way. It runs inside
    // the window's list until its drop is done.
    bool dragsRows() const;
    // Runs once that drag has returned; false, and nothing, without one.
    bool afterRowDrag(const std::function<void()> &run);
    // Stops, hides and deletes the pane, its playlist window included, as
    // soon as that is safe: not before such a drag has returned.
    void retire();
    void setAudible(bool audible);
    void setPaneNumber(int number);
    void setAudioState(bool selected, bool wallMuted);
    void setVolume(qreal linear);
    QString stateDescription() const;
    void setPlaybackIntent(bool playing);
    bool playbackIntent() const;
    void setSuspended(bool suspended);
    bool isSuspended() const;
    void restorePlayback(qint64 position, bool intent, int loops, qreal rate);
    void focusVideo();
    void pause();
    void stop();
    QMediaPlayer *player() const;
    QAudioOutput *audioOutput() const;
    // The fixed plain keys a focused pane answers, one row per reference
    // line, from the same table that handles them.
    struct KeyReference {
        QString keys;
        QString action;
        bool operator==(const KeyReference &other) const
        {
            return keys == other.keys && action == other.action;
        }
    };
    static QList<KeyReference> keyReference();
    // Fills a menu with the places these rows of the playlist can move to.
    // Set by the wall, which knows the other panes.
    std::function<void(QMenu *, const QList<int> &)> fillMoveMenu;
Q_SIGNALS:
    void playlistChanged();
    void currentTrackChanged();
    // Videos or folders dropped on the pane (position -1) or at a place in
    // its playlist window.
    void urlsDropped(const QList<QUrl> &urls, int position);
    // Entries of another pane's playlist dropped here.
    void entriesDropped(const Gwenview::WallEntries &entries, int position);
    // These rows are to move to the pane with that number; one past the
    // last pane, or 0, asks for a new pane.
    void moveRequested(const QList<int> &rows, int number);
    void audioRequested();
    void closeRequested();
    void stateChanged();
    void playbackIntentChanged(bool);
    void showInBrowserRequested();
    void contextMenuRequested(QPoint globalPos);
    void enlargeRequested();

protected:
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragMoveEvent(QDragMoveEvent *) override;
    void dropEvent(QDropEvent *) override;
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

private:
    void loadTrack(int index);
    // The entries changed rows; rowsAfter says where each one went, -1 for
    // those that left, and is empty for a playlist that is new altogether.
    void restructured(const QList<int> &rowsAfter);
    void handleEndOfMedia();
    int followingIndex(bool advance);
    int precedingIndex() const;
    void rebuildShuffleOrder();
    struct PaneKey;
    static const QList<PaneKey> &paneKeys();
    static const PaneKey *paneKey(int key);
    bool handleKey(int key);
    bool acceptsDrop(const QMimeData *data) const;
    void updateTime();
    void updateState();
    void updateTitle();
    void retry();
    void applyRestore(bool allowNonSeekable = false);
    void seek();
    QPointer<QDialog> mPlaylistPanel;
    QUrl mUrl;
    QList<QUrl> mPlaylist;
    quint64 mPlaylistRevision = 0;
    QList<int> mRowsAfterChange;
    int mCurrentIndex = 0;
    quint64 mTrackGeneration = 0;
    RepeatMode mRepeatMode = NoRepeat;
    bool mShuffle = false;
    // Playlist indexes in shuffled play order; empty unless shuffling.
    QList<int> mShuffleOrder;
    QMediaPlayer *mPlayer;
    QAudioOutput *mAudio;
    QVideoWidget *mVideo;
    QToolButton *mPlayButton;
    QToolButton *mPreviousButton;
    QToolButton *mNextButton;
    QToolButton *mPlaylistButton;
    QToolButton *mAudioButton;
    QToolButton *mCloseButton;
    QToolButton *mLoopButton;
    QToolButton *mRepeatButton;
    QToolButton *mShuffleButton;
    QToolButton *mEnlargeButton;
    QToolButton *mMenuButton;
    QWidget *mTitleBar;
    QWidget *mControlBar;
    QSlider *mSeekSlider;
    QLabel *mTime;
    QLabel *mError;
    QLabel *mTitle;
    QLabel *mNumber;
    QStackedWidget *mSurface;
    QTimer *mSeekTimer;
    int mPaneNumber = 0;
    bool mRestoreFallbackScheduled = false;
    bool mSelected = false, mWallMuted = false, mIntent = true, mSuspended = false, mFailed = false;
    bool mEnlarged = false;
    qint64 mRestorePosition = -1;
};
}
#endif
