/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "videopane.h"

#include <QAudioOutput>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QMediaPlayer>
#include <QPainter>
#include <QSignalBlocker>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVideoWidget>

#include <KLocalizedString>

namespace Gwenview
{
namespace
{
QString timestamp(qint64 milliseconds)
{
    const qint64 seconds = milliseconds / 1000;
    const QString minutes = QString::number((seconds / 60) % 60).rightJustified(2, QLatin1Char('0'));
    const QString remainder = QString::number(seconds % 60).rightJustified(2, QLatin1Char('0'));
    if (seconds >= 3600) {
        return QStringLiteral("%1:%2:%3").arg(seconds / 3600).arg(minutes, remainder);
    }
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(remainder);
}
}

VideoPane::VideoPane(const QUrl &url, QWidget *parent)
    : QFrame(parent)
    , mUrl(url)
    , mPlayer(new QMediaPlayer(this))
    , mAudio(new QAudioOutput(this))
    , mVideo(new QVideoWidget(this))
    , mPlayButton(new QToolButton(this))
    , mAudioButton(new QToolButton(this))
    , mSeekSlider(new QSlider(Qt::Horizontal, this))
    , mTime(new QLabel(this))
    , mError(new QLabel(this))
{
    setObjectName(QStringLiteral("videoPane"));
    setProperty("audible", false);
    // QVideoWidget embeds a native surface. Paint its surrounding widget
    // opaquely so translucent styles do not leave stale background damage.
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(220, 180);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    auto header = new QHBoxLayout;
    auto title = new QLabel(url.fileName().isEmpty() ? url.toDisplayString() : url.fileName(), this);
    title->setToolTip(url.toDisplayString());
    title->setTextFormat(Qt::PlainText);
    title->setMinimumWidth(0);
    title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    header->addWidget(title, 1);
    mAudioButton->setObjectName(QStringLiteral("listenButton"));
    mAudioButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    mAudioButton->setCheckable(true);
    connect(mAudioButton, &QToolButton::clicked, this, &VideoPane::audioRequested);
    header->addWidget(mAudioButton);
    auto closeButton = new QToolButton(this);
    closeButton->setObjectName(QStringLiteral("closePaneButton"));
    closeButton->setIcon(QIcon::fromTheme(QStringLiteral("window-close")));
    closeButton->setToolTip(i18n("Close this video pane"));
    closeButton->setAccessibleName(i18n("Close this video pane"));
    connect(closeButton, &QToolButton::clicked, this, &VideoPane::closeRequested);
    header->addWidget(closeButton);
    layout->addLayout(header);

    mVideo->setMinimumSize(1, 1);
    mVideo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    mVideo->setFocusPolicy(Qt::StrongFocus);
    mVideo->installEventFilter(this);
    layout->addWidget(mVideo, 1);
    mError->setWordWrap(true);
    mError->setTextFormat(Qt::PlainText);
    mError->hide();
    layout->addWidget(mError);

    auto controls = new QHBoxLayout;
    mPlayButton->setObjectName(QStringLiteral("playPauseButton"));
    connect(mPlayButton, &QToolButton::clicked, this, &VideoPane::togglePlayback);
    controls->addWidget(mPlayButton);
    mSeekSlider->setObjectName(QStringLiteral("seekSlider"));
    mSeekSlider->setRange(0, 10000);
    mSeekSlider->setAccessibleName(i18n("Video position"));
    mSeekSlider->setEnabled(false);
    connect(mSeekSlider, &QSlider::valueChanged, this, [this](int value) {
        if (mPlayer->isSeekable() && mPlayer->duration() > 0) {
            mPlayer->setPosition(qRound64(mPlayer->duration() * (value / 10000.0)));
        }
    });
    controls->addWidget(mSeekSlider, 1);
    layout->addLayout(controls);
    mTime->setAlignment(Qt::AlignRight);
    layout->addWidget(mTime);

    // Every player starts muted. The wall alone chooses the audible player.
    mAudio->setMuted(true);
    mAudio->setVolume(0.6);
    mPlayer->setAudioOutput(mAudio);
    mPlayer->setVideoOutput(mVideo);
    mPlayer->setLoops(QMediaPlayer::Infinite);
    connect(mPlayer, &QMediaPlayer::positionChanged, this, &VideoPane::updateTime);
    connect(mPlayer, &QMediaPlayer::durationChanged, this, &VideoPane::updateTime);
    connect(mPlayer, &QMediaPlayer::seekableChanged, mSeekSlider, &QSlider::setEnabled);
    connect(mPlayer, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        const bool playing = state == QMediaPlayer::PlayingState;
        mPlayButton->setIcon(QIcon::fromTheme(playing ? QStringLiteral("media-playback-pause") : QStringLiteral("media-playback-start")));
        const QString label = playing ? i18n("Pause this video") : i18n("Play this video");
        mPlayButton->setToolTip(label);
        mPlayButton->setAccessibleName(label);
    });
    connect(mPlayer, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &message) {
        mError->setText(i18n("Playback failed: %1", message));
        mError->show();
    });
    setAudible(false);
    updateTime();
    mPlayer->setSource(url);
    mPlayer->play();
}

QUrl VideoPane::url() const
{
    return mUrl;
}

void VideoPane::setAudible(bool audible)
{
    mAudio->setMuted(!audible);
    mAudioButton->setChecked(audible);
    mAudioButton->setText(audible ? i18n("Listening") : i18n("Listen"));
    mAudioButton->setIcon(QIcon::fromTheme(audible ? QStringLiteral("audio-volume-high") : QStringLiteral("audio-volume-muted")));
    mAudioButton->setToolTip(i18n("Listen to this pane and mute the other panes"));
    setProperty("audible", audible);
    update();
}

void VideoPane::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    QColor background = palette().color(QPalette::Window);
    background.setAlpha(255);
    painter.fillRect(rect(), background);

    QColor border = palette().color(mAudio->isMuted() ? QPalette::Mid : QPalette::Highlight);
    border.setAlpha(255);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(border, 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 3, 3);
}

void VideoPane::pause()
{
    mPlayer->pause();
}

void VideoPane::stop()
{
    mAudio->setMuted(true);
    mPlayer->stop();
}

QMediaPlayer *VideoPane::player() const
{
    return mPlayer;
}

QAudioOutput *VideoPane::audioOutput() const
{
    return mAudio;
}

void VideoPane::togglePlayback()
{
    if (mPlayer->playbackState() == QMediaPlayer::PlayingState) {
        mPlayer->pause();
    } else {
        mPlayer->play();
    }
}

void VideoPane::updateTime()
{
    mTime->setText(QStringLiteral("%1 / %2").arg(timestamp(mPlayer->position()), timestamp(mPlayer->duration())));
    if (!mSeekSlider->isSliderDown()) {
        const QSignalBlocker blocker(mSeekSlider);
        mSeekSlider->setValue(mPlayer->duration() > 0 ? qRound(mPlayer->position() * 10000.0 / mPlayer->duration()) : 0);
    }
}

bool VideoPane::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == mVideo) {
        if (event->type() == QEvent::MouseButtonPress) {
            Q_EMIT audioRequested();
        } else if (event->type() == QEvent::KeyPress) {
            auto key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Space) {
                togglePlayback();
                return true;
            }
        }
    }
    return QFrame::eventFilter(watched, event);
}
}

#include "moc_videopane.cpp"
