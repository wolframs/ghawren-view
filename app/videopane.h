/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef VIDEOPANE_H
#define VIDEOPANE_H
#include <QFrame>
#include <QUrl>
class QAudioOutput;
class QLabel;
class QMediaPlayer;
class QSlider;
class QToolButton;
class QVideoWidget;
class QStackedWidget;
class QTimer;
namespace Gwenview
{
class VideoPane : public QFrame
{
    Q_OBJECT
public:
    explicit VideoPane(const QUrl &url, QWidget *parent = nullptr, bool initialPlaying = true);
    QUrl url() const;
    void setAudible(bool audible);
    void setPaneNumber(int number);
    void setAudioState(bool selected, bool wallMuted);
    void setVolume(qreal linear);
    QString stateDescription() const;
    void setPlaybackIntent(bool playing);
    bool playbackIntent() const;
    void setSuspended(bool suspended);
    void restorePlayback(qint64 position, bool intent, int loops, qreal rate);
    void focusVideo();
    void pause();
    void stop();
    QMediaPlayer *player() const;
    QAudioOutput *audioOutput() const;
Q_SIGNALS:
    void audioRequested();
    void closeRequested();
    void stateChanged();
    void playbackIntentChanged(bool);
    void showInBrowserRequested();
    void contextMenuRequested(QPoint globalPos);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

private:
    void togglePlayback();
    void updateTime();
    void updateState();
    void updateTitle();
    void retry();
    void applyRestore(bool allowNonSeekable = false);
    void seek();
    QUrl mUrl;
    QMediaPlayer *mPlayer;
    QAudioOutput *mAudio;
    QVideoWidget *mVideo;
    QToolButton *mPlayButton;
    QToolButton *mAudioButton;
    QToolButton *mCloseButton;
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
    qint64 mRestorePosition = -1;
};
}
#endif
