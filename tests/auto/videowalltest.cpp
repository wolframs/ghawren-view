/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include <app/browsemainpage.h>
#include <app/mainwindow.h>
#include <app/videopane.h>
#include <app/videowallpage.h>
#include <lib/contextmanager.h>
#include <lib/thumbnailview/thumbnailview.h>

#include <QAudioOutput>
#include <QDir>
#include <QImage>
#include <QMediaPlayer>
#include <QProcess>
#include <QScreen>
#include <QSignalSpy>
#include <QSlider>
#include <QStandardPaths>
#include <QStyle>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVideoWidget>

#include <KAboutData>
#include <KActionCollection>
#include <KLocalizedString>
#include <KUrlNavigator>

using namespace Gwenview;

class VideoWallTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();
    void independentPlaybackAndAudio();
    void opaqueWallPaintingDuringPlayback();
    void browserNavigationKeepsPanes();
    void browserSelectionAddsAnIndependentPane();
    void closingAudiblePaneTransfersAudio();
    void seekingOnlyChangesOnePane();
    void paneLimitAndClear();
    void leavingWallPausesPlayersAndPreservesPanes();

private:
    QTemporaryDir mFixtures;
    QList<QUrl> mUrls;
    MainWindow *mWindow = nullptr;
    VideoWallPage *mWall = nullptr;
    QList<VideoPane *> panes() const;
    int audibleCount() const;
};

void VideoWallTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    KAboutData::setApplicationData(KAboutData(QStringLiteral("ghawren-view-tests"), QStringLiteral("Ghawren View tests"), QStringLiteral("0.1")));
    KLocalizedString::setApplicationDomain("gwenview");
    QVERIFY(mFixtures.isValid());
    QVERIFY(QDir().mkpath(mFixtures.path() + QStringLiteral("/another-folder")));
    const QString ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    QVERIFY2(!ffmpeg.isEmpty(), "ffmpeg is required to generate the real playback fixtures");
    for (int i = 0; i < 2; ++i) {
        const QString path = mFixtures.path() + QStringLiteral("/feed-%1.mp4").arg(i + 1);
        QProcess encoder;
        encoder.start(ffmpeg, {QStringLiteral("-hide_banner"), QStringLiteral("-loglevel"), QStringLiteral("error"),
                              QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                              i == 0 ? QStringLiteral("testsrc2=size=320x180:rate=15") : QStringLiteral("testsrc=size=320x180:rate=15"),
                              QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                              QStringLiteral("sine=frequency=%1:sample_rate=48000").arg(i == 0 ? 440 : 880),
                              QStringLiteral("-t"), QStringLiteral("12"), QStringLiteral("-c:v"), QStringLiteral("mpeg4"),
                              QStringLiteral("-q:v"), QStringLiteral("6"), QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                              QStringLiteral("-c:a"), QStringLiteral("aac"), QStringLiteral("-y"), path});
        QVERIFY(encoder.waitForFinished(15000));
        QVERIFY2(encoder.exitCode() == 0, encoder.readAllStandardError().constData());
        mUrls.append(QUrl::fromLocalFile(path));
    }
}

void VideoWallTest::init()
{
    mWindow = new MainWindow;
    mWindow->resize(1500, 900);
    mWindow->setInitialUrl(QUrl::fromLocalFile(mFixtures.path()));
    mWindow->showVideoWall(mUrls);
    mWall = mWindow->findChild<VideoWallPage *>();
    QVERIFY(mWall);
    for (VideoPane *pane : panes()) {
        // Exercise mute routing without playing test tones on the user's speakers.
        pane->audioOutput()->setVolume(0);
    }
    mWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(mWindow));
    QTRY_VERIFY_WITH_TIMEOUT(panes()[0]->player()->position() > 150, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(panes()[1]->player()->position() > 150, 10000);
}

void VideoWallTest::cleanup()
{
    delete mWindow;
    mWindow = nullptr;
    mWall = nullptr;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

QList<VideoPane *> VideoWallTest::panes() const
{
    return mWall->findChildren<VideoPane *>();
}

int VideoWallTest::audibleCount() const
{
    int count = 0;
    for (VideoPane *pane : panes()) {
        count += !pane->audioOutput()->isMuted();
    }
    return count;
}

void VideoWallTest::independentPlaybackAndAudio()
{
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(audibleCount(), 1);
    const auto players = panes();
    for (VideoPane *pane : players) {
        auto video = pane->findChild<QVideoWidget *>();
        QVERIFY(video);
        QTRY_VERIFY_WITH_TIMEOUT(video->videoSink()->videoFrame().isValid(), 10000);
    }

    bool everMixedAudio = false;
    for (VideoPane *pane : players) {
        connect(pane->audioOutput(), &QAudioOutput::mutedChanged, this, [this, &everMixedAudio]() {
            everMixedAudio |= audibleCount() > 1;
        });
    }
    QTest::mouseClick(players[1]->findChild<QToolButton *>(QStringLiteral("listenButton")), Qt::LeftButton);
    QCOMPARE(audibleCount(), 1);
    QVERIFY(players[0]->audioOutput()->isMuted());
    QVERIFY(!players[1]->audioOutput()->isMuted());
    QVERIFY(!everMixedAudio);
    // Disconnect lambdas before their stack variables leave scope.
    for (VideoPane *pane : players) {
        disconnect(pane->audioOutput(), nullptr, this, nullptr);
    }

    QTest::mouseClick(players[0]->findChild<QToolButton *>(QStringLiteral("playPauseButton")), Qt::LeftButton);
    QTRY_COMPARE(players[0]->player()->playbackState(), QMediaPlayer::PausedState);
    const qint64 before = players[1]->player()->position();
    QTRY_VERIFY(players[1]->player()->position() > before + 250);
    QCOMPARE(players[0]->player()->playbackState(), QMediaPlayer::PausedState);
}

void VideoWallTest::opaqueWallPaintingDuringPlayback()
{
    auto background = mWall->findChild<QWidget *>(QStringLiteral("videoWallBackground"));
    QVERIFY(background);
    qInfo() << "Wall rendering:" << QGuiApplication::platformName() << QApplication::style()->objectName()
            << "DPR" << mWindow->devicePixelRatioF() << "translucent window" << mWindow->testAttribute(Qt::WA_TranslucentBackground);
    // A translucent theme must not let missing/stale parent pixels show through
    // the gaps or borders while native video surfaces keep presenting frames.
    QPalette translucent = background->palette();
    translucent.setColor(QPalette::Window, QColor(29, 37, 53, 70));
    translucent.setColor(QPalette::Mid, QColor(69, 79, 99, 90));
    translucent.setColor(QPalette::Highlight, QColor(109, 127, 199, 110));
    background->setPalette(translucent);

    const auto paintedBackground = [](QWidget *widget) {
        QImage frame(widget->size(), QImage::Format_ARGB32_Premultiplied);
        frame.fill(Qt::transparent);
        // Native video pixels have their own surface; inspect the surrounding
        // widget's output without compositing its children over it.
        widget->render(&frame, QPoint(), QRegion(), QWidget::DrawWindowBackground);
        return frame;
    };
    const auto players = panes();
    const qint64 before = players[1]->player()->position();
    for (int audible = 0; audible < 2; ++audible) {
        auto listen = players[audible]->findChild<QToolButton *>(QStringLiteral("listenButton"));
        QTest::mouseClick(listen, Qt::LeftButton);
        QTest::mouseMove(listen, listen->rect().center());
        QTest::qWait(100);

        const QImage wallPaint = paintedBackground(background);
        QCOMPARE(wallPaint.pixelColor(4, background->height() / 2), QColor(29, 37, 53));
        for (int i = 0; i < players.count(); ++i) {
            const QImage panePaint = paintedBackground(players[i]);
            QCOMPARE(panePaint.pixelColor(players[i]->rect().center()), QColor(29, 37, 53));
            QCOMPARE(panePaint.pixelColor(0, 0).alpha(), 255);
            QCOMPARE(panePaint.pixelColor(1, players[i]->height() / 2),
                     i == audible ? QColor(109, 127, 199) : QColor(69, 79, 99));
        }
    }
    QTRY_VERIFY(players[1]->player()->position() > before + 250);
}

void VideoWallTest::browserNavigationKeepsPanes()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QVERIFY(browser && browser->isVisible());
    QVERIFY(mWall->isVisible());
    const auto before = panes();
    const qint64 position = before[0]->player()->position();
    const QUrl nextFolder = QUrl::fromLocalFile(mFixtures.path() + QStringLiteral("/another-folder"));
    browser->urlNavigator()->setLocationUrl(nextFolder);
    QTRY_COMPARE(mWindow->contextManager()->currentDirUrl(), nextFolder);
    QCOMPARE(panes(), before);
    QCOMPARE(mWall->urls(), mUrls);
    QTRY_VERIFY(before[0]->player()->position() > position + 250);
    QVERIFY(browser->isVisible());
    QVERIFY(mWall->isVisible());

    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshotDir.isEmpty()) {
        QVERIFY(QDir().mkpath(screenshotDir));
        browser->urlNavigator()->setLocationUrl(QUrl::fromLocalFile(mFixtures.path()));
        QTRY_COMPARE(mWindow->contextManager()->currentDirUrl(), QUrl::fromLocalFile(mFixtures.path()));
        QTRY_VERIFY(browser->thumbnailView()->model()->rowCount() >= 2);
        QTest::qWait(500);
        const QPixmap screenshot = mWindow->screen()->grabWindow(mWindow->winId());
        QVERIFY(!screenshot.isNull());
        QVERIFY(screenshot.save(screenshotDir + QStringLiteral("/video-wall.png")));
    }
}

void VideoWallTest::closingAudiblePaneTransfersAudio()
{
    VideoPane *audible = panes().first();
    QVERIFY(!audible->audioOutput()->isMuted());
    QTest::mouseClick(audible->findChild<QToolButton *>(QStringLiteral("closePaneButton")), Qt::LeftButton);
    QCOMPARE(mWall->paneCount(), 1);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCOMPARE(panes().count(), 1);
    QCOMPARE(audibleCount(), 1);
    QCOMPARE(panes().first()->url(), mUrls[1]);
    QCOMPARE(panes().first()->player()->playbackState(), QMediaPlayer::PlayingState);
}

void VideoWallTest::browserSelectionAddsAnIndependentPane()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QTRY_VERIFY(browser->thumbnailView()->model()->rowCount() >= 3);
    mWindow->contextManager()->setUrlToSelect(mUrls[0]);
    QTRY_COMPARE(mWindow->contextManager()->currentUrl(), mUrls[0]);
    QAction *addAction = mWindow->actionCollection()->action(QStringLiteral("wall_add_selected"));
    QVERIFY(addAction && addAction->isEnabled());
    addAction->trigger();
    QCOMPARE(mWall->paneCount(), 3);
    panes().last()->audioOutput()->setVolume(0);
    QTRY_VERIFY_WITH_TIMEOUT(panes().last()->player()->position() > 150, 10000);
    QCOMPARE(mWall->urls().last(), mUrls[0]);
    QCOMPARE(audibleCount(), 1);
}

void VideoWallTest::seekingOnlyChangesOnePane()
{
    const auto players = panes();
    mWall->pauseAll();
    QTRY_COMPARE(players[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    const qint64 otherPosition = players[1]->player()->position();
    auto slider = players[0]->findChild<QSlider *>(QStringLiteral("seekSlider"));
    QVERIFY(slider && slider->isEnabled());
    slider->setValue(5000);
    QTRY_VERIFY(qAbs(players[0]->player()->position() - 6000) < 300);
    QVERIFY(qAbs(players[1]->player()->position() - otherPosition) < 100);
}

void VideoWallTest::paneLimitAndClear()
{
    mWall->addUrls({mUrls[0], mUrls[1], mUrls[0], mUrls[1], mUrls[0]});
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    for (VideoPane *pane : panes()) {
        pane->audioOutput()->setVolume(0);
    }
    for (VideoPane *pane : panes()) {
        QTRY_VERIFY_WITH_TIMEOUT(pane->player()->position() > 150, 10000);
        QCOMPARE(pane->player()->playbackState(), QMediaPlayer::PlayingState);
        QTRY_VERIFY_WITH_TIMEOUT(pane->findChild<QVideoWidget *>()->videoSink()->videoFrame().isValid(), 10000);
    }
    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshotDir.isEmpty()) {
        QTest::qWait(250);
        QVERIFY(mWindow->screen()->grabWindow(mWindow->winId()).save(screenshotDir + QStringLiteral("/video-wall-six-panes.png")));
    }
    QCOMPARE(audibleCount(), 1);
    mWall->addUrls({QUrl::fromLocalFile(mFixtures.path() + QStringLiteral("/image.png"))});
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    QTest::mouseClick(mWall->findChild<QToolButton *>(QStringLiteral("clearWallButton")), Qt::LeftButton);
    QCOMPARE(mWall->paneCount(), 0);
    QCOMPARE(panes().count(), 0);
    QCOMPARE(audibleCount(), 0);
    // Closing the entire wall must leave it ready to play a new pane.
    mWall->addUrls({mUrls[1]});
    panes().first()->audioOutput()->setVolume(0);
    QCOMPARE(mWall->paneCount(), 1);
    QCOMPARE(audibleCount(), 1);
}

void VideoWallTest::leavingWallPausesPlayersAndPreservesPanes()
{
    const auto before = panes();
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QVERIFY(!mWall->isVisible());
    QVERIFY(mWindow->findChild<BrowseMainPage *>()->isVisible());
    for (VideoPane *pane : before) {
        QCOMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    }
    mWindow->actionCollection()->action(QStringLiteral("video_wall"))->trigger();
    QVERIFY(mWall->isVisible());
    QVERIFY(mWindow->findChild<BrowseMainPage *>()->isVisible());
    QCOMPARE(panes(), before);
    QCOMPARE(audibleCount(), 1);
}

QTEST_MAIN(VideoWallTest)
#include "videowalltest.moc"
