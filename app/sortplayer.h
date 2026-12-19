/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef SORTPLAYER_H
#define SORTPLAYER_H
#include <KFileItem>
#include <QHash>
#include <QUrl>
#include <QWidget>
class QAudioOutput;
class QLabel;
class QMediaPlayer;
class QSlider;
class QStackedWidget;
class QTimer;
class QToolButton;
class QVideoWidget;
class KSqueezedTextLabel;
namespace Gwenview
{
// The small player under a Sort pane's file list. Videos and audio play on
// a loop as soon as they are shown, images are drawn to fit, and anything
// else shows its icon and details.
class SortPlayer : public QWidget
{
    Q_OBJECT
public:
    explicit SortPlayer(QWidget *parent = nullptr);
    void showItem(const KFileItem &item);
    void clear();
    KFileItem item() const
    {
        return mItem;
    }
    // The file being played, or an empty url.
    QUrl source() const;
    bool isPlaying() const;
    bool isPlayable() const
    {
        return mPlayable;
    }
    // Lets go of the file when it is one of urls or inside one, so a job can
    // move it; playing again picks it up where it was unless keepPosition is
    // false (as when another file replaced it).
    bool release(const QList<QUrl> &urls, bool keepPosition = true);
    // Stops decoding but keeps the item and its place for Space to resume.
    void suspend();
    // When the released file comes back under a new name, it continues from
    // where it was.
    void remember(const QUrl &from, const QUrl &to);
    // Files moved: what is shown follows.
    void follow(const QList<std::pair<QUrl, QUrl>> &moves);
    void togglePlayback();
    void seekBy(qint64 milliseconds);
    void setAudible(bool audible);
    void setMuted(bool muted);
    void setVolume(qreal linear);
    bool isAudible() const
    {
        return mAudible && !mMuted;
    }
    QMediaPlayer *player() const
    {
        return mPlayer;
    }
    QAudioOutput *audioOutput() const
    {
        return mAudio;
    }
    // A pane in the background pauses, and plays on when it comes back.
    void setBackground(bool background);
    // Steps through the playback speeds: 0.5×, 1×, 1.5×, 2×, 3×.
    void stepSpeed(int step);
    qreal speed() const;
Q_SIGNALS:
    // The surface or a control was clicked: its pane wants the keys.
    void activated();
    // The speaker was clicked.
    void soundRequested();
    // The video was double-clicked.
    void enlargeRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void load(qint64 position, bool play);
    void showStill();
    void updateControls();
    void updateInfo();
    void updateTime();
    QMediaPlayer *mPlayer;
    QAudioOutput *mAudio;
    QVideoWidget *mVideo;
    QLabel *mStill;
    QStackedWidget *mSurface;
    QToolButton *mPlayButton;
    QToolButton *mSoundButton;
    QToolButton *mSpeedButton;
    QSlider *mSeek;
    QLabel *mTime;
    KSqueezedTextLabel *mInfo;
    QTimer *mStillTimer;
    KFileItem mItem;
    bool mPlayable = false;
    bool mAudible = false;
    bool mMuted = false;
    bool mFailed = false;
    bool mPausedInBackground = false;
    bool mBackground = false;
    bool mClickToggled = false;
    int mSpeedIndex = 1;
    // Where a released or suspended file was, to continue from there.
    qint64 mResumePosition = -1;
    bool mResumePlaying = false;
    QHash<QUrl, qint64> mRenamedPositions;
    qint64 mPendingSeek = -1;
};
}
#endif
