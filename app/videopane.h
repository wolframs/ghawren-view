/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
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

namespace Gwenview
{
class VideoPane : public QFrame
{
    Q_OBJECT
public:
    explicit VideoPane(const QUrl &url, QWidget *parent = nullptr);
    QUrl url() const;
    void setAudible(bool audible);
    void pause();
    void stop();
    QMediaPlayer *player() const;
    QAudioOutput *audioOutput() const;

Q_SIGNALS:
    void audioRequested();
    void closeRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void togglePlayback();
    void updateTime();

    QUrl mUrl;
    QMediaPlayer *mPlayer;
    QAudioOutput *mAudio;
    QVideoWidget *mVideo;
    QToolButton *mPlayButton;
    QToolButton *mAudioButton;
    QSlider *mSeekSlider;
    QLabel *mTime;
    QLabel *mError;
};
}

#endif
