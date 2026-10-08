/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "videopane.h"
#include <KLocalizedString>
#include <QApplication>
#include <QAudioOutput>
#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <QWheelEvent>
namespace Gwenview
{
namespace
{
QString timestamp(qint64 milliseconds)
{
    const qint64 seconds = qMax<qint64>(0, milliseconds) / 1000;
    const QString minutes = QString::number((seconds / 60) % 60).rightJustified(2, QLatin1Char('0'));
    const QString remainder = QString::number(seconds % 60).rightJustified(2, QLatin1Char('0'));
    if (seconds >= 3600)
        return QStringLiteral("%1:%2:%3").arg(seconds / 3600).arg(minutes, remainder);
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(remainder);
}
}
VideoPane::VideoPane(const QUrl &url, QWidget *parent, bool initialPlaying)
    : QFrame(parent)
    , mUrl(url)
    , mPlayer(new QMediaPlayer(this))
    , mAudio(new QAudioOutput(this))
    , mVideo(new QVideoWidget(this))
    , mPlayButton(new QToolButton(this))
    , mAudioButton(new QToolButton(this))
    , mCloseButton(new QToolButton(this))
    , mSeekSlider(new QSlider(Qt::Horizontal, this))
    , mTime(new QLabel(this))
    , mError(new QLabel(this))
    , mTitle(new QLabel(this))
    , mNumber(new QLabel(this))
    , mSurface(new QStackedWidget(this))
    , mSeekTimer(new QTimer(this))
    , mIntent(initialPlaying)
{
    setObjectName(QStringLiteral("videoPane"));
    setProperty("audible", false);
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *before, QWidget *after) {
        if ((before && isAncestorOf(before)) || (after && isAncestorOf(after)))
            update();
    });
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(220, 180);
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QWidget::customContextMenuRequested, this, [this](QPoint p) {
        Q_EMIT contextMenuRequested(mapToGlobal(p));
    });
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);
    auto header = new QHBoxLayout;
    mTitle->setTextFormat(Qt::PlainText);
    mTitle->setMinimumWidth(0);
    mTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    header->addWidget(mNumber);
    header->addWidget(mTitle, 1);
    mAudioButton->setObjectName(QStringLiteral("listenButton"));
    mAudioButton->setCheckable(true);
    connect(mAudioButton, &QToolButton::clicked, this, &VideoPane::audioRequested);
    header->addWidget(mAudioButton);
    mCloseButton->setObjectName(QStringLiteral("closePaneButton"));
    mCloseButton->setIcon(QIcon::fromTheme(QStringLiteral("window-close")));
    connect(mCloseButton, &QToolButton::clicked, this, &VideoPane::closeRequested);
    header->addWidget(mCloseButton);
    layout->addLayout(header);
    mVideo->setMinimumSize(1, 1);
    mVideo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    mVideo->setFocusPolicy(Qt::StrongFocus);
    mVideo->installEventFilter(this);
    mSurface->addWidget(mVideo);
    auto errorPanel = new QWidget(this);
    auto errors = new QVBoxLayout(errorPanel);
    mError->setMinimumWidth(0);
    mError->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    mError->setWordWrap(true);
    mError->setTextFormat(Qt::PlainText);
    errors->addStretch();
    errors->addWidget(mError);
    auto retryButton = new QToolButton(errorPanel);
    retryButton->setObjectName(QStringLiteral("retryButton"));
    retryButton->setText(i18n("Retry"));
    retryButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    retryButton->setIcon(QIcon::fromTheme(QStringLiteral("view-refresh")));
    connect(retryButton, &QToolButton::clicked, this, &VideoPane::retry);
    errors->addWidget(retryButton);
    auto showButton = new QToolButton(errorPanel);
    showButton->setObjectName(QStringLiteral("showInBrowserButton"));
    showButton->setText(i18n("Show in browser"));
    connect(showButton, &QToolButton::clicked, this, &VideoPane::showInBrowserRequested);
    errors->addWidget(showButton);
    errors->addStretch();
    mSurface->addWidget(errorPanel);
    layout->addWidget(mSurface, 1);
    auto controls = new QHBoxLayout;
    mPlayButton->setObjectName(QStringLiteral("playPauseButton"));
    connect(mPlayButton, &QToolButton::clicked, this, &VideoPane::togglePlayback);
    controls->addWidget(mPlayButton);
    mSeekSlider->setObjectName(QStringLiteral("seekSlider"));
    mSeekSlider->setRange(0, 10000);
    mSeekSlider->setEnabled(false);
    mSeekSlider->setFocusPolicy(Qt::StrongFocus);
    mSeekSlider->setMouseTracking(true);
    mSeekSlider->installEventFilter(this);
    mSeekTimer->setSingleShot(true);
    mSeekTimer->setInterval(100);
    connect(mSeekTimer, &QTimer::timeout, this, &VideoPane::seek);
    connect(mSeekSlider, &QSlider::valueChanged, this, [this] {
        if (!mSeekTimer->isActive())
            mSeekTimer->start();
    });
    connect(mSeekSlider, &QSlider::sliderReleased, this, [this] {
        mSeekTimer->stop();
        seek();
    });
    controls->addWidget(mSeekSlider, 1);
    mTime->setAlignment(Qt::AlignRight);
    mTime->setMinimumWidth(mTime->fontMetrics().horizontalAdvance(QStringLiteral("00:00 / 00:00")));
    controls->addWidget(mTime);
    layout->addLayout(controls);
    mAudio->setMuted(true);
    mAudio->setVolume(0.6);
    mPlayer->setAudioOutput(mAudio);
    mPlayer->setVideoOutput(mVideo);
    mPlayer->setLoops(QMediaPlayer::Infinite);
    connect(mPlayer, &QMediaPlayer::positionChanged, this, &VideoPane::updateTime);
    connect(mPlayer, &QMediaPlayer::durationChanged, this, [this] {
        updateState();
        applyRestore();
    });
    connect(mPlayer, &QMediaPlayer::seekableChanged, this, [this] {
        updateState();
        applyRestore();
    });
    connect(mPlayer, &QMediaPlayer::playbackStateChanged, this, &VideoPane::updateState);
    connect(mPlayer, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia && mPlayer->loops() != QMediaPlayer::Infinite)
            setPlaybackIntent(false);
        updateState();
        applyRestore();
    });
    connect(mPlayer, &QMediaPlayer::hasAudioChanged, this, &VideoPane::updateState);
    connect(mPlayer, &QMediaPlayer::metaDataChanged, this, &VideoPane::updateState);
    connect(mPlayer, &QMediaPlayer::playbackRateChanged, this, &VideoPane::updateState);
    connect(mPlayer, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error error, const QString &message) {
        if (error == QMediaPlayer::NoError)
            return;
        mFailed = true;
        mError->setText(i18n("%1\nPlayback failed: %2", mUrl.fileName(), message.isEmpty() ? i18n("The source could not be opened.") : message));
        updateState();
    });
    updateState();
    mPlayer->setSource(url);
    if (mIntent)
        mPlayer->play();
}
QUrl VideoPane::url() const
{
    return mUrl;
}
void VideoPane::setPaneNumber(int number)
{
    mPaneNumber = number;
    updateState();
}
void VideoPane::setAudible(bool audible)
{
    setAudioState(audible, false);
}
void VideoPane::setAudioState(bool selected, bool wallMuted)
{
    mSelected = selected;
    mWallMuted = wallMuted;
    mAudio->setMuted(!selected || wallMuted);
    setProperty("audible", selected && !wallMuted);
    updateState();
    update();
}
void VideoPane::setVolume(qreal linear)
{
    mAudio->setVolume(qBound<qreal>(0, linear, 1));
}
QString VideoPane::stateDescription() const
{
    if (mFailed)
        return i18n("Failed");
    const auto status = mPlayer->mediaStatus();
    if (status == QMediaPlayer::NoMedia || status == QMediaPlayer::LoadingMedia)
        return i18n("Loading");
    if (status == QMediaPlayer::EndOfMedia)
        return i18n("Ended");
    QString state = mSuspended && mIntent ? i18n("Will resume") : mPlayer->playbackState() == QMediaPlayer::PlayingState ? i18n("Playing") : i18n("Paused");
    if (!mPlayer->hasAudio() && status != QMediaPlayer::InvalidMedia)
        state += i18n(" · No audio");
    if (mSelected)
        state += mWallMuted ? i18n(" · Source muted") : i18n(" · Audio source");
    return state;
}
void VideoPane::updateTitle()
{
    const QString name = mUrl.fileName().isEmpty() ? mUrl.toDisplayString() : mUrl.fileName();
    mTitle->setText(mTitle->fontMetrics().elidedText(name, Qt::ElideMiddle, mTitle->width()));
    mNumber->setText(mPaneNumber > 0 ? QString::number(mPaneNumber) : QString());
    mAudioButton->setToolButtonStyle(width() < 360 ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    mPlayButton->setToolButtonStyle(width() < 360 ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
}
void VideoPane::updateState()
{
    const QString identity = i18n("Pane %1: %2", mPaneNumber, mUrl.fileName());
    const QString state = stateDescription();
    const bool playing = mPlayer->playbackState() == QMediaPlayer::PlayingState;
    mPlayButton->setIcon(QIcon::fromTheme(playing ? QStringLiteral("media-playback-pause") : QStringLiteral("media-playback-start")));
    mPlayButton->setText(mFailed                                                                                                       ? i18n("Failed")
                             : mPlayer->mediaStatus() == QMediaPlayer::NoMedia || mPlayer->mediaStatus() == QMediaPlayer::LoadingMedia ? i18n("Loading")
                             : mSuspended && mIntent                                                                                   ? i18n("Will resume")
                             : playing                                                                                                 ? i18n("Pause")
                             : mPlayer->mediaStatus() == QMediaPlayer::EndOfMedia                                                      ? i18n("Replay")
                                                                                                                                       : i18n("Paused"));
    const QString action = mSuspended && mIntent ? i18n("Keep paused") : playing ? i18n("Pause") : i18n("Play");
    mPlayButton->setToolTip(identity + QStringLiteral(" — ") + state + QStringLiteral(" — ") + action);
    mPlayButton->setAccessibleName(identity + QStringLiteral(" — ") + action);
    mPlayButton->setEnabled(!mFailed);
    mAudioButton->setChecked(mSelected);
    mAudioButton->setText(mSelected ? i18n("Source") : i18n("Listen"));
    mAudioButton->setIcon(QIcon::fromTheme(mSelected && !mWallMuted ? QStringLiteral("audio-volume-high") : QStringLiteral("audio-volume-muted")));
    mAudioButton->setToolTip(i18n("Choose audio source — %1 — %2", identity, state));
    mAudioButton->setAccessibleName(mAudioButton->toolTip());
    mCloseButton->setToolTip(i18n("Close %1", identity));
    mCloseButton->setAccessibleName(mCloseButton->toolTip());
    mSeekSlider->setAccessibleName(i18n("Position — %1", identity));
    mSeekSlider->setEnabled(!mFailed && mPlayer->isSeekable() && mPlayer->duration() > 0);
    mSurface->setCurrentIndex(mFailed ? 1 : 0);
    QString details = mUrl.toDisplayString() + QStringLiteral("\n") + state;
    const auto metadata = mPlayer->metaData();
    for (const auto key :
         {QMediaMetaData::Resolution, QMediaMetaData::VideoFrameRate, QMediaMetaData::FileFormat, QMediaMetaData::VideoCodec, QMediaMetaData::AudioCodec}) {
        const QString value = metadata.stringValue(key);
        if (!value.isEmpty())
            details += QStringLiteral("\n") + QMediaMetaData::metaDataKeyToString(key) + QStringLiteral(": ") + value;
    }
    if (!qFuzzyCompare(mPlayer->playbackRate(), qreal(1)))
        details += i18n("\nSpeed: %1×", mPlayer->playbackRate());
    mTitle->setToolTip(details);
    setAccessibleName(identity);
    setAccessibleDescription(state);
    updateTitle();
    updateTime();
    Q_EMIT stateChanged();
}
void VideoPane::setPlaybackIntent(bool playing)
{
    const bool changed = mIntent != playing;
    mIntent = playing;
    if (playing && !mSuspended && !mFailed && mRestorePosition < 0) {
        if (mPlayer->mediaStatus() == QMediaPlayer::EndOfMedia)
            mPlayer->setPosition(0);
        mPlayer->play();
    } else
        mPlayer->pause();
    if (changed)
        Q_EMIT playbackIntentChanged(playing);
    updateState();
}
bool VideoPane::playbackIntent() const
{
    return mIntent;
}
void VideoPane::setSuspended(bool suspended)
{
    if (mSuspended == suspended)
        return;
    mSuspended = suspended;
    setPlaybackIntent(mIntent);
}
void VideoPane::restorePlayback(qint64 position, bool intent, int loops, qreal rate)
{
    mPlayer->pause();
    mPlayer->setLoops(loops);
    mPlayer->setPlaybackRate(rate);
    mRestorePosition = qMax<qint64>(0, position);
    const bool changed = mIntent != intent;
    mIntent = intent;
    if (changed)
        Q_EMIT playbackIntentChanged(intent);
    applyRestore();
}
void VideoPane::applyRestore(bool allowNonSeekable)
{
    if (mRestorePosition < 0 || mFailed)
        return;
    const auto status = mPlayer->mediaStatus();
    if (status == QMediaPlayer::NoMedia || status == QMediaPlayer::LoadingMedia || status == QMediaPlayer::InvalidMedia)
        return;
    if (mRestorePosition > 0 && !allowNonSeekable && (!mPlayer->isSeekable() || mPlayer->duration() <= 0)) {
        // Some backends announce LoadedMedia before seekability. Retain the
        // snapshot briefly, then permit confirmed non-seekable media to play.
        if (!mRestoreFallbackScheduled) {
            mRestoreFallbackScheduled = true;
            QTimer::singleShot(500, this, [this] {
                mRestoreFallbackScheduled = false;
                applyRestore(true);
            });
        }
        return;
    }
    if (mPlayer->isSeekable() && mRestorePosition > 0 && mPlayer->duration() <= 0)
        return;
    if (mPlayer->isSeekable())
        mPlayer->setPosition(qMin(mRestorePosition, mPlayer->duration()));
    mRestorePosition = -1;
    setPlaybackIntent(mIntent);
}
void VideoPane::retry()
{
    mFailed = false;
    mPlayer->setSource(QUrl());
    mPlayer->setSource(mUrl);
    updateState();
    setPlaybackIntent(mIntent);
}
void VideoPane::focusVideo()
{
    if (mFailed) {
        if (auto retryButton = findChild<QToolButton *>(QStringLiteral("retryButton")))
            retryButton->setFocus(Qt::ShortcutFocusReason);
    } else
        mVideo->setFocus(Qt::ShortcutFocusReason);
}
void VideoPane::pause()
{
    setPlaybackIntent(false);
}
void VideoPane::stop()
{
    mAudio->setMuted(true);
    mSeekTimer->stop();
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
    setPlaybackIntent(mSuspended ? !mIntent : mPlayer->playbackState() != QMediaPlayer::PlayingState);
}
void VideoPane::seek()
{
    if (mSeekSlider->isEnabled())
        mPlayer->setPosition(qRound64(mPlayer->duration() * (mSeekSlider->value() / 10000.0)));
}
void VideoPane::updateTime()
{
    const bool loading = mPlayer->mediaStatus() == QMediaPlayer::NoMedia || mPlayer->mediaStatus() == QMediaPlayer::LoadingMedia;
    mTime->setText(mFailed                       ? i18n("Failed")
                       : loading                 ? i18n("Loading")
                       : mPlayer->duration() > 0 ? QStringLiteral("%1 / %2").arg(timestamp(mPlayer->position()), timestamp(mPlayer->duration()))
                                                 : timestamp(mPlayer->position()));
    mTime->setToolTip(stateDescription());
    if (!mSeekSlider->isSliderDown() && !mSeekTimer->isActive()) {
        const QSignalBlocker blocker(mSeekSlider);
        mSeekSlider->setValue(mPlayer->duration() > 0 ? qRound(mPlayer->position() * 10000.0 / mPlayer->duration()) : 0);
    }
}
void VideoPane::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    QColor background = palette().color(QPalette::Window);
    background.setAlpha(255);
    painter.fillRect(rect(), background);
    QColor border = palette().color(mSelected ? QPalette::Highlight : QPalette::Mid);
    border.setAlpha(255);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(border, 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 3, 3);
    // Focus has its own shape cue; moving through controls never chooses sound.
    if (auto focus = QApplication::focusWidget(); focus && isAncestorOf(focus)) {
        QColor focusColor = palette().color(QPalette::WindowText);
        focusColor.setAlpha(255);
        painter.setPen(QPen(focusColor, 1, Qt::DashLine));
        painter.drawRect(QRectF(rect()).adjusted(3, 3, -3, -3));
    }
}
void VideoPane::resizeEvent(QResizeEvent *event)
{
    QFrame::resizeEvent(event);
    updateTitle();
}
bool VideoPane::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == mVideo) {
        if (event->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
            Q_EMIT audioRequested();
        else if (event->type() == QEvent::ContextMenu) {
            auto context = static_cast<QContextMenuEvent *>(event);
            Q_EMIT contextMenuRequested(context->globalPos());
            return true;
        } else if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Space) {
            togglePlayback();
            return true;
        }
    }
    if (watched == mSeekSlider) {
        if (event->type() == QEvent::Wheel) {
            if (!mSeekSlider->hasFocus()) {
                event->ignore();
                return true;
            }
            if (mSeekSlider->isEnabled()) {
                const int delta = static_cast<QWheelEvent *>(event)->angleDelta().y();
                if (delta != 0)
                    mPlayer->setPosition(qBound<qint64>(0, mPlayer->position() + (delta > 0 ? 5000 : -5000), mPlayer->duration()));
            }
            return true;
        }
        if (event->type() == QEvent::KeyPress && mSeekSlider->isEnabled()) {
            const int key = static_cast<QKeyEvent *>(event)->key();
            qint64 target = mPlayer->position();
            if (key == Qt::Key_Left || key == Qt::Key_Down)
                target -= 5000;
            else if (key == Qt::Key_Right || key == Qt::Key_Up)
                target += 5000;
            else if (key == Qt::Key_PageDown)
                target -= 30000;
            else if (key == Qt::Key_PageUp)
                target += 30000;
            else if (key == Qt::Key_Home)
                target = 0;
            else if (key == Qt::Key_End)
                target = mPlayer->duration();
            else
                return QFrame::eventFilter(watched, event);
            mPlayer->setPosition(qBound<qint64>(0, target, mPlayer->duration()));
            QToolTip::showText(mSeekSlider->mapToGlobal(mSeekSlider->rect().center()), timestamp(target), mSeekSlider);
            return true;
        }
        if (event->type() == QEvent::MouseMove && mSeekSlider->isEnabled()) {
            auto mouse = static_cast<QMouseEvent *>(event);
            const int handle = mSeekSlider->style()->pixelMetric(QStyle::PM_SliderLength, nullptr, mSeekSlider);
            const int value = QStyle::sliderValueFromPosition(0,
                                                              10000,
                                                              qRound(mouse->position().x()) - handle / 2,
                                                              qMax(1, mSeekSlider->width() - handle),
                                                              mSeekSlider->invertedAppearance());
            QToolTip::showText(mouse->globalPosition().toPoint(), timestamp(qRound64(mPlayer->duration() * value / 10000.0)), mSeekSlider);
        }
    }
    return QFrame::eventFilter(watched, event);
}
}
#include "moc_videopane.cpp"
