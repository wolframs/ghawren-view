/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include <app/mainwindow.h>
#include <app/videopane.h>
#include <app/videowallpage.h>
#include <lib/contextmanager.h>

#include <QAction>
#include <QApplication>
#include <QAudioOutput>
#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QMenu>
#include <QPixmap>
#include <QScreen>
#include <QTest>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVideoWidget>

#include <KAboutData>
#include <KActionCollection>
#include <KConfigGroup>
#include <KIconTheme>
#include <KLocalizedString>
#include <KSharedConfig>

#include <utility>

#if __has_include(<KStyleManager>)
#include <KStyleManager>
#define HAVE_KSTYLEMANAGER 1
#else
#define HAVE_KSTYLEMANAGER 0
#endif

using namespace Gwenview;

class VideoWallCapture : public QObject
{
    Q_OBJECT
public:
    VideoWallCapture(QString fixtureDirectory, QString outputDirectory)
        : mFixtures(std::move(fixtureDirectory))
        , mOutput(std::move(outputDirectory))
    {
    }

private Q_SLOTS:
    void captureLayouts();

private:
    QUrl fixtureUrl(const QString &name) const;
    void capture(MainWindow &window, VideoWallPage *wall, const QString &name, const QUrl &invalidUrl = {});

    QString mFixtures;
    QString mOutput;
};

QUrl VideoWallCapture::fixtureUrl(const QString &name) const
{
    return QUrl::fromLocalFile(mFixtures + QLatin1Char('/') + name);
}

void VideoWallCapture::capture(MainWindow &window, VideoWallPage *wall, const QString &name, const QUrl &invalidUrl)
{
    for (VideoPane *pane : wall->panes()) {
        pane->audioOutput()->setVolume(0);
        auto video = pane->findChild<QVideoWidget *>();
        QVERIFY2(video, qPrintable(QStringLiteral("Missing video widget for %1").arg(pane->url().toString())));
        const bool expectedInvalid = pane->url() == invalidUrl;
        if (expectedInvalid) {
            QTRY_VERIFY_WITH_TIMEOUT(pane->player()->error() != QMediaPlayer::NoError, 15000);
            QVERIFY(!video->videoSink()->videoFrame().isValid());
            qInfo().noquote() << name << pane->url().fileName() << "expected invalid source; error" << pane->player()->error();
            continue;
        }

        // Wait for real decoded output and for at least 1.2 s of playback before
        // capturing. Paused panes retain their last decoded frame by design.
        QTRY_VERIFY_WITH_TIMEOUT(video->videoSink()->videoFrame().isValid(), 15000);
        if (pane->playbackIntent())
            QTRY_VERIFY_WITH_TIMEOUT(pane->player()->position() > 1200, 15000);
        qInfo().noquote() << name << pane->url().fileName() << "decoded frame" << video->videoSink()->videoFrame().isValid() << "position"
                          << pane->player()->position() << "state" << pane->stateDescription();
    }

    QTest::qWait(250);
    const QPixmap screenshot = window.screen()->grabWindow(window.winId());
    QVERIFY2(!screenshot.isNull(), qPrintable(QStringLiteral("Screenshot capture failed for %1").arg(name)));
    const QString path = mOutput + QLatin1Char('/') + name;
    QVERIFY2(screenshot.save(path), qPrintable(QStringLiteral("Could not save %1").arg(path)));
    qInfo().noquote() << "Saved" << path;
}

void VideoWallCapture::captureLayouts()
{
    const QUrl landscape = fixtureUrl(QStringLiteral("landscape-reference.mp4"));
    const QUrl portrait = fixtureUrl(QStringLiteral("portrait-reference.mp4"));
    const QUrl longName = fixtureUrl(QStringLiteral("2026-10-08-comparison-take-02-landscape-reference-with-a-long-descriptive-filename.mp4"));
    const QUrl invalid = fixtureUrl(QStringLiteral("unreadable-reference.mp4"));
    for (const QUrl &url : {landscape, portrait, longName, invalid})
        QVERIFY2(QFileInfo::exists(url.toLocalFile()), qPrintable(QStringLiteral("Missing fixture %1").arg(url.toLocalFile())));
    QVERIFY(QDir().mkpath(mOutput));

    KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("VideoWall")).writeEntry("Volume", 0);
    KSharedConfig::openConfig()->sync();
    MainWindow window;
    window.resize(1500, 900);
    window.setInitialUrl(QUrl::fromLocalFile(mFixtures));
    window.showVideoWall({});
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto wall = window.findChild<VideoWallPage *>();
    QVERIFY(wall);

    capture(window, wall, QStringLiteral("02-empty-wall.png"));
    wall->addUrls({landscape});
    capture(window, wall, QStringLiteral("03-single-pane.png"));
    wall->addUrls({longName});
    capture(window, wall, QStringLiteral("04-two-panes.png"));
    window.contextManager()->setUrlToSelect(portrait);
    capture(window, wall, QStringLiteral("05-browser-selection.png"));
    wall->addUrls({portrait, landscape});
    capture(window, wall, QStringLiteral("06-four-mixed-aspect.png"));
    wall->addUrls({longName, portrait});
    capture(window, wall, QStringLiteral("07-six-mixed-aspect.png"));
    wall->clear();
    wall->addUrls({landscape, portrait, longName, landscape});
    window.resize(1000, 700);
    capture(window, wall, QStringLiteral("08-narrow-four-panes.png"));

    wall->clear();
    window.resize(1500, 900);
    wall->addUrls({landscape, invalid});
    capture(window, wall, QStringLiteral("09-error-pane.png"), invalid);

    wall->clear();
    wall->addUrls({landscape, portrait});
    wall->selectAudioNumber(2);
    QAction *focusView = window.actionCollection()->action(QStringLiteral("wall_focus_view"));
    QVERIFY(focusView && focusView->isCheckable());
    focusView->setChecked(true);
    capture(window, wall, QStringLiteral("10-focus-enlarged.png"));
    focusView->setChecked(false);

    wall->setMuted(true);
    wall->panes().first()->setPlaybackIntent(false);
    capture(window, wall, QStringLiteral("11-muted-paused.png"));

    wall->clear();
    wall->addPlaylist({landscape, portrait, longName});
    wall->addPlaylist({portrait, landscape});
    wall->panes().first()->setRepeatMode(VideoPane::RepeatPlaylist);
    wall->panes().last()->setRepeatMode(VideoPane::RepeatOne);
    capture(window, wall, QStringLiteral("12-playlists.png"));
    wall->pauseAll();
    wall->panes().first()->showPlaylist();
    QTest::qWait(250);
    auto popup = window.findChild<QMenu *>(QStringLiteral("panePlaylistMenu"));
    QVERIFY(popup && popup->isVisible());
    const QPixmap menuScreenshot = window.screen()->grabWindow(0);
    QVERIFY(!menuScreenshot.isNull());
    QVERIFY(menuScreenshot.save(mOutput + QStringLiteral("/13-playlist-menu.png")));
    popup->close();
    window.resize(1000, 700);
    wall->addPlaylist({landscape, longName});
    wall->addPlaylist({portrait, landscape});
    wall->togglePauseAll();
    capture(window, wall, QStringLiteral("14-narrow-playlists.png"));
}

int main(int argc, char **argv)
{
    if (argc != 5 || QByteArray(argv[1]) != "--fixtures" || QByteArray(argv[3]) != "--output") {
        qCritical("Usage: videowallcapture --fixtures FIXTURE-DIR --output OUTPUT-DIR");
        return 2;
    }
    const QString fixtures = QFileInfo(QString::fromLocal8Bit(argv[2])).absoluteFilePath();
    const QString output = QFileInfo(QString::fromLocal8Bit(argv[4])).absoluteFilePath();
    KIconTheme::initTheme();
    QApplication app(argc, argv);
#if HAVE_KSTYLEMANAGER
    KStyleManager::initStyle();
#endif
    KAboutData::setApplicationData(KAboutData(QStringLiteral("ghawren-view"), QStringLiteral("Ghawren View"), QStringLiteral("0.1")));
    KLocalizedString::setApplicationDomain("gwenview");

    VideoWallCapture capture(fixtures, output);
    // qExec gets only its executable argument; the capture paths were parsed
    // above and must not be interpreted as Qt Test function/filter options.
    char *testArgv[] = {argv[0], nullptr};
    return QTest::qExec(&capture, 1, testArgv);
}

#include "videowallcapture.moc"
