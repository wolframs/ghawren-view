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
class QLabel;
class QMediaPlayer;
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
Q_SIGNALS:
    void playlistChanged();
    void currentTrackChanged();
    void urlsDropped(const QList<QUrl> &urls);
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
    void handleEndOfMedia();
    void removeTrack(int index);
    int followingIndex(bool advance);
    int precedingIndex() const;
    void rebuildShuffleOrder();
    struct PaneKey;
    static const QList<PaneKey> &paneKeys();
    static const PaneKey *paneKey(int key);
    bool handleKey(int key);
    void updateTime();
    void updateState();
    void updateTitle();
    void retry();
    void applyRestore(bool allowNonSeekable = false);
    void seek();
    QPointer<QDialog> mPlaylistPanel;
    QUrl mUrl;
    QList<QUrl> mPlaylist;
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
