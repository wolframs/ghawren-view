/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <app/mainwindow.h>
#include <app/videopane.h>
#include <app/videowallpage.h>
#include <lib/contextmanager.h>
#include <lib/mpris2/mpris2service.h>

#include <QAction>
#include <QAudioOutput>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QMediaPlayer>
#include <QPointer>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <KAboutData>
#include <KActionCollection>
#include <KConfig>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>

using namespace Gwenview;
namespace
{
const QString Service = QStringLiteral("org.mpris.MediaPlayer2.GhawrenView");
const QString Path = QStringLiteral("/org/mpris/MediaPlayer2");
const QString PlayerInterface = QStringLiteral("org.mpris.MediaPlayer2.Player");
const QString PropertiesInterface = QStringLiteral("org.freedesktop.DBus.Properties");

QDBusMessage remoteCall(const QString &interface, const QString &method, const QVariantList &arguments = {})
{
    auto message = QDBusMessage::createMethodCall(Service, Path, interface, method);
    message.setArguments(arguments);
    QDBusPendingCallWatcher watcher(QDBusConnection::sessionBus().asyncCall(message));
    // A synchronous call to our own GUI thread would prevent it handling the
    // request. The pending-call watcher lets playback and D-Bus keep processing.
    QSignalSpy finished(&watcher, &QDBusPendingCallWatcher::finished);
    if (!watcher.isFinished() && !finished.wait(5000)) {
        return QDBusMessage::createError(QStringLiteral("test.Timeout"), method);
    }
    return watcher.reply();
}
QVariant remoteProperty(const QString &name)
{
    const auto reply = remoteCall(PropertiesInterface, QStringLiteral("Get"), {PlayerInterface, name});
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        qWarning() << "MPRIS Get failed:" << name << reply.errorMessage();
        return {};
    }
    return reply.arguments().first().value<QDBusVariant>().variant();
}
QVariantMap remoteMetadata()
{
    return qdbus_cast<QVariantMap>(remoteProperty(QStringLiteral("Metadata")));
}
bool registered()
{
    const auto reply = QDBusConnection::sessionBus().interface()->isServiceRegistered(Service);
    return reply.isValid() && reply.value();
}
}

class WallMprisTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();
    void registersOutsideFullscreenAndControlsChosenPane();
    void sourceSwitchAndRemovalRouteSafely();
    void browseAndEmptyWallUnregister();
    void remoteVolumeUsesWallSettingsAndRespectsMute();
    void lockScreenUnregistersAndUnlockRestores();
    void playlistTransportLoopAndTrackIdentity();

private:
    QTemporaryDir mFixtures;
    QList<QUrl> mUrls;
    MainWindow *mWindow = nullptr;
    VideoWallPage *mWall = nullptr;
};

void WallMprisTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    // Qt test mode otherwise shares ~/.qttest/config across simultaneous runs.
    QVERIFY(mFixtures.isValid());
    KConfig::setMainConfigName(mFixtures.filePath(QStringLiteral("test-settingsrc")));
    KAboutData::setApplicationData(KAboutData(QStringLiteral("ghawren-view-mpris-tests"), QStringLiteral("Ghawren View MPRIS tests"), QStringLiteral("0.1")));
    KLocalizedString::setApplicationDomain("gwenview");
    QVERIFY2(QDBusConnection::sessionBus().isConnected(), "Run this target inside dbus-run-session");
    QVERIFY2(!registered(), "The MPRIS integration tests need their own isolated session bus");
    QVERIFY(mFixtures.isValid());
    const auto ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    QVERIFY2(!ffmpeg.isEmpty(), "ffmpeg is required to generate real media fixtures");
    for (int i = 0; i < 2; ++i) {
        const QString filename = mFixtures.path() + QStringLiteral("/source-%1.mp4").arg(i + 1);
        QProcess encoder;
        encoder.start(ffmpeg,
                      {QStringLiteral("-hide_banner"),
                       QStringLiteral("-loglevel"),
                       QStringLiteral("error"),
                       QStringLiteral("-f"),
                       QStringLiteral("lavfi"),
                       QStringLiteral("-i"),
                       QStringLiteral("testsrc2=size=160x90:rate=15"),
                       QStringLiteral("-f"),
                       QStringLiteral("lavfi"),
                       QStringLiteral("-i"),
                       QStringLiteral("sine=frequency=440:sample_rate=48000"),
                       QStringLiteral("-t"),
                       QStringLiteral("16"),
                       QStringLiteral("-c:v"),
                       QStringLiteral("mpeg4"),
                       QStringLiteral("-q:v"),
                       QStringLiteral("6"),
                       QStringLiteral("-pix_fmt"),
                       QStringLiteral("yuv420p"),
                       QStringLiteral("-c:a"),
                       QStringLiteral("aac"),
                       QStringLiteral("-y"),
                       filename});
        QVERIFY(encoder.waitForFinished(15000));
        QCOMPARE(encoder.exitStatus(), QProcess::NormalExit);
        QVERIFY2(encoder.exitCode() == 0, encoder.readAllStandardError().constData());
        mUrls.append(QUrl::fromLocalFile(filename));
    }
}
void WallMprisTest::init()
{
    auto config = KSharedConfig::openConfig();
    KConfigGroup wall(config, QStringLiteral("VideoWall"));
    wall.deleteGroup();
    wall.writeEntry("Volume", 0);
    // Most cases start from the plain play-once state.
    wall.writeEntry("LoopNewVideos", false);
    config->sync();
    mWindow = new MainWindow;
    mWindow->resize(1100, 750);
    mWindow->setInitialUrl(QUrl::fromLocalFile(mFixtures.path()));
    mWall = mWindow->findChild<VideoWallPage *>();
    QVERIFY(mWall);
    mWindow->showVideoWall(mUrls);
    mWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(mWindow));
    QCOMPARE(mWall->panes().size(), 2);
    for (auto pane : mWall->panes()) {
        QTRY_VERIFY_WITH_TIMEOUT(pane->player()->position() > 150, 10000);
        QVERIFY(pane->player()->isSeekable());
    }
    QTRY_VERIFY_WITH_TIMEOUT(registered(), 5000);
    QVERIFY(!mWindow->isFullScreen());
}
void WallMprisTest::cleanup()
{
    delete mWindow;
    mWindow = nullptr;
    mWall = nullptr;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QTRY_VERIFY(!registered());
}
void WallMprisTest::registersOutsideFullscreenAndControlsChosenPane()
{
    const auto panes = mWall->panes();
    QCOMPARE(mWall->audioPane(), panes[0]);
    QCOMPARE(remoteProperty(QStringLiteral("PlaybackStatus")).toString(), QStringLiteral("Playing"));
    QVERIFY(remoteProperty(QStringLiteral("CanPlay")).toBool());
    QVERIFY(remoteProperty(QStringLiteral("CanPause")).toBool());
    QVERIFY(remoteProperty(QStringLiteral("CanSeek")).toBool());
    QVERIFY(!remoteProperty(QStringLiteral("CanGoNext")).toBool());
    QVERIFY(!remoteProperty(QStringLiteral("CanGoPrevious")).toBool());
    const auto metadata = remoteMetadata();
    QCOMPARE(metadata.value(QStringLiteral("xesam:url")).toString(), mUrls[0].toString());
    QCOMPARE(metadata.value(QStringLiteral("xesam:title")).toString(), mUrls[0].fileName());
    QVERIFY(metadata.value(QStringLiteral("mpris:length")).toLongLong() > 15000000);
    const auto track = metadata.value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>();
    QVERIFY(track.path().startsWith(QStringLiteral("/org/ghawren_view/wall/track")));

    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Pause")).type(), QDBusMessage::ReplyMessage);
    QTRY_COMPARE(panes[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!panes[0]->playbackIntent());
    QCOMPARE(remoteProperty(QStringLiteral("PlaybackStatus")).toString(), QStringLiteral("Paused"));
    const auto neighborPosition = panes[1]->player()->position();
    QTRY_VERIFY(panes[1]->player()->position() > neighborPosition + 150);

    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("SetPosition"), {QVariant::fromValue(track), qlonglong(8000000)}).type(), QDBusMessage::ReplyMessage);
    QTRY_VERIFY(qAbs(panes[0]->player()->position() - 8000) < 400);
    QVERIFY(qAbs(remoteProperty(QStringLiteral("Position")).toLongLong() - 8000000) < 400000);
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Seek"), {qlonglong(-2000000)}).type(), QDBusMessage::ReplyMessage);
    QTRY_VERIFY(qAbs(panes[0]->player()->position() - 6000) < 400);
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("SetPosition"), {QVariant::fromValue(track), qlonglong(99000000)}).type(), QDBusMessage::ReplyMessage);
    QVERIFY(qAbs(panes[0]->player()->position() - 6000) < 400);

    const auto rateReply =
        remoteCall(PropertiesInterface, QStringLiteral("Set"), {PlayerInterface, QStringLiteral("Rate"), QVariant::fromValue(QDBusVariant(1.5))});
    QCOMPARE(rateReply.type(), QDBusMessage::ReplyMessage);
    QTRY_VERIFY(qFuzzyCompare(panes[0]->player()->playbackRate(), qreal(1.5)));
    QCOMPARE(remoteProperty(QStringLiteral("Rate")).toDouble(), 1.5);
    QCOMPARE(panes[1]->player()->playbackRate(), qreal(1));

    auto context = mWindow->findChild<ContextManager *>();
    QVERIFY(context);
    const auto browserSelection = context->currentUrl();
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Next")).type(), QDBusMessage::ReplyMessage);
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Previous")).type(), QDBusMessage::ReplyMessage);
    QCOMPARE(context->currentUrl(), browserSelection);
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Play")).type(), QDBusMessage::ReplyMessage);
    QTRY_COMPARE(panes[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    QVERIFY(panes[0]->playbackIntent());
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Stop")).type(), QDBusMessage::ReplyMessage);
    QTRY_COMPARE(panes[0]->player()->playbackState(), QMediaPlayer::StoppedState);
    QVERIFY(!panes[0]->playbackIntent());
    QVERIFY(!mWindow->isFullScreen());
    QCOMPARE(mWall->paneCount(), 2);
    mWall->pauseAll();
    QTRY_COMPARE(panes[1]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Play")).type(), QDBusMessage::ReplyMessage);
    QTRY_COMPARE(panes[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    QCOMPARE(panes[1]->player()->playbackState(), QMediaPlayer::PausedState);
    // An explicit media-key Play lifts only the chosen pane's bulk pause.
    QVERIFY(panes[1]->playbackIntent());
}
void WallMprisTest::sourceSwitchAndRemovalRouteSafely()
{
    const auto panes = mWall->panes();
    for (auto pane : panes)
        pane->pause();
    QTRY_COMPARE(panes[1]->player()->playbackState(), QMediaPlayer::PausedState);
    const auto oldTrack = remoteMetadata().value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>();
    mWall->selectAudioNumber(2);
    QCOMPARE(remoteMetadata().value(QStringLiteral("xesam:url")).toString(), mUrls[1].toString());
    const auto newTrack = remoteMetadata().value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>();
    QVERIFY(newTrack.path() != oldTrack.path());
    const auto before = panes[1]->player()->position();
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("SetPosition"), {QVariant::fromValue(oldTrack), qlonglong(7000000)}).type(),
             QDBusMessage::ReplyMessage);
    QVERIFY(qAbs(panes[1]->player()->position() - before) < 200);
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Play")).type(), QDBusMessage::ReplyMessage);
    QTRY_COMPARE(panes[1]->player()->playbackState(), QMediaPlayer::PlayingState);
    QCOMPARE(panes[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!panes[0]->playbackIntent());
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Pause")).type(), QDBusMessage::ReplyMessage);
    QTRY_COMPARE(panes[1]->player()->playbackState(), QMediaPlayer::PausedState);

    QPointer<QMediaPlayer> removedPlayer = panes[1]->player();
    QVERIFY(QMetaObject::invokeMethod(panes[1], "closeRequested", Qt::DirectConnection));
    QVERIFY(removedPlayer.isNull());
    QCOMPARE(mWall->paneCount(), 1);
    QTRY_VERIFY(registered());
    QCOMPARE(remoteMetadata().value(QStringLiteral("xesam:url")).toString(), mUrls[0].toString());
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Play")).type(), QDBusMessage::ReplyMessage);
    QTRY_COMPARE(panes[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    mWall->addUrls({mUrls[1]});
    mWall->selectAudioNumber(2);
    QTRY_VERIFY_WITH_TIMEOUT(mWall->audioPane()->player()->isSeekable(), 10000);
    QCOMPARE(remoteMetadata().value(QStringLiteral("xesam:url")).toString(), mUrls[1].toString());
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Pause")).type(), QDBusMessage::ReplyMessage);
    QTRY_COMPARE(mWall->audioPane()->player()->playbackState(), QMediaPlayer::PausedState);
}
void WallMprisTest::browseAndEmptyWallUnregister()
{
    auto browse = mWindow->actionCollection()->action(QStringLiteral("browse"));
    QVERIFY(browse);
    browse->trigger();
    QTRY_VERIFY(!registered());
    for (auto pane : mWall->panes())
        QTRY_VERIFY(pane->player()->playbackState() != QMediaPlayer::PlayingState);
    mWindow->showVideoWall({});
    QTRY_VERIFY(registered());
    QCOMPARE(remoteProperty(QStringLiteral("PlaybackStatus")).toString(), QStringLiteral("Paused"));
    mWall->clear();
    QTRY_VERIFY(!registered());
    mWall->addUrls({mUrls[0]});
    QTRY_VERIFY(registered());
    QCOMPARE(remoteMetadata().value(QStringLiteral("xesam:url")).toString(), mUrls[0].toString());
}
void WallMprisTest::remoteVolumeUsesWallSettingsAndRespectsMute()
{
    mWall->setMuted(true);
    QCOMPARE(remoteProperty(QStringLiteral("Volume")).toDouble(), 0.0);
    const auto reply =
        remoteCall(PropertiesInterface, QStringLiteral("Set"), {PlayerInterface, QStringLiteral("Volume"), QVariant::fromValue(QDBusVariant(0.25))});
    QCOMPARE(reply.type(), QDBusMessage::ReplyMessage);
    QTRY_VERIFY(qAbs(mWall->audioPane()->audioOutput()->volume() - 0.25) < 0.025);
    QVERIFY(KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("VideoWall")).readEntry("Volume", 0) > 0);
    QCOMPARE(remoteProperty(QStringLiteral("Volume")).toDouble(), 0.0);
    for (auto pane : mWall->panes())
        QVERIFY(pane->audioOutput()->isMuted());
    mWall->selectAudioNumber(2);
    QVERIFY(qAbs(mWall->audioPane()->audioOutput()->volume() - 0.25) < 0.025);
    QVERIFY(mWall->audioPane()->audioOutput()->isMuted());
}
void WallMprisTest::lockScreenUnregistersAndUnlockRestores()
{
    auto service = mWindow->findChild<Mpris2Service *>();
    QVERIFY(service);
    QObject *watcher = nullptr;
    for (auto child : service->children()) {
        if (child->metaObject()->indexOfSignal("isLockedChanged(bool)") >= 0)
            watcher = child;
    }
    QVERIFY(watcher);
    QVERIFY(QMetaObject::invokeMethod(watcher, "isLockedChanged", Qt::DirectConnection, Q_ARG(bool, true)));
    QTRY_VERIFY(!registered());
    mWall->selectAudioNumber(2);
    QVERIFY(!registered());
    QVERIFY(QMetaObject::invokeMethod(watcher, "isLockedChanged", Qt::DirectConnection, Q_ARG(bool, false)));
    QTRY_VERIFY(registered());
    QCOMPARE(remoteMetadata().value(QStringLiteral("xesam:url")).toString(), mUrls[1].toString());
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(!registered());
    QVERIFY(QMetaObject::invokeMethod(watcher, "isLockedChanged", Qt::DirectConnection, Q_ARG(bool, true)));
    QVERIFY(QMetaObject::invokeMethod(watcher, "isLockedChanged", Qt::DirectConnection, Q_ARG(bool, false)));
    QVERIFY(!registered());
}
void WallMprisTest::playlistTransportLoopAndTrackIdentity()
{
    auto pane = mWall->audioPane();
    pane->pause();
    pane->setPlaylist({mUrls[0], mUrls[1], mUrls[1]});
    QTRY_VERIFY(pane->player()->isSeekable());
    const auto oldTrack = remoteMetadata().value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>();
    QVERIFY(remoteProperty(QStringLiteral("CanGoNext")).toBool());
    QVERIFY(!remoteProperty(QStringLiteral("CanGoPrevious")).toBool());
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Next")).type(), QDBusMessage::ReplyMessage);
    QCOMPARE(pane->currentIndex(), 1);
    QTRY_VERIFY(pane->player()->isSeekable());
    QVERIFY(!pane->playbackIntent());
    QCOMPARE(remoteMetadata().value(QStringLiteral("xesam:url")).toString(), mUrls[1].toString());
    const auto secondTrack = remoteMetadata().value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>();
    QVERIFY(secondTrack.path() != oldTrack.path());
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Next")).type(), QDBusMessage::ReplyMessage);
    QCOMPARE(pane->currentIndex(), 2);
    QTRY_VERIFY(pane->player()->isSeekable());
    const auto duplicateTrack = remoteMetadata().value(QStringLiteral("mpris:trackid")).value<QDBusObjectPath>();
    QVERIFY(duplicateTrack.path() != secondTrack.path());
    QVERIFY(!remoteProperty(QStringLiteral("CanGoNext")).toBool());
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("SetPosition"), {QVariant::fromValue(secondTrack), qlonglong(7000000)}).type(),
             QDBusMessage::ReplyMessage);
    QVERIFY(pane->player()->position() < 500);
    for (const auto &mode : {QStringLiteral("Track"), QStringLiteral("Playlist"), QStringLiteral("None")}) {
        QCOMPARE(
            remoteCall(PropertiesInterface, QStringLiteral("Set"), {PlayerInterface, QStringLiteral("LoopStatus"), QVariant::fromValue(QDBusVariant(mode))})
                .type(),
            QDBusMessage::ReplyMessage);
        QCOMPARE(remoteProperty(QStringLiteral("LoopStatus")).toString(), mode);
        QCOMPARE(pane->repeatMode(),
                 mode == QStringLiteral("Track")          ? VideoPane::RepeatOne
                     : mode == QStringLiteral("Playlist") ? VideoPane::RepeatPlaylist
                                                          : VideoPane::NoRepeat);
        QCOMPARE(remoteProperty(QStringLiteral("CanGoNext")).toBool(), mode == QStringLiteral("Playlist"));
    }
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Previous")).type(), QDBusMessage::ReplyMessage);
    QCOMPARE(pane->currentIndex(), 1);
    QTRY_VERIFY(pane->player()->isSeekable());
    QCOMPARE(remoteCall(PlayerInterface, QStringLiteral("Seek"), {qlonglong(99000000)}).type(), QDBusMessage::ReplyMessage);
    QCOMPARE(pane->currentIndex(), 2);
    QCOMPARE(mWall->panes()[1]->currentIndex(), 0);
    QVERIFY(mWall->panes()[1]->playbackIntent());
}
QTEST_MAIN(WallMprisTest)
#include "wallmpristest.moc"
