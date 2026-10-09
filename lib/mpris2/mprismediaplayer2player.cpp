/*
Gwenview: an image viewer
Copyright 2018 Friedrich W. H. Kossebau <kossebau@kde.org>

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
*/

#include "mprismediaplayer2player.h"

#include <config-gwenview.h>

// lib
#include "gwenview_lib_debug.h"
#include <contextmanager.h>
#include <document/documentfactory.h>
#include <imagemetainfomodel.h>
#include <mimetypeutils.h>
#include <semanticinfo/semanticinfodirmodel.h>
#include <semanticinfo/sorteddirmodel.h>
#include <slideshow.h>
// KF
#include <KFileItem>
#include <KLocalizedString>
// Qt
#include <QAction>
#include <QAudioOutput>
#include <QDBusObjectPath>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <cmath>
#include <utility>

namespace Gwenview
{
static const double MAX_RATE = 1.0;
static const double MIN_RATE = 1.0;

MprisMediaPlayer2Player::MprisMediaPlayer2Player(const QString &objectDBusPath,
                                                 SlideShow *slideShow,
                                                 ContextManager *contextManager,
                                                 QAction *toggleSlideShowAction,
                                                 QAction *fullScreenAction,
                                                 QAction *previousAction,
                                                 QAction *nextAction,
                                                 QObject *parent)
    : DBusAbstractAdaptor(objectDBusPath, parent)
    , mSlideShow(slideShow)
    , mContextManager(contextManager)
    , mToggleSlideShowAction(toggleSlideShowAction)
    , mFullScreenAction(fullScreenAction)
    , mPreviousAction(previousAction)
    , mNextAction(nextAction)
    , mSlideShowEnabled(mToggleSlideShowAction->isEnabled())
    , mPreviousEnabled(mPreviousAction->isEnabled())
    , mNextEnabled(mNextAction->isEnabled())
{
    setAutoRelaySignals(false);
    updatePlaybackStatus();

    connect(mSlideShow, &SlideShow::stateChanged, this, &MprisMediaPlayer2Player::onSlideShowStateChanged);
    connect(mSlideShow, &SlideShow::intervalChanged, this, &MprisMediaPlayer2Player::onMetaInfoUpdated);
    connect(mContextManager, &ContextManager::currentUrlChanged, this, &MprisMediaPlayer2Player::onCurrentUrlChanged);
    connect(mSlideShow->randomAction(), &QAction::toggled, this, &MprisMediaPlayer2Player::onRandomActionToggled);
    connect(mToggleSlideShowAction, &QAction::changed, this, &MprisMediaPlayer2Player::onToggleSlideShowActionChanged);
    connect(mNextAction, &QAction::changed, this, &MprisMediaPlayer2Player::onNextActionChanged);
    connect(mPreviousAction, &QAction::changed, this, &MprisMediaPlayer2Player::onPreviousActionChanged);
}

MprisMediaPlayer2Player::~MprisMediaPlayer2Player() = default;

void MprisMediaPlayer2Player::setWallPlayer(QMediaPlayer *player, QAudioOutput *audio)
{
    if (mWallPlayer == player && mWallAudio == audio)
        return;
    for (const auto &connection : std::as_const(mWallConnections))
        disconnect(connection);
    mWallConnections.clear();
    mWallPlayer = player;
    mWallAudio = audio;
    ++mWallTrackSerial;
    mLastWallPosition = player ? player->position() : 0;
    mPositionClock.start();
    mPositionWasPlaying = player && player->playbackState() == QMediaPlayer::PlayingState;
    mPositionRate = player ? player->playbackRate() : 1;
    if (player) {
        mWallConnections.append(connect(player, &QMediaPlayer::sourceChanged, this, [this] {
            ++mWallTrackSerial;
            mLastWallPosition = 0;
            mPositionClock.restart();
            updateWallProperties();
        }));
        mWallConnections.append(connect(player, &QMediaPlayer::playbackStateChanged, this, [this] {
            updateWallProperties();
        }));
        mWallConnections.append(connect(player, &QMediaPlayer::mediaStatusChanged, this, [this] {
            updateWallProperties();
        }));
        mWallConnections.append(connect(player, &QMediaPlayer::metaDataChanged, this, &MprisMediaPlayer2Player::updateWallProperties));
        mWallConnections.append(connect(player, &QMediaPlayer::durationChanged, this, [this] {
            updateWallProperties();
        }));
        mWallConnections.append(connect(player, &QMediaPlayer::seekableChanged, this, [this] {
            updateWallProperties();
        }));
        mWallConnections.append(connect(player, &QMediaPlayer::playbackRateChanged, this, [this] {
            updateWallProperties();
        }));
        mWallConnections.append(connect(player, &QMediaPlayer::errorOccurred, this, [this] {
            updateWallProperties();
        }));
        mWallConnections.append(connect(player, &QMediaPlayer::positionChanged, this, &MprisMediaPlayer2Player::wallPositionChanged));
        mWallConnections.append(connect(player, &QObject::destroyed, this, [this] {
            mWallPlayer = nullptr;
            updateWallProperties();
        }));
    }
    if (audio) {
        mWallConnections.append(connect(audio, &QAudioOutput::volumeChanged, this, [this] {
            updateWallProperties();
        }));
        mWallConnections.append(connect(audio, &QAudioOutput::mutedChanged, this, [this] {
            updateWallProperties();
        }));
        mWallConnections.append(connect(audio, &QObject::destroyed, this, [this] {
            mWallAudio = nullptr;
            updateWallProperties();
        }));
    }
    updateWallProperties();
}
void MprisMediaPlayer2Player::setWallPlaylistState(bool next, bool previous, const QString &mode, bool shuffle)
{
    if (mWallShuffle != shuffle) {
        mWallShuffle = shuffle;
        if (mWallActive)
            signalPropertyChange(QStringLiteral("Shuffle"), isShuffle());
    }
    if (mWallNext == next && mWallPrevious == previous && mWallLoopStatus == mode)
        return;
    mWallNext = next;
    mWallPrevious = previous;
    mWallLoopStatus = mode;
    if (mWallActive) {
        signalPropertyChange(QStringLiteral("CanGoNext"), canGoNext());
        signalPropertyChange(QStringLiteral("CanGoPrevious"), canGoPrevious());
        signalPropertyChange(QStringLiteral("LoopStatus"), loopStatus());
    }
}
QString MprisMediaPlayer2Player::loopStatus() const
{
    return mWallActive ? mWallLoopStatus : QStringLiteral("None");
}
void MprisMediaPlayer2Player::setLoopStatus(const QString &mode)
{
    if (mWallActive && mWallPlayer && (mode == QStringLiteral("None") || mode == QStringLiteral("Track") || mode == QStringLiteral("Playlist")))
        Q_EMIT loopStatusRequested(mode);
}
void MprisMediaPlayer2Player::setWallActive(bool active)
{
    if (mWallActive == active)
        return;
    mWallActive = active;
    if (!active)
        onCurrentUrlChanged(mContextManager->currentUrl());
    else if (mCurrentDocument) {
        disconnect(mCurrentDocument.data(), nullptr, this, nullptr);
        mCurrentDocument = Document::Ptr();
    }
    updatePlaybackStatus();
    signalPropertyChange(QStringLiteral("PlaybackStatus"), playbackStatus());
    signalPropertyChange(QStringLiteral("Metadata"), metadata());
    signalPropertyChange(QStringLiteral("CanPlay"), canPlay());
    signalPropertyChange(QStringLiteral("CanPause"), canPause());
    signalPropertyChange(QStringLiteral("CanGoNext"), canGoNext());
    signalPropertyChange(QStringLiteral("CanGoPrevious"), canGoPrevious());
    signalPropertyChange(QStringLiteral("CanSeek"), canSeek());
    signalPropertyChange(QStringLiteral("Rate"), rate());
    signalPropertyChange(QStringLiteral("MinimumRate"), minimumRate());
    signalPropertyChange(QStringLiteral("MaximumRate"), maximumRate());
    signalPropertyChange(QStringLiteral("Volume"), volume());
    signalPropertyChange(QStringLiteral("Shuffle"), isShuffle());
    signalPropertyChange(QStringLiteral("LoopStatus"), loopStatus());
}
QString MprisMediaPlayer2Player::wallTrackPath() const
{
    return QStringLiteral("/org/ghawren_view/wall/track%1").arg(mWallTrackSerial);
}
void MprisMediaPlayer2Player::updateWallProperties()
{
    if (!mWallActive)
        return;
    if (mWallPlayer) {
        const bool playing = mWallPlayer->playbackState() == QMediaPlayer::PlayingState;
        const qreal currentRate = mWallPlayer->playbackRate();
        if (playing != mPositionWasPlaying || !qFuzzyCompare(currentRate, mPositionRate)) {
            mLastWallPosition = mWallPlayer->position();
            mPositionClock.restart();
            mPositionWasPlaying = playing;
            mPositionRate = currentRate;
        }
    }
    updatePlaybackStatus();
    signalPropertyChange(QStringLiteral("PlaybackStatus"), playbackStatus());
    signalPropertyChange(QStringLiteral("Metadata"), metadata());
    signalPropertyChange(QStringLiteral("CanPlay"), canPlay());
    signalPropertyChange(QStringLiteral("CanPause"), canPause());
    signalPropertyChange(QStringLiteral("CanSeek"), canSeek());
    signalPropertyChange(QStringLiteral("Rate"), rate());
    signalPropertyChange(QStringLiteral("Volume"), volume());
}
void MprisMediaPlayer2Player::wallPositionChanged(qint64 current)
{
    if (!mWallPlayer)
        return;
    const qint64 expected = mLastWallPosition + (mPositionWasPlaying ? qRound64(mPositionClock.elapsed() * mPositionRate) : 0);
    if (mWallActive && !mExplicitSeek && qAbs(current - expected) > 500)
        Q_EMIT Seeked(current * 1000);
    mLastWallPosition = current;
    mPositionClock.restart();
    mPositionWasPlaying = mWallPlayer->playbackState() == QMediaPlayer::PlayingState;
    mPositionRate = mWallPlayer->playbackRate();
}

bool MprisMediaPlayer2Player::updatePlaybackStatus()
{
    const QString newStatus = mWallActive ? (!mWallPlayer || mWallPlayer->playbackState() == QMediaPlayer::StoppedState ? QStringLiteral("Stopped")
                                                 : mWallPlayer->playbackState() == QMediaPlayer::PlayingState           ? QStringLiteral("Playing")
                                                                                                                        : QStringLiteral("Paused"))
        : mSlideShow->isRunning()         ? QStringLiteral("Playing")
                                          : QStringLiteral("Stopped");

    const bool changed = (newStatus != mPlaybackStatus);
    if (changed) {
        mPlaybackStatus = newStatus;
    }

    return changed;
}

QString MprisMediaPlayer2Player::playbackStatus() const
{
    return mPlaybackStatus;
}

bool MprisMediaPlayer2Player::canGoNext() const
{
    return mWallActive ? mWallPlayer && mWallNext : mNextEnabled;
}

void MprisMediaPlayer2Player::Next()
{
    if (mWallActive) {
        if (canGoNext())
            Q_EMIT nextRequested();
    } else
        mNextAction->trigger();
}

bool MprisMediaPlayer2Player::canGoPrevious() const
{
    return mWallActive ? mWallPlayer && mWallPrevious : mPreviousEnabled;
}

void MprisMediaPlayer2Player::Previous()
{
    if (mWallActive) {
        if (canGoPrevious())
            Q_EMIT previousRequested();
    } else
        mPreviousAction->trigger();
}

bool MprisMediaPlayer2Player::canPause() const
{
    return mWallActive ? mWallPlayer && mWallPlayer->error() == QMediaPlayer::NoError && !mWallPlayer->source().isEmpty() : mSlideShowEnabled;
}

void MprisMediaPlayer2Player::Pause()
{
    if (mWallActive) {
        if (canPause())
            Q_EMIT pauseRequested();
        return;
    }
    mSlideShow->pause();
}

void MprisMediaPlayer2Player::PlayPause()
{
    if (mWallActive) {
        if (!canPlay())
            return;
        if (mWallPlayer->playbackState() == QMediaPlayer::PlayingState)
            Q_EMIT pauseRequested();
        else
            Q_EMIT playRequested();
        return;
    }
    mToggleSlideShowAction->trigger();
}

void MprisMediaPlayer2Player::Stop()
{
    if (mWallActive) {
        if (mWallPlayer) {
            Q_EMIT pauseRequested();
            if (mWallPlayer)
                mWallPlayer->stop();
        }
        return;
    }
    if (mFullScreenAction->isChecked()) {
        mFullScreenAction->trigger();
    }
}

bool MprisMediaPlayer2Player::canPlay() const
{
    return mWallActive ? mWallPlayer && mWallPlayer->error() == QMediaPlayer::NoError && !mWallPlayer->source().isEmpty() : mSlideShowEnabled;
}

void MprisMediaPlayer2Player::Play()
{
    if (mWallActive) {
        if (canPlay())
            Q_EMIT playRequested();
        return;
    }
    if (mSlideShow->isRunning()) {
        return;
    }
    mToggleSlideShowAction->trigger();
}

double MprisMediaPlayer2Player::volume() const
{
    return mWallActive && mWallAudio && !mWallAudio->isMuted() ? mWallAudio->volume() : 0;
}

void MprisMediaPlayer2Player::setVolume(double volume)
{
    if (mWallActive && mWallAudio && std::isfinite(volume))
        Q_EMIT volumeRequested(qBound(0.0, volume, 1.0));
}

void MprisMediaPlayer2Player::setShuffle(bool isShuffle)
{
    if (!mWallActive)
        mSlideShow->randomAction()->setChecked(isShuffle);
    else if (mWallPlayer)
        Q_EMIT shuffleRequested(isShuffle);
}

QVariantMap MprisMediaPlayer2Player::metadata() const
{
    if (mWallActive) {
        QVariantMap data;
        if (mWallPlayer) {
            const QUrl url = mWallPlayer->source();
            data.insert(QStringLiteral("mpris:trackid"), QVariant::fromValue(QDBusObjectPath(wallTrackPath())));
            data.insert(QStringLiteral("xesam:url"), url.toString());
            const QString title = mWallPlayer->metaData().stringValue(QMediaMetaData::Title);
            data.insert(QStringLiteral("xesam:title"), title.isEmpty() ? url.fileName() : title);
            if (mWallPlayer->duration() > 0)
                data.insert(QStringLiteral("mpris:length"), mWallPlayer->duration() * 1000);
        }
        return data;
    }
    return mMetaData;
}

qlonglong MprisMediaPlayer2Player::position() const
{
    // milliseconds -> microseconds
    return mWallActive ? (mWallPlayer ? mWallPlayer->position() * 1000 : 0) : mSlideShow->position() * 1000;
}

double MprisMediaPlayer2Player::rate() const
{
    return mWallActive && mWallPlayer ? mWallPlayer->playbackRate() : 1.0;
}

void MprisMediaPlayer2Player::setRate(double newRate)
{
    if (!mWallActive || !mWallPlayer || !std::isfinite(newRate))
        return;
    if (newRate == 0) {
        Pause();
        return;
    }
    if (newRate >= minimumRate() && newRate <= maximumRate())
        mWallPlayer->setPlaybackRate(newRate);
}

double MprisMediaPlayer2Player::minimumRate() const
{
    return mWallActive ? 0.5 : MIN_RATE;
}

double MprisMediaPlayer2Player::maximumRate() const
{
    return mWallActive ? 2.0 : MAX_RATE;
}

bool MprisMediaPlayer2Player::isShuffle() const
{
    return mWallActive ? mWallShuffle : mSlideShow->randomAction()->isChecked();
}

bool MprisMediaPlayer2Player::canSeek() const
{
    return mWallActive && mWallPlayer && mWallPlayer->error() == QMediaPlayer::NoError && mWallPlayer->isSeekable() && mWallPlayer->duration() > 0;
}

bool MprisMediaPlayer2Player::canControl() const
{
    return true;
}

void MprisMediaPlayer2Player::Seek(qlonglong offset)
{
    if (!canSeek())
        return;
    const qint64 delta = offset / 1000;
    const qint64 current = mWallPlayer->position();
    // MPRIS defines a relative seek past the end as Next.
    if (delta > mWallPlayer->duration() - current) {
        Next();
        return;
    }
    mExplicitSeek = true;
    mWallPlayer->setPosition(delta < -current ? 0 : current + delta);
    mExplicitSeek = false;
    Q_EMIT Seeked(position());
}

void MprisMediaPlayer2Player::SetPosition(const QDBusObjectPath &trackId, qlonglong pos)
{
    if (!canSeek() || trackId.path() != wallTrackPath() || pos < 0 || pos > mWallPlayer->duration() * 1000)
        return;
    mExplicitSeek = true;
    mWallPlayer->setPosition(pos / 1000);
    mExplicitSeek = false;
    Q_EMIT Seeked(position());
}

void MprisMediaPlayer2Player::OpenUri(const QString &uri)
{
    Q_UNUSED(uri);
}

void MprisMediaPlayer2Player::onSlideShowStateChanged()
{
    if (mWallActive)
        return;
    if (!updatePlaybackStatus()) {
        return;
    }

    signalPropertyChange(QStringLiteral("Position"), position());
    signalPropertyChange(QStringLiteral("PlaybackStatus"), mPlaybackStatus);
}

void MprisMediaPlayer2Player::onCurrentUrlChanged(const QUrl &url)
{
    if (mCurrentDocument)
        disconnect(mCurrentDocument.data(), nullptr, this, nullptr);
    if (mWallActive) {
        mCurrentDocument = Document::Ptr();
        return;
    }
    if (url.isEmpty()) {
        mCurrentDocument = Document::Ptr();
    } else {
        mCurrentDocument = DocumentFactory::instance()->load(url);
        connect(mCurrentDocument.data(), &Document::metaInfoUpdated, this, &MprisMediaPlayer2Player::onMetaInfoUpdated);
    }

    onMetaInfoUpdated();
    signalPropertyChange(QStringLiteral("Position"), position());
}

void MprisMediaPlayer2Player::onMetaInfoUpdated()
{
    if (mWallActive)
        return;
    QVariantMap updatedMetaData;

    if (mCurrentDocument) {
        const QUrl url = mCurrentDocument->url();
        ImageMetaInfoModel *metaInfoModel = mCurrentDocument->metaInfo();

        // We need some unique id mapping to urls. The index in the list is not reliable,
        // as images can be added/removed during a running slideshow
        // To allow some bidrectional mapping, convert the url to base64 to encode it for
        // matching the D-Bus object path spec
        const QString slideId = QString::fromLatin1(url.toString().toUtf8().toBase64(QByteArray::OmitTrailingEquals).replace('+', ""));
        const QDBusObjectPath trackId(QStringLiteral("/org/kde/gwenview/imagelist/") + slideId);
        updatedMetaData.insert(QStringLiteral("mpris:trackid"), QVariant::fromValue<QDBusObjectPath>(trackId));

        // TODO: for videos also get and report the length
        if (MimeTypeUtils::urlKind(url) != MimeTypeUtils::KIND_VIDEO) {
            // convert seconds in microseconds
            const auto duration = qlonglong(mSlideShow->interval() * 1000000);
            updatedMetaData.insert(QStringLiteral("mpris:length"), duration);
        }

        // TODO: update on metadata changes, given user can edit most of this data

        const QString name = metaInfoModel->getValueForKey(QStringLiteral("General.Name"));
        updatedMetaData.insert(QStringLiteral("xesam:title"), name);
        const QString comment = metaInfoModel->getValueForKey(QStringLiteral("General.Comment"));
        if (!comment.isEmpty()) {
            updatedMetaData.insert(QStringLiteral("xesam:comment"), comment);
        }
        updatedMetaData.insert(QStringLiteral("xesam:url"), url.toString());
        // slight bending of semantics :)
        const KFileItem folderItem(mContextManager->currentDirUrl());
        updatedMetaData.insert(QStringLiteral("xesam:album"), folderItem.text());
        // TODO: hook up with thumbnail cache and pass that as arturl
        // updatedMetaData.insert(QStringLiteral("mpris:artUrl"), url.toString());

#ifndef GWENVIEW_SEMANTICINFO_BACKEND_NONE
        const QModelIndex index = mContextManager->dirModel()->indexForUrl(url);
        if (index.isValid()) {
            const double rating = index.data(SemanticInfoDirModel::RatingRole).toInt() / 10.0;
            updatedMetaData.insert(QStringLiteral("xesam:userRating"), rating);
        }
#endif
        // consider export of other metadata where mapping works
    }

    if (updatedMetaData != mMetaData) {
        mMetaData = updatedMetaData;

        signalPropertyChange(QStringLiteral("Metadata"), mMetaData);
    }
}

void MprisMediaPlayer2Player::onRandomActionToggled(bool checked)
{
    if (!mWallActive)
        signalPropertyChange(QStringLiteral("Shuffle"), checked);
}

void MprisMediaPlayer2Player::onToggleSlideShowActionChanged()
{
    const bool isEnabled = mToggleSlideShowAction->isEnabled();
    if (mSlideShowEnabled == isEnabled) {
        return;
    }

    mSlideShowEnabled = isEnabled;

    if (mWallActive)
        return;
    const bool playbackStatusChanged = updatePlaybackStatus();

    signalPropertyChange(QStringLiteral("CanPlay"), mSlideShowEnabled);
    signalPropertyChange(QStringLiteral("CanPause"), mSlideShowEnabled);
    if (playbackStatusChanged) {
        signalPropertyChange(QStringLiteral("Position"), position());
        signalPropertyChange(QStringLiteral("PlaybackStatus"), mPlaybackStatus);
    }
}

void MprisMediaPlayer2Player::onNextActionChanged()
{
    const bool isEnabled = mNextAction->isEnabled();
    if (mNextEnabled == isEnabled) {
        return;
    }

    mNextEnabled = isEnabled;

    if (!mWallActive)
        signalPropertyChange(QStringLiteral("CanGoNext"), mNextEnabled);
}

void MprisMediaPlayer2Player::onPreviousActionChanged()
{
    const bool isEnabled = mPreviousAction->isEnabled();
    if (mPreviousEnabled == isEnabled) {
        return;
    }

    mPreviousEnabled = isEnabled;

    if (!mWallActive)
        signalPropertyChange(QStringLiteral("CanGoPrevious"), mPreviousEnabled);
}

}

#include "moc_mprismediaplayer2player.cpp"
