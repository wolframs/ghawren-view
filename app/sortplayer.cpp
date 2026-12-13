/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "sortplayer.h"
#include "sortoperations.h"
#include "videopane.h"
#include <KIO/Global>
#include <KLocalizedString>
#include <KSqueezedTextLabel>
#include <QAudioOutput>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QLocale>
#include <iterator>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QSlider>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <lib/mimetypeutils.h>
namespace Gwenview
{
namespace
{
QString timestamp(qint64 milliseconds)
{
    const qint64 seconds = qMax<qint64>(0, milliseconds) / 1000;
    const QString remainder = QString::number(seconds % 60).rightJustified(2, QLatin1Char('0'));
    if (seconds >= 3600)
        return QStringLiteral("%1:%2:%3").arg(seconds / 3600).arg(QString::number((seconds / 60) % 60).rightJustified(2, QLatin1Char('0')), remainder);
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(remainder);
}
bool isVideo(const KFileItem &item)
{
    return !item.isNull() && !item.isDir() && MimeTypeUtils::fileItemKind(item) == MimeTypeUtils::KIND_VIDEO;
}
bool isAudio(const KFileItem &item)
{
    return !item.isNull() && !item.isDir() && item.mimetype().startsWith(QLatin1String("audio/"));
}
bool covers(const QUrl &outer, const QUrl &url)
{
    return outer.matches(url, QUrl::StripTrailingSlash) || outer.isParentOf(url);
}
constexpr qreal Speeds[] = {0.5, 1.0, 1.5, 2.0, 3.0};
}
SortPlayer::SortPlayer(QWidget *parent)
    : QWidget(parent)
{
    mPlayer = new QMediaPlayer(this);
    mAudio = new QAudioOutput(this);
    mPlayer->setAudioOutput(mAudio);
    mPlayer->setLoops(QMediaPlayer::Infinite);
    mVideo = new QVideoWidget(this);
    mVideo->setAspectRatioMode(Qt::KeepAspectRatio);
    mPlayer->setVideoOutput(mVideo);
    mStill = new QLabel(this);
    mStill->setAlignment(Qt::AlignCenter);
    mStill->setWordWrap(true);
    mStill->setMinimumSize(1, 1);
    mStill->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    mStill->setForegroundRole(QPalette::PlaceholderText);
    mSurface = new QStackedWidget(this);
    mSurface->addWidget(mVideo);
    mSurface->addWidget(mStill);
    mSurface->setMinimumHeight(60);
    mSurface->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    // Videos sit on black whatever the theme, like any player.
    mSurface->setAutoFillBackground(true);
    QPalette surface = mSurface->palette();
    surface.setColor(QPalette::Window, Qt::black);
    mSurface->setPalette(surface);
    mStill->setAutoFillBackground(true);
    mStill->setPalette(palette());

    mPlayButton = new QToolButton(this);
    mPlayButton->setAutoRaise(true);
    mSeek = new QSlider(Qt::Horizontal, this);
    mSeek->setFocusPolicy(Qt::NoFocus);
    mSeek->setEnabled(false);
    mTime = new QLabel(this);
    mTime->setMinimumWidth(mTime->fontMetrics().horizontalAdvance(QStringLiteral("0:00:00 / 0:00:00")));
    mTime->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    mSoundButton = new QToolButton(this);
    mSoundButton->setAutoRaise(true);
    mSoundButton->setObjectName(QStringLiteral("sortPlayerSound"));
    mSpeedButton = new QToolButton(this);
    mSpeedButton->setAutoRaise(true);
    mSpeedButton->setFocusPolicy(Qt::NoFocus);
    mSpeedButton->setToolTip(i18n("Playback speed; click for the next, [ and ] step down and up"));
    for (auto button : {mPlayButton, mSoundButton}) {
        button->setFocusPolicy(Qt::NoFocus);
        button->setIconSize(QSize(22, 22));
    }
    mInfo = new KSqueezedTextLabel(this);
    mInfo->setTextElideMode(Qt::ElideMiddle);
    mInfo->setTextInteractionFlags(Qt::TextSelectableByMouse);
    // Selectable to copy a name, but never holding the keyboard.
    mInfo->setFocusPolicy(Qt::NoFocus);

    auto controls = new QHBoxLayout;
    controls->setContentsMargins(4, 0, 4, 0);
    controls->setSpacing(4);
    controls->addWidget(mPlayButton);
    controls->addWidget(mSeek, 1);
    controls->addWidget(mTime);
    controls->addWidget(mSpeedButton);
    controls->addWidget(mSoundButton);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 2);
    layout->setSpacing(2);
    layout->addWidget(mSurface, 1);
    layout->addLayout(controls);
    layout->addWidget(mInfo);
    mInfo->setContentsMargins(6, 0, 6, 0);

    connect(mPlayButton, &QToolButton::clicked, this, [this] {
        togglePlayback();
        Q_EMIT activated();
    });
    connect(mSoundButton, &QToolButton::clicked, this, &SortPlayer::soundRequested);
    connect(mSpeedButton, &QToolButton::clicked, this, [this] {
        stepSpeed(mSpeedIndex + 1 < int(std::size(Speeds)) ? 1 : -mSpeedIndex);
        Q_EMIT activated();
    });
    // Reaching for a pane's timeline is working in that pane.
    connect(mSeek, &QSlider::sliderPressed, this, &SortPlayer::activated);
    connect(mPlayer, &QMediaPlayer::positionChanged, this, &SortPlayer::updateTime);
    connect(mPlayer, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
        mSeek->setRange(0, int(qMin<qint64>(duration, INT_MAX)));
        mSeek->setPageStep(10000);
        mSeek->setSingleStep(5000);
        updateTime();
        updateInfo();
    });
    connect(mPlayer, &QMediaPlayer::metaDataChanged, this, &SortPlayer::updateInfo);
    connect(mPlayer, &QMediaPlayer::playbackStateChanged, this, &SortPlayer::updateControls);
    connect(mPlayer, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if ((status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia) && mPendingSeek >= 0) {
            const qint64 position = mPendingSeek;
            mPendingSeek = -1;
            if (mPlayer->isSeekable())
                mPlayer->setPosition(position);
        }
        updateControls();
    });
    connect(mPlayer, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error error, const QString &message) {
        if (error == QMediaPlayer::NoError || mPlayer->source().isEmpty())
            return;
        mFailed = true;
        mStill->setPixmap({});
        mStill->setText(i18n("Cannot play %1:\n%2", mItem.name(), message));
        mSurface->setCurrentWidget(mStill);
        updateControls();
    });
    connect(mSeek, &QSlider::sliderMoved, mPlayer, &QMediaPlayer::setPosition);
    connect(mSeek, &QSlider::actionTriggered, this, [this](int action) {
        if (action != QAbstractSlider::SliderMove)
            mPlayer->setPosition(mSeek->sliderPosition());
    });
    mVideo->installEventFilter(this);
    mStill->installEventFilter(this);
    mStillTimer = new QTimer(this);
    mStillTimer->setSingleShot(true);
    mStillTimer->setInterval(120);
    connect(mStillTimer, &QTimer::timeout, this, [this] {
        if (mSurface->currentWidget() == mStill && !mFailed && !mItem.isNull())
            showStill();
    });
    clear();
}
QUrl SortPlayer::source() const
{
    return mPlayer->source();
}
bool SortPlayer::isPlaying() const
{
    return mPlayer->playbackState() == QMediaPlayer::PlayingState;
}
void SortPlayer::clear()
{
    mItem = KFileItem();
    mPlayable = false;
    mFailed = false;
    mResumePosition = -1;
    mPendingSeek = -1;
    mPausedInBackground = false;
    mPlayer->stop();
    mPlayer->setSource(QUrl());
    mStill->setPixmap({});
    mStill->setText(i18n("Click a file to preview it here"));
    mSurface->setCurrentWidget(mStill);
    updateInfo();
    updateControls();
}
void SortPlayer::showItem(const KFileItem &item)
{
    if (item.isNull()) {
        clear();
        return;
    }
    // The same video again keeps playing where it is.
    if (!mFailed && mItem.url() == item.url() && !mPlayer->source().isEmpty()) {
        mItem = item;
        updateInfo();
        return;
    }
    mItem = item;
    mFailed = false;
    mPendingSeek = -1;
    mPlayable = isVideo(item) || isAudio(item);
    if (mPlayable) {
        load(mRenamedPositions.take(item.url()), true);
    } else {
        mResumePosition = -1;
        mPlayer->stop();
        mPlayer->setSource(QUrl());
        showStill();
    }
    updateInfo();
    updateControls();
}
void SortPlayer::load(qint64 position, bool play)
{
    mResumePosition = -1;
    mFailed = false;
    mPendingSeek = position > 0 ? position : -1;
    if (isVideo(mItem)) {
        mSurface->setCurrentWidget(mVideo);
    } else {
        showStill();
    }
    mPlayer->setSource(mItem.url());
    mPlayer->setPlaybackRate(Speeds[mSpeedIndex]);
    // A pane in the background waits with what it was given.
    if (play && mBackground) {
        mPausedInBackground = true;
        play = false;
    }
    if (play)
        mPlayer->play();
    else
        mPlayer->pause();
}
void SortPlayer::showStill()
{
    mSurface->setCurrentWidget(mStill);
    mStill->setText(QString());
    if (mItem.isNull())
        return;
    if (MimeTypeUtils::fileItemKind(mItem) == MimeTypeUtils::KIND_RASTER_IMAGE && mItem.isLocalFile()) {
        QImageReader reader(mItem.localPath());
        reader.setAutoTransform(true);
        const QSize full = reader.size();
        const QSize room = mStill->size() * devicePixelRatioF();
        if (full.isValid() && (full.width() > room.width() || full.height() > room.height()))
            reader.setScaledSize(full.scaled(room, Qt::KeepAspectRatio));
        const QImage image = reader.read();
        if (!image.isNull()) {
            QPixmap pixmap = QPixmap::fromImage(image);
            pixmap.setDevicePixelRatio(devicePixelRatioF());
            mStill->setPixmap(pixmap);
            return;
        }
    }
    const int extent = qBound(32, qMin(mStill->width(), mStill->height()) / 2, 128);
    mStill->setPixmap(QIcon::fromTheme(mItem.iconName(), QIcon::fromTheme(QStringLiteral("unknown"))).pixmap(extent, extent));
}
bool SortPlayer::release(const QList<QUrl> &urls)
{
    const QUrl playing = mPlayer->source();
    if (playing.isEmpty() || !std::any_of(urls.cbegin(), urls.cend(), [&playing](const QUrl &url) {
            return covers(url, playing);
        }))
        return false;
    suspend();
    return true;
}
void SortPlayer::suspend()
{
    if (mPlayer->source().isEmpty())
        return;
    mResumePosition = mPlayer->position();
    mResumePlaying = isPlaying();
    mPlayer->stop();
    mPlayer->setSource(QUrl());
    updateControls();
}
void SortPlayer::follow(const UrlMoves &moves)
{
    for (const auto &[from, to] : moves) {
        // Another file arrived under the name being played: let go of the
        // old one, so Space plays what is there now.
        if (!mPlayer->source().isEmpty() && to.matches(mPlayer->source(), QUrl::StripTrailingSlash))
            suspend();
        remember(from, to);
    }
    // A file shown here moved away: it is shown, and plays, from its new place.
    if (!mItem.isNull()) {
        const QUrl moved = SortOperations::relocated(mItem.url(), moves);
        if (moved != mItem.url() && mPlayer->source().isEmpty()) {
            mResumePosition = mRenamedPositions.value(moved, mResumePosition);
            mItem = KFileItem(moved, mItem.mimetype(), mItem.mode());
            updateInfo();
        }
    }
}
void SortPlayer::remember(const QUrl &from, const QUrl &to)
{
    if (mItem.isNull() || mResumePosition < 0 || !covers(from, mItem.url()))
        return;
    mRenamedPositions.insert(to, mResumePosition);
}
void SortPlayer::togglePlayback()
{
    if (!mPlayable || mItem.isNull())
        return;
    if (mPlayer->source().isEmpty() || mFailed) {
        load(mResumePosition, true);
    } else if (isPlaying()) {
        mPlayer->pause();
    } else {
        mPlayer->play();
    }
    updateControls();
}
void SortPlayer::seekBy(qint64 milliseconds)
{
    if (mPlayer->source().isEmpty() || !mPlayer->isSeekable())
        return;
    const qint64 duration = mPlayer->duration();
    qint64 target = mPlayer->position() + milliseconds;
    target = qMax<qint64>(0, duration > 0 ? qMin(target, duration - 1) : target);
    mPlayer->setPosition(target);
}
void SortPlayer::setAudible(bool audible)
{
    mAudible = audible;
    mAudio->setMuted(!mAudible || mMuted);
    updateControls();
}
void SortPlayer::setMuted(bool muted)
{
    mMuted = muted;
    mAudio->setMuted(!mAudible || mMuted);
    updateControls();
}
void SortPlayer::setVolume(qreal linear)
{
    mAudio->setVolume(linear);
}
void SortPlayer::updateControls()
{
    const bool loaded = !mPlayer->source().isEmpty() && !mFailed;
    const bool playing = loaded && isPlaying();
    mPlayButton->setEnabled(mPlayable);
    mPlayButton->setIcon(wallIcon({playing ? "media-playback-pause" : "media-playback-start"}));
    mPlayButton->setToolTip(playing ? i18n("Pause (Space)") : i18n("Play (Space)"));
    mSeek->setEnabled(loaded && mPlayer->isSeekable());
    mSoundButton->setEnabled(mPlayable);
    mSpeedButton->setText(QStringLiteral("%1×").arg(QLocale().toString(Speeds[mSpeedIndex])));
    mSpeedButton->setVisible(mPlayable);
    mSoundButton->setIcon(wallIcon({isAudible() ? "audio-volume-high" : "audio-volume-muted"}));
    mSoundButton->setToolTip(mMuted     ? i18n("Sort mode is muted; click to hear this pane")
                                 : mAudible ? i18n("You hear this pane; click to mute")
                                            : i18n("Listen to this pane; the others go quiet"));
    if (!loaded) {
        mSeek->setValue(0);
        mTime->setText(mResumePosition > 0 && mPlayable ? timestamp(mResumePosition) : QString());
    }
}
void SortPlayer::updateTime()
{
    const qint64 position = mPlayer->position();
    if (!mSeek->isSliderDown())
        mSeek->setValue(int(qMin<qint64>(position, INT_MAX)));
    const qint64 duration = mPlayer->duration();
    mTime->setText(duration > 0 ? QStringLiteral("%1 / %2").arg(timestamp(position), timestamp(duration)) : timestamp(position));
}
void SortPlayer::updateInfo()
{
    if (mItem.isNull()) {
        mInfo->setText(QString());
        mInfo->setToolTip(QString());
        return;
    }
    QStringList parts{mItem.name()};
    if (mItem.isDir()) {
        parts << i18n("Folder; Enter opens it");
    } else {
        if (!mPlayer->source().isEmpty()) {
            const QSize resolution = mPlayer->metaData().value(QMediaMetaData::Resolution).toSize();
            if (resolution.isValid())
                parts << QStringLiteral("%1×%2").arg(resolution.width()).arg(resolution.height());
            if (mPlayer->duration() > 0)
                parts << timestamp(mPlayer->duration());
        }
        parts << KIO::convertSize(mItem.size());
        parts << QLocale().toString(mItem.time(KFileItem::ModificationTime), QLocale::ShortFormat);
    }
    const QString text = parts.join(QStringLiteral(" · "));
    mInfo->setText(text);
    mInfo->setToolTip(text);
}
void SortPlayer::setBackground(bool background)
{
    mBackground = background;
    // Also while a file is still opening: it would start playing once open.
    if (background && !mPlayer->source().isEmpty() && mPlayer->playbackState() != QMediaPlayer::PausedState) {
        mPlayer->pause();
        mPausedInBackground = true;
    } else if (!background && mPausedInBackground) {
        mPausedInBackground = false;
        if (!mPlayer->source().isEmpty() && !mFailed)
            mPlayer->play();
    }
}
void SortPlayer::stepSpeed(int step)
{
    mSpeedIndex = qBound(0, mSpeedIndex + step, int(std::size(Speeds)) - 1);
    mPlayer->setPlaybackRate(Speeds[mSpeedIndex]);
    updateControls();
    updateInfo();
}
qreal SortPlayer::speed() const
{
    return Speeds[mSpeedIndex];
}
bool SortPlayer::eventFilter(QObject *watched, QEvent *event)
{
    const bool surface = watched == mVideo || watched == mStill;
    if (surface && event->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
        // In the pane you work in, a click plays or pauses. Elsewhere it
        // brings that pane forward first, playing, not paused.
        if (mAudible) {
            togglePlayback();
        } else if (!isPlaying() && !mPausedInBackground) {
            togglePlayback();
        }
        Q_EMIT activated();
        return true;
    }
    if (surface && event->type() == QEvent::MouseButtonDblClick && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
        // The first click of the two paused or played; take that back.
        togglePlayback();
        Q_EMIT enlargeRequested();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}
void SortPlayer::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    // Images are decoded at the size they are shown; dragging a splitter
    // redraws them once it rests.
    if (mSurface->currentWidget() == mStill && !mFailed && !mItem.isNull())
        mStillTimer->start();
}
}
#include "moc_sortplayer.cpp"
