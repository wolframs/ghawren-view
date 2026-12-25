/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include <app/browsemainpage.h>
#include <app/filtercontroller.h>
#include <app/foldersplit.h>
#include <app/folderviewcontextmanageritem.h>
#include <app/mainwindow.h>
#include <app/videopane.h>
#include <app/videowallpage.h>
#include <lib/contextmanager.h>
#include <lib/thumbnailview/thumbnailview.h>

#include <QAbstractItemModel>
#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QAudioOutput>
#include <QCollator>
#include <QComboBox>
#include <QCursor>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMediaPlayer>
#include <QMenu>
#include <QMimeData>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSlider>
#include <QSplitter>
#include <QStandardPaths>
#include <QStringList>
#include <QStyle>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVideoWidget>
#include <QWheelEvent>
#include <QWindow>
#include <qpa/qwindowsysteminterface.h>
#include <functional>

#include <KAboutData>
#include <KActionCollection>
#include <KActionMenu>
#include <KConfig>
#include <KDirModel>
#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KSqueezedTextLabel>
#include <KToolBar>
#include <KXMLGUIFactory>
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
    void videoSurfaceOnlySelectsAudioOnLeftClick();
    void mutePersistsAcrossNumberedSourceSelection();
    void bulkPauseResumePreservesIndividualPauseIntent();
    void hiddenModeRequiresExplicitResume();
    void undoCloseAndClearReleasesAndRestoresPlayers();
    void initialControlsSilentMediaAndRetry();
    void splitterWidthSurvivesWallRoundTrip();
    void videosOnlyAndQuickFindKeepFoldersAndPlayback();
    void pausedSessionRecoveryRestoresEntries();
    void undoReplacementPreservesNewSourceAndMute();
    void enlargingKeepsHiddenPanePlaying();
    void focusViewRestoresPriorWallAndWindowState();
    void wallCommandsAreDisabledInBrowseMode();
    void seekInputRequiresFocus();
    void accessibleControlsDistinguishDuplicatePanes();
    void dragFeedbackMatchesCapacityAndMediaTypes();
    void playlistEndModes_data();
    void playlistEndModes();
    void playlistNavigationPreservesPausedIntent();
    void playlistAppendPreservesCurrentPlayback();
    void playlistDropsGroupAndAppendAtPaneLimit();
    void playlistUndoRestoresQueueAndPosition();
    void playlistSessionRecoveryPreservesQueuePaused();
    void playlistShortcutsTargetChosenSource();
    void playlistPanelEditsPreservePausedIntentAndCloseUndo();
    void largePlaylistPanelStaysBoundedAndSearchable();
    void shuffleVisitsEveryVideoOncePerRound();
    void paneButtonsAndKeysToggleLoopRepeatShuffle();
    void playlistReorderAndInsertKeepCurrentVideo();
    void fullScreenWallHidesBrowserAndIdleControls();
    void doubleClickMaximizesPaneAndEscapeRestoresGrid();
    void playingOnePaneLeavesPausedWallWaiting();
    void secondEscapeLeavesTheWall();
    void newSingleVideoPanesLoopByDefault();
    void keysLeaveFullScreenControlsHidden();
    void keysLeaveWindowedAutoHiddenControlsHidden();
    void tabRevealsHiddenControls();
    void shortcutHelpTogglesByKeyAndMenuAndPersists();
    void shortcutHelpListsTheLiveShortcuts();
    void shortcutHelpLeavesKeysAndPointerToPanes();
    void shortcutHelpShowsOverPlayingVideo();
    void shortcutHelpLeavesFullscreenChromeHidden();
    void questionMarkStillTypesIntoTextFields();
    void wallShortcutsAreUnambiguous();
    void wallButtonsGetNoAutomaticAccelerators();
    void digitsPickPaneForKeysAndSound();
    void digitForEmptySlotChangesNothing();
    void tabAndPagingKeysCyclePanes();
    void tabAndPagingKeysStayOnControls();
    void pickingPaneSwitchesMaximizedPane();
    void pickingPanesInFullScreenLeavesControlsHidden();
    void digitsStayTextInFieldsAndBrowser();
    void browserAndWallJumpBothWays();
    void shortcutHelpListsPanePickingFirst();
    void splitChunksAreConsecutiveAndBalanced();
    void splitCurrentFolderIntoPanes_data();
    void splitCurrentFolderIntoPanes();
    void splitMenuDisablesImpossibleCounts();
    void splitFitsBesideOpenPanes();
    void splitWithoutRoomReplacesWallAndUndoRestores();
    void folderContextMenuSplitsSubfolderInBrowserOrder();
    void folderTreeMenuOffersSplit();
    void splitActionFromBrowseSwitchesToWall();
    void largeFolderSplitCreatesOnlyPanePlayers();
    void wallHeaderSharesTheToolbarRow();
    void pathBarCarriesPreviousAndNextOnTheWall();
    void headerLabelsFollowTheWidthOnly();
    void fullScreenPutsTheHeaderAboveThePanes();
    void shortcutHelpSitsInTheWallCorner();
    void toolbarRebuildKeepsTheHeader();
    void selectAllCountsEachFileOnce();
    void fullWallOffersAStripForANewPane();
    void foldersPlayAsPlaylists();
    void severalFoldersSplitTogetherOrPlayAPaneEach();
    void playingVideoMovesToAnotherPane();
    void playlistWindowMovesVideosToOtherPanes();
    void draggedPlaylistRowsMoveBetweenPanes();
    void mouseDragsRunTheRealMachinery();
    void moveKeysActOncePerPressAndFromTheSearchField();
    void stripKeepsOutOfReordersAndAMaximizedPane();
    void movingManyRowsChangesThePlaylistOnce();
    void selectionStaysWithItsVideos();
    void aMoveCanBeUndone();
    void aMoveTakesOverUndo();
    void staleRowsAreNotMoved();
    void repeatingPlaylistStartsOverWhenItsLastVideoLeaves();
    void moveKeysWorkFromEveryControlOfThePlaylistWindow();
    void closingTheSourceOfARowDragIsSafe();
    void droppedFilesAreNeverMoved();
    void slowFoldersKeepTheirNoticeAndAHiddenWallQuiet();
    void addAndAdvanceWaitsForWhatWasAdded();
    void stripSaysWhatADropDoes();
    void addSelectedSpeaksUpOnAFullWall();
    void moveMenusNameTheirKeys();
    void splitButtonFollowsSelectedFolders();
    void unreadableFoldersAreNamedAsSuch();
    void undoOfAReplacedWallGivesTheSoundBack();
    void aVideoDraggedPastItsTwinKeepsTheRowNumbers();
    void closingTheWindowWaitsForARowDrag();

private:
    QString splitFolder(const QString &name) const;
    void browseTo(const QString &path);
    QMenu *openSplitActionMenu();
    QMenu *contextSplitMenu(QMenu *popup) const;
    // Selects the browser's entries of these names, and nothing else.
    void selectInBrowser(const QStringList &names);
    // Sends a drag of data onto target and drops it at position (the centre
    // by default); false when the target refuses it.
    bool dropOn(QWidget *target, const QMimeData *data, Qt::DropAction action = Qt::CopyAction, const QPoint &position = QPoint(-1, -1));
    bool dropUrls(QWidget *target, const QList<QUrl> &urls);
    QWidget *newPaneStrip() const;
    // The wall's status line in full; the label itself elides it.
    QString wallStatus() const;
    // Presses the mouse at a point of one widget, drags to a point of
    // another and lets go there, through Qt's real drag and drop. midway
    // runs while the drag hovers over the target.
    // A release point of (-1, -1) is the target's centre, wherever the
    // target is by then; via is hovered on the way.
    void dragWithMouse(QWidget *from,
                       const QPoint &press,
                       QWidget *to,
                       const QPoint &release,
                       const std::function<void()> &midway = {},
                       QWidget *via = nullptr);
    // What dragging these rows out of a pane's playlist window carries.
    QMimeData *playlistRowsMime(VideoPane *pane, const QList<int> &rows);
    void withContextMenu(const std::function<void()> &open, const std::function<void(QMenu *)> &inspect);
    QStringList splitSeries() const;
    QTemporaryDir mFixtures;
    QList<QUrl> mUrls;
    QUrl mSilentUrl;
    QUrl mUnreadableUrl;
    MainWindow *mWindow = nullptr;
    VideoWallPage *mWall = nullptr;
    QList<VideoPane *> panes() const;
    int audibleCount() const;
    QString revealedChrome(bool fullScreen) const;
    void pressKeysOnHiddenWall(bool fullScreen);
    QWidget *shortcutHelp() const;
    QStringList shortcutHelpLines() const;
    // Presses a key on whatever has focus, as a keyboard would.
    void pressOnFocus(int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    // The pane that has both the keyboard and the sound, or null.
    VideoPane *pickedPane() const;
};

void VideoWallTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    // Qt test mode otherwise shares ~/.qttest/config across simultaneous runs.
    QVERIFY(mFixtures.isValid());
    KConfig::setMainConfigName(mFixtures.filePath(QStringLiteral("test-settingsrc")));
    KAboutData::setApplicationData(KAboutData(QStringLiteral("ghawren-view-tests"), QStringLiteral("Ghawren View tests"), QStringLiteral("0.1")));
    KLocalizedString::setApplicationDomain("gwenview");
    QVERIFY(mFixtures.isValid());
    QVERIFY(QDir().mkpath(mFixtures.path() + QStringLiteral("/another-folder")));
    const QString ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    QVERIFY2(!ffmpeg.isEmpty(), "ffmpeg is required to generate the real playback fixtures");
    for (int i = 0; i < 2; ++i) {
        const QString path = mFixtures.path() + QStringLiteral("/feed-%1.mp4").arg(i + 1);
        QProcess encoder;
        encoder.start(ffmpeg,
                      {QStringLiteral("-hide_banner"),
                       QStringLiteral("-loglevel"),
                       QStringLiteral("error"),
                       QStringLiteral("-f"),
                       QStringLiteral("lavfi"),
                       QStringLiteral("-i"),
                       i == 0 ? QStringLiteral("testsrc2=size=320x180:rate=15") : QStringLiteral("testsrc=size=320x180:rate=15"),
                       QStringLiteral("-f"),
                       QStringLiteral("lavfi"),
                       QStringLiteral("-i"),
                       QStringLiteral("sine=frequency=%1:sample_rate=48000").arg(i == 0 ? 440 : 880),
                       QStringLiteral("-t"),
                       QStringLiteral("12"),
                       QStringLiteral("-c:v"),
                       QStringLiteral("mpeg4"),
                       QStringLiteral("-q:v"),
                       QStringLiteral("6"),
                       QStringLiteral("-pix_fmt"),
                       QStringLiteral("yuv420p"),
                       QStringLiteral("-c:a"),
                       QStringLiteral("aac"),
                       QStringLiteral("-y"),
                       path});
        QVERIFY(encoder.waitForFinished(15000));
        QVERIFY2(encoder.exitCode() == 0, encoder.readAllStandardError().constData());
        mUrls.append(QUrl::fromLocalFile(path));
    }

    const QString silentPath = mFixtures.path() + QStringLiteral("/silent.mp4");
    QProcess silentEncoder;
    silentEncoder.start(ffmpeg,
                        {QStringLiteral("-hide_banner"),
                         QStringLiteral("-loglevel"),
                         QStringLiteral("error"),
                         QStringLiteral("-f"),
                         QStringLiteral("lavfi"),
                         QStringLiteral("-i"),
                         QStringLiteral("testsrc2=size=320x180:rate=15"),
                         QStringLiteral("-t"),
                         QStringLiteral("12"),
                         QStringLiteral("-c:v"),
                         QStringLiteral("mpeg4"),
                         QStringLiteral("-q:v"),
                         QStringLiteral("6"),
                         QStringLiteral("-pix_fmt"),
                         QStringLiteral("yuv420p"),
                         QStringLiteral("-y"),
                         silentPath});
    QVERIFY(silentEncoder.waitForFinished(15000));
    QVERIFY2(silentEncoder.exitCode() == 0, silentEncoder.readAllStandardError().constData());
    mSilentUrl = QUrl::fromLocalFile(silentPath);

    const QString unreadablePath = mFixtures.path() + QStringLiteral("/another-folder/unreadable.mp4");
    QFile unreadable(unreadablePath);
    QVERIFY(unreadable.open(QIODevice::WriteOnly));
    QCOMPARE(unreadable.write("not a video"), qint64(11));
    unreadable.close();
    mUnreadableUrl = QUrl::fromLocalFile(unreadablePath);

    QImage image(16, 16, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::red);
    QVERIFY(image.save(mFixtures.path() + QStringLiteral("/image.png")));

    // Folders to split: a numbered series among other files, small and empty
    // folders, and a large one. Copies are enough; content does not matter.
    for (const QString &name : {QStringLiteral("series"), QStringLiteral("three"), QStringLiteral("single"), QStringLiteral("empty"), QStringLiteral("large")})
        QVERIFY(QDir().mkpath(splitFolder(name)));
    for (const QString &name : splitSeries())
        QVERIFY(QFile::copy(mUrls[0].toLocalFile(), splitFolder(QStringLiteral("series")) + QLatin1Char('/') + name));
    for (const QString &folder : {QStringLiteral("series"), QStringLiteral("single"), QStringLiteral("empty")})
        QVERIFY(image.save(splitFolder(folder) + QStringLiteral("/cover.png")));
    QFile notes(splitFolder(QStringLiteral("series")) + QStringLiteral("/notes.txt"));
    QVERIFY(notes.open(QIODevice::WriteOnly));
    notes.write("not a video\n");
    notes.close();
    for (int i = 1; i <= 3; ++i)
        QVERIFY(QFile::copy(mUrls[1].toLocalFile(), splitFolder(QStringLiteral("three")) + QStringLiteral("/part-%1.mp4").arg(i)));
    QVERIFY(QFile::copy(mUrls[1].toLocalFile(), splitFolder(QStringLiteral("single")) + QStringLiteral("/only.mp4")));
    for (int i = 1; i <= 240; ++i)
        QVERIFY(QFile::link(mUrls[i % 2].toLocalFile(), splitFolder(QStringLiteral("large")) + QStringLiteral("/clip-%1.mp4").arg(i, 3, 10, QLatin1Char('0'))));
}

QString VideoWallTest::splitFolder(const QString &name) const
{
    return mFixtures.path() + QStringLiteral("/split/") + name;
}

QStringList VideoWallTest::splitSeries() const
{
    QStringList names{QStringLiteral("ep-1.mp4"),
                      QStringLiteral("ep-2.mp4"),
                      QStringLiteral("ep-3.mp4"),
                      QStringLiteral("ep-4.mp4"),
                      QStringLiteral("ep-5.mp4"),
                      QStringLiteral("ep-9.mp4"),
                      QStringLiteral("ep-10.mp4")};
    // In the browser's order. Natural order puts episode 10 last; the C
    // locale knows only plain text order, in the browser as here.
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(names.begin(), names.end(), collator);
    return names;
}

void VideoWallTest::init()
{
    // Keep persisted wall settings and session state from one case out of the next.
    auto config = KSharedConfig::openConfig();
    KConfigGroup wallConfig(config, QStringLiteral("VideoWall"));
    wallConfig.deleteGroup();
    wallConfig.writeEntry("Volume", 0);
    // Most cases start from the plain play-once state.
    wallConfig.writeEntry("LoopNewVideos", false);
    config->sync();
    mWindow = new MainWindow;
    mWindow->resize(1500, 900);
    mWindow->setInitialUrl(QUrl::fromLocalFile(mFixtures.path()));
    mWall = mWindow->findChild<VideoWallPage *>();
    QVERIFY(mWall);
    mWindow->showVideoWall(mUrls);
    mWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(mWindow));
    mWindow->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(mWindow));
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

// Names whatever wall chrome shows although the controls are hidden; empty when
// everything is as hidden as it should be.
QString VideoWallTest::revealedChrome(bool fullScreen) const
{
    QStringList shown;
    if (!mWall->chromeHidden())
        shown << QStringLiteral("chromeHidden() is false");
    // Windowed auto-hide hides only the pane controls.
    if (fullScreen && mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"))->isVisible())
        shown << QStringLiteral("wall header");
    const auto wallPanes = mWall->panes();
    for (int i = 0; i < wallPanes.size(); ++i) {
        for (const QString &bar : {QStringLiteral("paneTitleBar"), QStringLiteral("paneControlBar")})
            if (wallPanes[i]->findChild<QWidget *>(bar)->isVisible())
                shown << QStringLiteral("%1 of pane %2").arg(bar).arg(i + 1);
    }
    const auto background = mWall->findChild<QWidget *>(QStringLiteral("videoWallBackground"));
    if (fullScreen && background->cursor().shape() != Qt::BlankCursor)
        shown << QStringLiteral("cursor");
    return shown.join(QStringLiteral(", "));
}

// Drives every class of wall key at a wall whose controls are hidden.
void VideoWallTest::pressKeysOnHiddenWall(bool fullScreen)
{
    auto chromeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallChromeTimer"));
    // From here on a reveal would stay, so a key that reveals cannot hide it.
    chromeTimer->setInterval(60000);
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    const auto video = [](VideoPane *pane) {
        return pane->findChild<QVideoWidget *>();
    };
    video(first)->setFocus();
    QTRY_VERIFY(video(first)->hasFocus());
    const auto press = [this, fullScreen](Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        QWidget *target = QApplication::focusWidget();
        QVERIFY2(target && mWall->isAncestorOf(target), "keyboard focus left the wall");
        QTest::keyClick(target, key, modifiers);
        // Layout changes deliver their synthetic pointer motion late.
        QTest::qWait(40);
        const QString shown = revealedChrome(fullScreen);
        QVERIFY2(shown.isEmpty(), qPrintable(QStringLiteral("%1 revealed %2").arg(QKeySequence(key | modifiers).toString(), shown)));
    };

    // Plain pane keys on the focused video.
    press(Qt::Key_Space);
    QTRY_COMPARE(first->player()->playbackState(), QMediaPlayer::PausedState);
    press(Qt::Key_K);
    QTRY_COMPARE(first->player()->playbackState(), QMediaPlayer::PlayingState);
    for (Qt::Key key : {Qt::Key_Right, Qt::Key_Left, Qt::Key_Home})
        press(key);
    // Loop, repeat and shuffle toggles, each switched back.
    press(Qt::Key_L);
    QCOMPARE(first->repeatMode(), VideoPane::RepeatOne);
    press(Qt::Key_R);
    QCOMPARE(first->repeatMode(), VideoPane::RepeatPlaylist);
    press(Qt::Key_R);
    press(Qt::Key_S);
    QVERIFY(first->shuffle());
    press(Qt::Key_S);
    QCOMPARE(first->repeatMode(), VideoPane::NoRepeat);
    // Track changes.
    press(Qt::Key_N);
    QCOMPARE(first->currentIndex(), 1);
    press(Qt::Key_P);
    QCOMPARE(first->currentIndex(), 0);
    // Maximize and restore change the layout under a resting pointer.
    press(Qt::Key_F);
    QCOMPARE(mWall->enlargedPaneNumber(), 1);
    press(Qt::Key_Return);
    QVERIFY(!mWall->isEnlarged());
    // Sound follows M on the focused pane.
    video(second)->setFocus();
    QTRY_VERIFY(video(second)->hasFocus());
    press(Qt::Key_M);
    QCOMPARE(mWall->audioPane(), second);

    // Numbered sound selection.
    press(Qt::Key_1, Qt::AltModifier);
    QCOMPARE(mWall->audioPane(), first);
    // Wall chords: mute, pause all, and the chosen pane's playlist commands.
    press(Qt::Key_M, Qt::ControlModifier | Qt::AltModifier);
    QVERIFY(first->audioOutput()->isMuted());
    press(Qt::Key_M, Qt::ControlModifier | Qt::AltModifier);
    press(Qt::Key_P, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(second->player()->playbackState(), QMediaPlayer::PausedState);
    press(Qt::Key_P, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(second->player()->playbackState(), QMediaPlayer::PlayingState);
    press(Qt::Key_R, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(first->repeatMode(), VideoPane::RepeatOne);
    press(Qt::Key_S, Qt::ControlModifier | Qt::AltModifier);
    QVERIFY(first->shuffle());
    press(Qt::Key_S, Qt::ControlModifier | Qt::AltModifier);
    first->setRepeatMode(VideoPane::NoRepeat);
    press(Qt::Key_Right, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(first->currentIndex(), 1);
    press(Qt::Key_Left, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(first->currentIndex(), 0);
    press(Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(first->player()->playbackState(), QMediaPlayer::PausedState);
    press(Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(first->player()->playbackState(), QMediaPlayer::PlayingState);
    press(Qt::Key_E, Qt::ControlModifier | Qt::AltModifier);
    QVERIFY(mWall->isEnlarged());
    press(Qt::Key_E, Qt::ControlModifier | Qt::AltModifier);
    QVERIFY(!mWall->isEnlarged());
    press(Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);

    // Undo brings panes back, and their notice, without their controls.
    mWindow->actionCollection()->action(QStringLiteral("wall_clear"))->trigger();
    QCOMPARE(mWall->paneCount(), 0);
    mWall->setFocus();
    QTest::keyClick(mWall, Qt::Key_Z, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(mWall->paneCount(), 2);
    QTest::qWait(40);
    QVERIFY2(revealedChrome(fullScreen).isEmpty(), qPrintable(QStringLiteral("Undo revealed ") + revealedChrome(fullScreen)));
}

QWidget *VideoWallTest::shortcutHelp() const
{
    return mWall->findChild<QWidget *>(QStringLiteral("wallShortcutHelp"));
}

QStringList VideoWallTest::shortcutHelpLines() const
{
    return shortcutHelp()->accessibleDescription().split(QLatin1Char('\n'));
}

namespace
{
// A key as the X server delivers it, scan code included, so that Qt's xkb
// shortcut matching runs as it does for a real keyboard.
void sendNativeKey(QWindow *window, int key, Qt::KeyboardModifiers modifiers, quint32 scanCode, quint32 keySym, quint32 nativeModifiers, const QString &text)
{
    for (const auto type : {QEvent::KeyPress, QEvent::KeyRelease})
        QWindowSystemInterface::handleExtendedKeyEvent(window, type, key, modifiers, scanCode, keySym, nativeModifiers, text);
    QWindowSystemInterface::flushWindowSystemEvents();
    QCoreApplication::processEvents();
}
// Xvfb's default US layout: `?` is Shift on the slash key (keycode 61).
constexpr quint32 UsSlashScanCode = 61;
constexpr quint32 XShiftMask = 1;
constexpr quint32 XQuestionKeySym = 0x3f;
}

void VideoWallTest::pressOnFocus(int key, Qt::KeyboardModifiers modifiers)
{
    QWidget *target = QApplication::focusWidget();
    QVERIFY(target);
    QTest::keyClick(target, Qt::Key(key), modifiers);
}

VideoPane *VideoWallTest::pickedPane() const
{
    VideoPane *sound = mWall->audioPane();
    QWidget *focus = QApplication::focusWidget();
    if (!sound || !focus || !sound->isAncestorOf(focus))
        return nullptr;
    return sound;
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
    qInfo() << "Wall rendering:" << QGuiApplication::platformName() << QApplication::style()->objectName() << "DPR" << mWindow->devicePixelRatioF()
            << "translucent window" << mWindow->testAttribute(Qt::WA_TranslucentBackground);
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
            QCOMPARE(panePaint.pixelColor(1, players[i]->height() / 2), i == audible ? QColor(109, 127, 199) : QColor(69, 79, 99));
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
    QAction *clearWall = mWindow->actionCollection()->action(QStringLiteral("wall_clear"));
    QVERIFY(clearWall && clearWall->isEnabled());
    clearWall->trigger();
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

void VideoWallTest::videoSurfaceOnlySelectsAudioOnLeftClick()
{
    const auto players = panes();
    auto firstVideo = players[0]->findChild<QVideoWidget *>();
    auto secondVideo = players[1]->findChild<QVideoWidget *>();
    QVERIFY(firstVideo && secondVideo);
    QVERIFY(!players[0]->audioOutput()->isMuted());
    QVERIFY(players[1]->audioOutput()->isMuted());

    // Dismiss the wall's context menu from its nested event loop after checking
    // the real right-click event path on the video surface.
    QTimer::singleShot(0, qApp, [] {
        if (QWidget *popup = QApplication::activePopupWidget()) {
            popup->close();
        }
    });
    QTest::mouseClick(secondVideo, Qt::RightButton);
    QCOMPARE(audibleCount(), 1);
    QVERIFY(!players[0]->audioOutput()->isMuted());
    QVERIFY(players[1]->audioOutput()->isMuted());

    QTest::mouseClick(secondVideo, Qt::MiddleButton);
    QCOMPARE(audibleCount(), 1);
    QVERIFY(!players[0]->audioOutput()->isMuted());
    QVERIFY(players[1]->audioOutput()->isMuted());

    QTest::mouseClick(secondVideo, Qt::LeftButton);
    QCOMPARE(audibleCount(), 1);
    QVERIFY(players[0]->audioOutput()->isMuted());
    QVERIFY(!players[1]->audioOutput()->isMuted());
}

void VideoWallTest::mutePersistsAcrossNumberedSourceSelection()
{
    const auto players = panes();
    QAction *mute = mWindow->actionCollection()->action(QStringLiteral("wall_mute"));
    QAction *sourceTwo = mWindow->actionCollection()->action(QStringLiteral("wall_source_2"));
    QVERIFY(mute && mute->isCheckable() && sourceTwo);
    mute->setChecked(true);
    sourceTwo->trigger();
    QCOMPARE(audibleCount(), 0);
    QVERIFY(players[0]->audioOutput()->isMuted());
    QVERIFY(players[1]->audioOutput()->isMuted());

    mute->setChecked(false);
    QCOMPARE(audibleCount(), 1);
    QVERIFY(players[0]->audioOutput()->isMuted());
    QVERIFY(!players[1]->audioOutput()->isMuted());

    mWall->selectAudioNumber(6);
    QCOMPARE(audibleCount(), 1);
    QVERIFY(!players[1]->audioOutput()->isMuted());
}

void VideoWallTest::bulkPauseResumePreservesIndividualPauseIntent()
{
    const auto players = panes();
    QAction *pause = mWindow->actionCollection()->action(QStringLiteral("wall_pause_all"));
    QVERIFY(pause);
    QTest::mouseClick(players[1]->findChild<QToolButton *>(QStringLiteral("playPauseButton")), Qt::LeftButton);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(players[0]->playbackIntent());
    QVERIFY(!players[1]->playbackIntent());

    pause->trigger();
    QTRY_COMPARE(players[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(players[0]->playbackIntent());
    QVERIFY(!players[1]->playbackIntent());

    pause->trigger();
    QTRY_COMPARE(players[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    QCOMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(players[0]->playbackIntent());
    QVERIFY(!players[1]->playbackIntent());
}

void VideoWallTest::hiddenModeRequiresExplicitResume()
{
    const auto before = panes();
    mWall->pauseForHiddenMode();
    QTRY_COMPARE(before[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_COMPARE(before[1]->player()->playbackState(), QMediaPlayer::PausedState);

    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QVERIFY(!mWall->isVisible());
    mWindow->actionCollection()->action(QStringLiteral("video_wall"))->trigger();
    QVERIFY(mWall->isVisible());
    QCOMPARE(panes(), before);
    QCOMPARE(before[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(before[1]->player()->playbackState(), QMediaPlayer::PausedState);

    QAction *pause = mWindow->actionCollection()->action(QStringLiteral("wall_pause_all"));
    QVERIFY(pause);
    QCOMPARE(pause->text(), QStringLiteral("Resume wall"));
    pause->trigger();
    QTRY_COMPARE(before[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    QTRY_COMPARE(before[1]->player()->playbackState(), QMediaPlayer::PlayingState);
}

void VideoWallTest::undoCloseAndClearReleasesAndRestoresPlayers()
{
    auto original = panes();
    auto slider = original[0]->findChild<QSlider *>(QStringLiteral("seekSlider"));
    QVERIFY(slider && slider->isEnabled());
    slider->setValue(3300);
    QTRY_VERIFY(qAbs(original[0]->player()->position() - 3960) < 400);
    QTest::mouseClick(original[0]->findChild<QToolButton *>(QStringLiteral("playPauseButton")), Qt::LeftButton);
    QTRY_COMPARE(original[0]->player()->playbackState(), QMediaPlayer::PausedState);
    const qint64 savedPosition = original[0]->player()->position();
    const QUrl savedUrl = original[0]->url();

    QTest::mouseClick(original[0]->findChild<QToolButton *>(QStringLiteral("closePaneButton")), Qt::LeftButton);
    QCOMPARE(mWall->paneCount(), 1);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), mWall->paneCount());
    QAction *undo = mWindow->actionCollection()->action(QStringLiteral("wall_undo"));
    QVERIFY(undo && undo->isEnabled());
    undo->trigger();
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->urls().first(), savedUrl);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), mWall->paneCount());
    VideoPane *restored = nullptr;
    for (VideoPane *pane : panes()) {
        if (pane->url() == savedUrl) {
            restored = pane;
            break;
        }
    }
    QVERIFY(restored);
    QTRY_VERIFY(qAbs(restored->player()->position() - savedPosition) < 500);
    QCOMPARE(restored->player()->playbackState(), QMediaPlayer::PausedState);

    mWall->clear();
    QCOMPARE(mWall->paneCount(), 0);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), 0);
    QVERIFY(undo->isEnabled());
    undo->trigger();
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->urls(), mUrls);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), mWall->paneCount());
    for (const QUrl &url : mUrls) {
        VideoPane *pane = nullptr;
        for (VideoPane *candidate : panes()) {
            if (candidate->url() == url) {
                pane = candidate;
                break;
            }
        }
        QVERIFY(pane);
        QTRY_VERIFY(pane->player()->position() > 150);
    }
}

void VideoWallTest::initialControlsSilentMediaAndRetry()
{
    for (VideoPane *pane : panes()) {
        auto play = pane->findChild<QToolButton *>(QStringLiteral("playPauseButton"));
        QVERIFY(play);
        QVERIFY(!play->icon().isNull());
    }
    auto initialPlay = panes().first()->findChild<QToolButton *>(QStringLiteral("playPauseButton"));
    QCOMPARE(initialPlay->text(), QStringLiteral("Pause"));

    mWall->addUrls({mSilentUrl});
    VideoPane *silent = panes().last();
    QTRY_VERIFY_WITH_TIMEOUT(silent->player()->position() > 150, 10000);
    QTRY_VERIFY_WITH_TIMEOUT((silent->player()->mediaStatus() == QMediaPlayer::LoadedMedia || silent->player()->mediaStatus() == QMediaPlayer::BufferedMedia)
                                 && !silent->player()->hasAudio(),
                             10000);
    QVERIFY(silent->stateDescription().contains(QStringLiteral("No audio"), Qt::CaseInsensitive));
    QCOMPARE(silent->findChild<QToolButton *>(QStringLiteral("playPauseButton"))->text(), QStringLiteral("Pause"));

    mWall->addUrls({mUnreadableUrl});
    VideoPane *failed = panes().last();
    QTRY_VERIFY_WITH_TIMEOUT(failed->player()->error() != QMediaPlayer::NoError, 10000);
    QCOMPARE(failed->stateDescription(), QStringLiteral("Failed"));
    auto retry = failed->findChild<QToolButton *>(QStringLiteral("retryButton"));
    QVERIFY(retry);

    QVERIFY(QFile::remove(mUnreadableUrl.toLocalFile()));
    QVERIFY(QFile::copy(mUrls.first().toLocalFile(), mUnreadableUrl.toLocalFile()));
    QTest::mouseClick(retry, Qt::LeftButton);
    auto video = failed->findChild<QVideoWidget *>();
    QVERIFY(video);
    QTRY_VERIFY_WITH_TIMEOUT(video->videoSink()->videoFrame().isValid(), 10000);
    QCOMPARE(failed->stateDescription().contains(QStringLiteral("Failed")), false);
}

void VideoWallTest::splitterWidthSurvivesWallRoundTrip()
{
    auto splitter = mWall->findChild<QSplitter *>();
    QVERIFY(splitter);
    QVERIFY(splitter->count() >= 2);
    const int originalWidth = splitter->sizes().first();
    auto handle = splitter->handle(1);
    QVERIFY(handle);
    const QPoint start = handle->rect().center();
    QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(handle, start + QPoint(120, 0), 100);
    QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, handle->rect().center());
    QTRY_VERIFY(splitter->sizes().first() > originalWidth + 50);
    const int adjustedWidth = splitter->sizes().first();

    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QVERIFY(!mWall->isVisible());
    mWindow->actionCollection()->action(QStringLiteral("video_wall"))->trigger();
    QVERIFY(mWall->isVisible());
    QTRY_VERIFY(qAbs(splitter->sizes().first() - adjustedWidth) <= 8);
}

void VideoWallTest::videosOnlyAndQuickFindKeepFoldersAndPlayback()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QVERIFY(browser);
    auto model = browser->thumbnailView()->model();
    const auto visibleNames = [model]() {
        QStringList names;
        for (int row = 0; row < model->rowCount(); ++row) {
            names.append(QFileInfo(model->index(row, 0).data().toString()).fileName());
        }
        return names;
    };
    QTRY_VERIFY(visibleNames().contains(QStringLiteral("image.png")));
    QVERIFY(visibleNames().contains(QStringLiteral("another-folder")));

    QAction *videosOnly = mWindow->actionCollection()->action(QStringLiteral("wall_videos_only"));
    QVERIFY(videosOnly && videosOnly->isCheckable());
    videosOnly->setChecked(true);
    QTRY_VERIFY(!visibleNames().contains(QStringLiteral("image.png")));
    const QStringList expectedVisible{QStringLiteral("feed-1.mp4"),
                                      QStringLiteral("feed-2.mp4"),
                                      QStringLiteral("silent.mp4"),
                                      QStringLiteral("another-folder")};
    for (const QString &name : expectedVisible) {
        QTRY_VERIFY(visibleNames().contains(name));
    }
    if (QFileInfo(mUnreadableUrl.toLocalFile()).absolutePath() == mFixtures.path()) {
        QTRY_VERIFY(visibleNames().contains(mUnreadableUrl.fileName()));
    }

    const auto before = panes();
    const qint64 beforePosition = before.first()->player()->position();
    QAction *find = mWindow->actionCollection()->action(QStringLiteral("wall_find"));
    QVERIFY(find);
    find->trigger();
    auto nameFilter = browser->findChild<NameFilterWidget *>();
    QTRY_VERIFY(nameFilter);
    auto editor = nameFilter->findChild<QLineEdit *>();
    QVERIFY(editor);
    QTRY_VERIFY(editor->hasFocus());
    QTest::keyClicks(editor, QStringLiteral("feed-1"));
    QVERIFY(visibleNames().contains(QStringLiteral("feed-1.mp4")));
    QVERIFY(visibleNames().contains(QStringLiteral("another-folder")));
    QTRY_VERIFY(!visibleNames().contains(QStringLiteral("feed-2.mp4")));
    QVERIFY(!visibleNames().contains(QStringLiteral("silent.mp4")));

    QTest::keyClick(editor, Qt::Key_Escape);
    for (const QString &name : expectedVisible) {
        QTRY_VERIFY(visibleNames().contains(name));
    }
    QVERIFY(mWall->isVisible());
    QCOMPARE(panes(), before);
    QTRY_VERIFY(before.first()->player()->position() > beforePosition + 350);

    videosOnly->setChecked(false);
    QTRY_VERIFY(visibleNames().contains(QStringLiteral("image.png")));
}

void VideoWallTest::pausedSessionRecoveryRestoresEntries()
{
    auto original = panes();
    auto slider = original[0]->findChild<QSlider *>(QStringLiteral("seekSlider"));
    QVERIFY(slider && slider->isEnabled());
    slider->setValue(4800);
    QTRY_VERIFY(qAbs(original[0]->player()->position() - 5760) < 400);
    QTest::mouseClick(original[0]->findChild<QToolButton *>(QStringLiteral("playPauseButton")), Qt::LeftButton);
    QTRY_COMPARE(original[0]->player()->playbackState(), QMediaPlayer::PausedState);
    const qint64 savedPosition = original[0]->player()->position();

    delete mWindow;
    mWindow = nullptr;
    mWall = nullptr;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    mWindow = new MainWindow;
    mWindow->resize(1500, 900);
    mWindow->setInitialUrl(QUrl::fromLocalFile(mFixtures.path()));
    mWall = mWindow->findChild<VideoWallPage *>();
    QVERIFY(mWall);
    mWindow->showVideoWall({});
    mWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(mWindow));

    QAction *restore = mWindow->actionCollection()->action(QStringLiteral("wall_restore_session"));
    QVERIFY(restore && restore->isEnabled());
    restore->trigger();
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->urls(), mUrls);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), 2);
    QCOMPARE(audibleCount(), 1);
    for (VideoPane *pane : panes()) {
        QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    }
    VideoPane *restoredFirst = nullptr;
    for (VideoPane *pane : panes()) {
        if (pane->url() == mUrls.first()) {
            restoredFirst = pane;
            break;
        }
    }
    QVERIFY(restoredFirst);
    QTRY_VERIFY(qAbs(restoredFirst->player()->position() - savedPosition) < 500);
}

void VideoWallTest::undoReplacementPreservesNewSourceAndMute()
{
    auto original = panes();
    VideoPane *replaced = original.first();
    mWall->setSelectedBrowserUrl(mSilentUrl);
    bool replaceActionTriggered = false;
    QTimer popupWatchdog;
    popupWatchdog.setSingleShot(true);
    connect(&popupWatchdog, &QTimer::timeout, qApp, [] {
        if (QWidget *popup = QApplication::activePopupWidget()) {
            popup->close();
        }
    });
    popupWatchdog.start(5000);
    QTimer::singleShot(0, qApp, [&replaceActionTriggered] {
        auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        if (!menu) {
            return;
        }
        for (QAction *action : menu->actions()) {
            if (action->text() == QStringLiteral("Replace with selected browser video")) {
                replaceActionTriggered = true;
                menu->close();
                action->trigger();
                return;
            }
        }
    });
    replaced->contextMenuRequested(replaced->mapToGlobal(replaced->rect().center()));
    popupWatchdog.stop();
    QVERIFY(replaceActionTriggered);
    QCOMPARE(mWall->urls().first(), mSilentUrl);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), mWall->paneCount());

    mWindow->actionCollection()->action(QStringLiteral("wall_source_2"))->trigger();
    QCOMPARE(audibleCount(), 1);
    QVERIFY(!original[1]->audioOutput()->isMuted());
    QAction *mute = mWindow->actionCollection()->action(QStringLiteral("wall_mute"));
    QVERIFY(mute && mute->isCheckable());
    mute->setChecked(true);
    QCOMPARE(audibleCount(), 0);

    QAction *undo = mWindow->actionCollection()->action(QStringLiteral("wall_undo"));
    QVERIFY(undo && undo->isEnabled());
    undo->trigger();
    QCOMPARE(mWall->urls(), mUrls);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), mWall->paneCount());
    QCOMPARE(audibleCount(), 0);
    mute->setChecked(false);
    QCOMPARE(audibleCount(), 1);
    VideoPane *restoredSource = nullptr;
    VideoPane *currentSource = nullptr;
    for (VideoPane *pane : panes()) {
        if (pane->url() == mUrls.first()) {
            restoredSource = pane;
        } else if (pane->url() == mUrls[1]) {
            currentSource = pane;
        }
    }
    QVERIFY(restoredSource && currentSource);
    QVERIFY(restoredSource->audioOutput()->isMuted());
    QVERIFY(!currentSource->audioOutput()->isMuted());
}

void VideoWallTest::enlargingKeepsHiddenPanePlaying()
{
    const auto before = mWall->panes();
    QCOMPARE(before.size(), 2);
    for (VideoPane *pane : before) {
        auto video = pane->findChild<QVideoWidget *>();
        QVERIFY(video);
        QTRY_VERIFY_WITH_TIMEOUT(video->videoSink()->videoFrame().isValid(), 10000);
    }
    VideoPane *audioSource = mWall->audioPane();
    QVERIFY(audioSource);
    QCOMPARE(audibleCount(), 1);

    // Hide pane 1's native surface behind pane 2 while leaving its player alive.
    mWall->toggleEnlargedPane(2);
    QVERIFY(mWall->isEnlarged());
    QCOMPARE(mWall->enlargedPaneNumber(), 2);
    QVERIFY(!before[0]->isVisible());
    QVERIFY(before[1]->isVisible());
    const qint64 hiddenPosition = before[0]->player()->position();
    QTRY_VERIFY_WITH_TIMEOUT(before[0]->player()->position() > hiddenPosition + 300, 5000);

    auto hiddenSink = before[0]->findChild<QVideoWidget *>()->videoSink();
    QSignalSpy freshFrames(hiddenSink, &QVideoSink::videoFrameChanged);
    mWall->restoreGrid();
    QTRY_VERIFY_WITH_TIMEOUT(freshFrames.count() > 2, 5000);
    QVERIFY(!mWall->isEnlarged());
    QVERIFY2(
        before[0]->isVisible(),
        qPrintable(
            QStringLiteral("Pane hidden=%1, wall visible=%2, window visible=%3").arg(before[0]->isHidden()).arg(mWall->isVisible()).arg(mWindow->isVisible())));
    QVERIFY(before[1]->isVisible());
    QCOMPARE(mWall->panes(), before);
    QCOMPARE(mWall->audioPane(), audioSource);
    QCOMPARE(audibleCount(), 1);
    for (VideoPane *pane : before) {
        QTRY_VERIFY_WITH_TIMEOUT(pane->findChild<QVideoWidget *>()->videoSink()->videoFrame().isValid(), 5000);
    }
}

void VideoWallTest::focusViewRestoresPriorWallAndWindowState()
{
    QAction *focus = mWindow->actionCollection()->action(QStringLiteral("wall_focus_view"));
    QVERIFY(focus && focus->isCheckable());

    // Focus view must restore a pre-existing hidden browser and an existing
    // enlarged pane, while leaving a previously windowed main window windowed.
    mWall->setBrowserVisible(false);
    mWall->toggleEnlargedPane(2);
    QVERIFY(mWall->isEnlarged());
    QCOMPARE(mWall->enlargedPaneNumber(), 2);
    QVERIFY(!mWindow->isFullScreen());
    focus->setChecked(true);
    QVERIFY(mWall->isEnlarged());
    QVERIFY(!mWall->browserVisible());
    QTRY_VERIFY(mWindow->isFullScreen());
    focus->setChecked(false);
    QTRY_VERIFY(!mWindow->isFullScreen());
    QVERIFY(!mWall->browserVisible());
    QVERIFY(mWall->isEnlarged());
    QCOMPARE(mWall->enlargedPaneNumber(), 2);

    // Starting in fullscreen with the browser visible must survive the same
    // focus-view round trip.
    mWall->restoreGrid();
    mWall->setBrowserVisible(true);
    QAction *fullScreen = mWindow->actionCollection()->action(QStringLiteral("fullscreen"));
    QVERIFY(fullScreen);
    if (!mWindow->isFullScreen())
        fullScreen->trigger();
    QTRY_VERIFY(mWindow->isFullScreen());
    // A fullscreen wall puts the browser away; it can be called back.
    QVERIFY(!mWall->browserVisible());
    mWall->setBrowserVisible(true);
    focus->setChecked(true);
    QVERIFY(!mWall->browserVisible());
    focus->setChecked(false);
    QTRY_VERIFY(mWindow->isFullScreen());
    QVERIFY(mWall->browserVisible());
}

void VideoWallTest::wallCommandsAreDisabledInBrowseMode()
{
    const QStringList wallCommands{QStringLiteral("wall_pause_all"),
                                   QStringLiteral("wall_mute"),
                                   QStringLiteral("wall_hide_browser"),
                                   QStringLiteral("wall_find"),
                                   QStringLiteral("wall_enlarge"),
                                   QStringLiteral("wall_focus_view"),
                                   QStringLiteral("wall_source_1")};
    for (const QString &name : wallCommands) {
        QAction *action = mWindow->actionCollection()->action(name);
        QVERIFY2(action, qPrintable(name));
        QVERIFY2(action->isEnabled(), qPrintable(name));
    }

    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    for (const QString &name : wallCommands) {
        QAction *action = mWindow->actionCollection()->action(name);
        QTRY_VERIFY2(!action->isEnabled(), qPrintable(name));
    }

    mWindow->actionCollection()->action(QStringLiteral("video_wall"))->trigger();
    for (const QString &name : wallCommands) {
        QAction *action = mWindow->actionCollection()->action(name);
        QTRY_VERIFY2(action->isEnabled(), qPrintable(name));
    }
}

void VideoWallTest::seekInputRequiresFocus()
{
    const auto players = mWall->panes();
    VideoPane *target = players[0];
    VideoPane *other = players[1];
    target->setPlaybackIntent(false);
    other->setPlaybackIntent(false);
    QTRY_COMPARE(target->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_COMPARE(other->player()->playbackState(), QMediaPlayer::PausedState);

    auto slider = target->findChild<QSlider *>(QStringLiteral("seekSlider"));
    QVERIFY(slider && slider->isEnabled());
    auto otherSlider = other->findChild<QSlider *>(QStringLiteral("seekSlider"));
    QVERIFY(otherSlider);
    otherSlider->setFocus();
    QTRY_VERIFY(otherSlider->hasFocus());
    const qint64 before = target->player()->position();
    const qint64 otherBefore = other->player()->position();
    QWheelEvent wheel(QPointF(slider->rect().center()),
                      QPointF(slider->mapToGlobal(slider->rect().center())),
                      QPoint(),
                      QPoint(0, 120),
                      Qt::NoButton,
                      Qt::NoModifier,
                      Qt::NoScrollPhase,
                      false);
    QCoreApplication::sendEvent(slider, &wheel);
    QTest::qWait(100);
    QVERIFY(qAbs(target->player()->position() - before) < 150);
    QVERIFY(qAbs(other->player()->position() - otherBefore) < 150);

    slider->setFocus();
    QTRY_VERIFY(slider->hasFocus());
    QTest::keyClick(slider, Qt::Key_Right);
    QTRY_VERIFY(qAbs(target->player()->position() - (before + 5000)) < 400);
    QVERIFY(qAbs(other->player()->position() - otherBefore) < 200);
}

void VideoWallTest::accessibleControlsDistinguishDuplicatePanes()
{
    mWall->addUrls({mUrls[0], mUrls[0]});
    QSet<QString> names;
    auto source = mWall->audioPane();
    for (auto pane : mWall->panes()) {
        for (const QString &control : {QStringLiteral("playPauseButton"), QStringLiteral("listenButton"), QStringLiteral("closePaneButton")}) {
            auto button = pane->findChild<QToolButton *>(control);
            QVERIFY(button);
            auto interface = QAccessible::queryAccessibleInterface(button);
            QVERIFY(interface);
            const QString name = interface->text(QAccessible::Name);
            QVERIFY(!name.isEmpty());
            QVERIFY2(!names.contains(name), qPrintable(name));
            names.insert(name);
            button->setFocus();
            QCOMPARE(mWall->audioPane(), source);
        }
    }
    QCOMPARE(names.size(), 12);
    mWall->setMuted(true);
    QVERIFY(mWindow->actionCollection()->action(QStringLiteral("wall_mute"))->isChecked());
    mWall->setMuted(false);
    QVERIFY(!mWindow->actionCollection()->action(QStringLiteral("wall_mute"))->isChecked());
}

void VideoWallTest::dragFeedbackMatchesCapacityAndMediaTypes()
{
    const auto accepts = [this](const QUrl &url) {
        QMimeData data;
        data.setUrls({url});
        QDragEnterEvent event(QPoint(10, 10), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(mWall, &event);
        return event.isAccepted();
    };
    QVERIFY(accepts(mUrls.first()));
    QVERIFY(!accepts(QUrl::fromLocalFile(mFixtures.path() + QStringLiteral("/image.png"))));
    // Drag acceptance is metadata-only: this does not make a network request.
    QVERIFY(accepts(QUrl(QStringLiteral("https://example.invalid/media?id=123"))));
    QVERIFY(!accepts(QUrl(QStringLiteral("https://example.invalid/image.png"))));
    mWall->addUrls({mUrls.first(), mUrls.first(), mUrls.first(), mUrls.first()});
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    QVERIFY(!accepts(mUrls.first()));
}

void VideoWallTest::playlistEndModes_data()
{
    QTest::addColumn<int>("mode");
    QTest::addColumn<int>("initialIndex");
    QTest::addColumn<int>("expectedIndex");
    QTest::addColumn<bool>("continuesPlaying");
    QTest::newRow("no-repeat-advances") << int(VideoPane::NoRepeat) << 0 << 1 << true;
    QTest::newRow("no-repeat-stops-at-end") << int(VideoPane::NoRepeat) << 1 << 1 << false;
    QTest::newRow("repeat-one-stays-on-track") << int(VideoPane::RepeatOne) << 1 << 1 << true;
    QTest::newRow("repeat-playlist-wraps") << int(VideoPane::RepeatPlaylist) << 1 << 0 << true;
}

void VideoWallTest::playlistEndModes()
{
    QFETCH(int, mode);
    QFETCH(int, initialIndex);
    QFETCH(int, expectedIndex);
    QFETCH(bool, continuesPlaying);
    VideoPane *pane = mWall->panes().first();
    pane->setPlaylist(mUrls, initialIndex);
    pane->setRepeatMode(static_cast<VideoPane::RepeatMode>(mode));
    QTRY_COMPARE_WITH_TIMEOUT(pane->player()->playbackState(), QMediaPlayer::PlayingState, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(pane->player()->duration() > 10000 && pane->player()->isSeekable(), 10000);
    // Exercise the backend's real end-of-media path, including repeat-one,
    // rather than invoking an implementation slot or fabricating a signal.
    pane->player()->setPosition(pane->player()->duration() - 450);
    QTRY_VERIFY(pane->player()->position() > 10000);
    if (continuesPlaying) {
        QTRY_VERIFY_WITH_TIMEOUT(pane->currentIndex() == expectedIndex && pane->player()->position() < 2500
                                     && pane->player()->playbackState() == QMediaPlayer::PlayingState,
                                 10000);
        QCOMPARE(pane->url(), mUrls[expectedIndex]);
        QVERIFY(pane->playbackIntent());
    } else {
        QTRY_COMPARE_WITH_TIMEOUT(pane->player()->mediaStatus(), QMediaPlayer::EndOfMedia, 10000);
        QCOMPARE(pane->currentIndex(), expectedIndex);
        QCOMPARE(pane->player()->playbackState(), QMediaPlayer::StoppedState);
    }
    QCOMPARE(pane->playlist(), mUrls);
}

void VideoWallTest::playlistNavigationPreservesPausedIntent()
{
    VideoPane *pane = mWall->panes().first();
    pane->setPlaybackIntent(false);
    pane->setPlaylist(mUrls);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    pane->nextTrack();
    QCOMPARE(pane->currentIndex(), 1);
    QCOMPARE(pane->url(), mUrls[1]);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!pane->playbackIntent());
    pane->previousTrack();
    QCOMPARE(pane->currentIndex(), 0);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!pane->playbackIntent());
    pane->selectTrack(1);
    QCOMPARE(pane->currentIndex(), 1);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!pane->playbackIntent());
    pane->setPlaybackIntent(true);
    QTRY_VERIFY(pane->player()->position() > 150);
}

void VideoWallTest::playlistAppendPreservesCurrentPlayback()
{
    VideoPane *pane = mWall->panes().first();
    pane->setPlaybackIntent(false);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    pane->player()->setPosition(3500);
    QTRY_VERIFY(qAbs(pane->player()->position() - 3500) < 200);
    const qint64 before = pane->player()->position();
    QMediaPlayer *player = pane->player();
    QSignalSpy sources(player, &QMediaPlayer::sourceChanged);
    QSignalSpy positions(player, &QMediaPlayer::positionChanged);
    pane->appendUrls({mUrls[1], mUrls[0]});
    QCOMPARE(pane->playlist(), (QList<QUrl>{mUrls[0], mUrls[1], mUrls[0]}));
    QCOMPARE(pane->currentIndex(), 0);
    QCOMPARE(pane->player(), player);
    QCOMPARE(player->source(), mUrls[0]);
    QCOMPARE(player->position(), before);
    QCOMPARE(sources.count(), 0);
    QCOMPARE(positions.count(), 0);
    QCOMPARE(player->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!pane->playbackIntent());
}

void VideoWallTest::playlistDropsGroupAndAppendAtPaneLimit()
{
    const auto drop = [](QWidget *target, const QList<QUrl> &urls) {
        QMimeData data;
        data.setUrls(urls);
        QDragEnterEvent enter(target->rect().center(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(target, &enter);
        if (!enter.isAccepted())
            return false;
        QDropEvent event(QPointF(target->rect().center()), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(target, &event);
        return event.isAccepted();
    };
    // Empty wall accepts the complete selection as one queue, retaining order
    // and duplicates while excluding files known not to be videos.
    mWall->clear();
    const QUrl image = QUrl::fromLocalFile(mFixtures.path() + QStringLiteral("/image.png"));
    QVERIFY(drop(mWall, {mUrls[1], image, mUrls[0], mUrls[1]}));
    QCOMPARE(mWall->paneCount(), 1);
    VideoPane *first = mWall->panes().first();
    QCOMPARE(first->playlist(), (QList<QUrl>{mUrls[1], mUrls[0], mUrls[1]}));
    first->setPlaybackIntent(false);
    QTRY_COMPARE(first->player()->playbackState(), QMediaPlayer::PausedState);
    mWall->addUrls({mUrls[0], mUrls[0], mUrls[0], mUrls[0], mUrls[0]});
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    QVERIFY(!drop(mWall, mUrls));
    const qint64 position = first->player()->position();
    const QUrl current = first->url();
    auto surface = first->findChild<QVideoWidget *>();
    QVERIFY(surface);
    QVERIFY(drop(surface, mUrls));
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    QCOMPARE(first->playlist(), (QList<QUrl>{mUrls[1], mUrls[0], mUrls[1], mUrls[0], mUrls[1]}));
    QCOMPARE(first->url(), current);
    QCOMPARE(first->player()->position(), position);
    QVERIFY(!first->playbackIntent());
}

void VideoWallTest::playlistUndoRestoresQueueAndPosition()
{
    VideoPane *pane = mWall->panes().first();
    const QList<QUrl> queue{mUrls[0], mUrls[1], mUrls[0]};
    pane->setPlaybackIntent(false);
    pane->setPlaylist(queue, 1);
    pane->setRepeatMode(VideoPane::RepeatPlaylist);
    pane->setShuffle(true);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_VERIFY(pane->player()->isSeekable());
    pane->player()->setPosition(4300);
    QTRY_VERIFY(qAbs(pane->player()->position() - 4300) < 200);
    QTest::mouseClick(pane->findChild<QToolButton *>(QStringLiteral("closePaneButton")), Qt::LeftButton);
    QCOMPARE(mWall->paneCount(), 1);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 2);
    VideoPane *restored = mWall->panes().first();
    QCOMPARE(restored->playlist(), queue);
    QCOMPARE(restored->currentIndex(), 1);
    QCOMPARE(restored->repeatMode(), VideoPane::RepeatPlaylist);
    QVERIFY(restored->shuffle());
    QCOMPARE(restored->url(), mUrls[1]);
    QVERIFY(!restored->playbackIntent());
    QTRY_COMPARE(restored->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_VERIFY(qAbs(restored->player()->position() - 4300) < 500);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), 2);
}

void VideoWallTest::playlistSessionRecoveryPreservesQueuePaused()
{
    VideoPane *pane = mWall->panes().first();
    const QList<QUrl> queue{mUrls[0], mUrls[1], mUrls[0]};
    pane->setPlaybackIntent(false);
    pane->setPlaylist(queue, 2);
    pane->setRepeatMode(VideoPane::RepeatOne);
    pane->setShuffle(true);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_VERIFY(pane->player()->isSeekable());
    pane->player()->setPosition(2800);
    QTRY_VERIFY(qAbs(pane->player()->position() - 2800) < 200);

    delete mWindow;
    mWindow = nullptr;
    mWall = nullptr;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    mWindow = new MainWindow;
    mWindow->resize(1500, 900);
    mWindow->setInitialUrl(QUrl::fromLocalFile(mFixtures.path()));
    mWall = mWindow->findChild<VideoWallPage *>();
    QVERIFY(mWall);
    mWindow->showVideoWall({});
    mWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(mWindow));
    QAction *restore = mWindow->actionCollection()->action(QStringLiteral("wall_restore_session"));
    QVERIFY(restore && restore->isEnabled());
    restore->trigger();
    QCOMPARE(mWall->paneCount(), 2);
    VideoPane *recovered = mWall->panes().first();
    QCOMPARE(recovered->playlist(), queue);
    QCOMPARE(recovered->currentIndex(), 2);
    QCOMPARE(recovered->repeatMode(), VideoPane::RepeatOne);
    QVERIFY(recovered->shuffle());
    QVERIFY(!mWall->panes()[1]->shuffle());
    QTRY_COMPARE(recovered->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_VERIFY(qAbs(recovered->player()->position() - 2800) < 500);
    QVERIFY(!recovered->playbackIntent());
    QTRY_COMPARE(mWall->panes()[1]->player()->playbackState(), QMediaPlayer::PausedState);
}

void VideoWallTest::playlistShortcutsTargetChosenSource()
{
    const auto players = mWall->panes();
    for (auto pane : players) {
        pane->setPlaybackIntent(false);
        pane->setPlaylist(mUrls);
        QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    }
    mWall->selectAudioNumber(2);
    auto firstSeek = players[0]->findChild<QSlider *>(QStringLiteral("seekSlider"));
    QVERIFY(firstSeek);
    firstSeek->setFocus();
    QTRY_VERIFY(firstSeek->hasFocus());
    const qint64 unselectedPosition = players[0]->player()->position();
    // Focus is deliberately in a different pane: global playlist shortcuts
    // act on the chosen sound source, without leaking into seek navigation.
    QTest::keyClick(firstSeek, Qt::Key_Right, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(players[1]->currentIndex(), 1);
    QCOMPARE(players[0]->currentIndex(), 0);
    QCOMPARE(players[0]->player()->position(), unselectedPosition);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    // A disabled Next at the queue boundary must not seek the focused pane.
    QTest::keyClick(firstSeek, Qt::Key_Right, Qt::ControlModifier | Qt::AltModifier);
    QTest::qWait(150);
    QCOMPARE(players[1]->currentIndex(), 1);
    QCOMPARE(players[0]->player()->position(), unselectedPosition);
    QTest::keyClick(firstSeek, Qt::Key_Left, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(players[1]->currentIndex(), 0);
    QCOMPARE(players[0]->currentIndex(), 0);
    QTest::keyClick(firstSeek, Qt::Key_R, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(players[1]->repeatMode(), VideoPane::RepeatOne);
    QCOMPARE(players[0]->repeatMode(), VideoPane::NoRepeat);
    QTest::keyClick(firstSeek, Qt::Key_R, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(players[1]->repeatMode(), VideoPane::RepeatPlaylist);
    QTest::keyClick(firstSeek, Qt::Key_R, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(players[1]->repeatMode(), VideoPane::NoRepeat);
    QTest::keyClick(firstSeek, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PlayingState);
    QCOMPARE(players[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(players[0]->player()->position(), unselectedPosition);
    QTest::keyClick(firstSeek, Qt::Key_Space, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(players[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(mWall->audioPane(), players[1]);
}

void VideoWallTest::playlistPanelEditsPreservePausedIntentAndCloseUndo()
{
    VideoPane *pane = mWall->panes().first();
    pane->setPlaybackIntent(false);
    pane->setPlaylist({mUrls[0], mUrls[1], mUrls[0]});
    pane->setRepeatMode(VideoPane::RepeatPlaylist);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    pane->showPlaylist();
    auto panel = pane->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel);
    QVERIFY(QTest::qWaitForWindowExposed(panel));
    auto tracks = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    auto activate = panel->findChild<QPushButton *>(QStringLiteral("playlistActivate"));
    auto remove = panel->findChild<QPushButton *>(QStringLiteral("playlistRemove"));
    QVERIFY(tracks && activate && remove);
    QCOMPARE(tracks->count(), 3);

    // Browsing the queue must not switch playback; activation is explicit.
    QSignalSpy sources(pane->player(), &QMediaPlayer::sourceChanged);
    QTest::mouseClick(tracks->viewport(), Qt::LeftButton, Qt::NoModifier, tracks->visualItemRect(tracks->item(1)).center());
    QCOMPARE(tracks->currentRow(), 1);
    QCOMPARE(pane->currentIndex(), 0);
    QCOMPARE(sources.count(), 0);
    QTest::mouseClick(activate, Qt::LeftButton);
    QCOMPARE(pane->currentIndex(), 1);
    QCOMPARE(pane->url(), mUrls[1]);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!pane->playbackIntent());
    QVERIFY(panel->isVisible());

    tracks->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
    QTest::mouseClick(remove, Qt::LeftButton);
    QCOMPARE(pane->playlist(), (QList<QUrl>{mUrls[0], mUrls[0]}));
    QCOMPARE(pane->currentIndex(), 1);
    QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!pane->playbackIntent());

    pane->player()->setPosition(2400);
    QTRY_VERIFY(qAbs(pane->player()->position() - 2400) < 200);
    const qint64 position = pane->player()->position();
    // Removing an earlier duplicate must retain the actual current visit.
    tracks->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    QTest::mouseClick(remove, Qt::LeftButton);
    QCOMPARE(pane->playlist(), (QList<QUrl>{mUrls[0]}));
    QCOMPARE(pane->currentIndex(), 0);
    QCOMPARE(pane->player()->position(), position);
    QVERIFY(!pane->playbackIntent());
    tracks->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
    QTest::mouseClick(remove, Qt::LeftButton);
    QCOMPARE(mWall->paneCount(), 1);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 2);
    auto restored = mWall->panes().first();
    QCOMPARE(restored->playlist(), (QList<QUrl>{mUrls[0]}));
    QCOMPARE(restored->repeatMode(), VideoPane::RepeatPlaylist);
    QTRY_COMPARE(restored->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_VERIFY(qAbs(restored->player()->position() - position) < 500);
}

void VideoWallTest::largePlaylistPanelStaysBoundedAndSearchable()
{
    VideoPane *pane = mWall->panes().first();
    pane->setPlaybackIntent(false);
    QList<QUrl> queue;
    for (int index = 0; index < 120; ++index) {
        const QString filename = QStringLiteral("queue-%1-%2-a-very-long-descriptive-video-filename-that-must-not-force-the-panel-beyond-the-screen.mp4")
                                     .arg(index, 3, 10, QLatin1Char('0'))
                                     .arg(index % 10 == 0 ? QStringLiteral("needle") : QStringLiteral("ordinary"));
        const QString path = mFixtures.filePath(filename);
        QVERIFY(QFile::link(mUrls[index % mUrls.size()].toLocalFile(), path));
        queue.append(QUrl::fromLocalFile(path));
    }
    pane->setPlaylist(queue, 73);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    pane->showPlaylist();
    auto panel = pane->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel);
    QVERIFY(QTest::qWaitForWindowExposed(panel));
    auto filter = panel->findChild<QLineEdit *>(QStringLiteral("playlistFilter"));
    auto tracks = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    auto locate = panel->findChild<QPushButton *>(QStringLiteral("playlistLocateCurrent"));
    auto activate = panel->findChild<QPushButton *>(QStringLiteral("playlistActivate"));
    auto remove = panel->findChild<QPushButton *>(QStringLiteral("playlistRemove"));
    auto next = panel->findChild<QToolButton *>(QStringLiteral("playlistNext"));
    auto previous = panel->findChild<QToolButton *>(QStringLiteral("playlistPrevious"));
    auto loop = panel->findChild<QToolButton *>(QStringLiteral("playlistLoop"));
    auto repeat = panel->findChild<QToolButton *>(QStringLiteral("playlistRepeat"));
    auto shuffle = panel->findChild<QToolButton *>(QStringLiteral("playlistShuffle"));
    QVERIFY(filter && tracks && locate && activate && remove && next && previous && loop && repeat && shuffle);
    QVERIFY(!panel->isModal());
    QCOMPARE(tracks->count(), 120);
    const QSize available = panel->screen()->availableGeometry().size();
    QVERIFY(panel->width() <= available.width());
    QVERIFY(panel->height() <= available.height());
    QVERIFY(panel->height() <= 700);
    QVERIFY(panel->width() <= 800);
    QTRY_VERIFY(tracks->verticalScrollBar()->maximum() > 0);
    QCOMPARE(tracks->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff);
    const QSize initialSize = panel->size();
    const auto visibleCount = [tracks] {
        int count = 0;
        for (int row = 0; row < tracks->count(); ++row)
            count += !tracks->item(row)->isHidden();
        return count;
    };
    filter->setText(QStringLiteral("needle"));
    QTRY_COMPARE(visibleCount(), 12);
    QCOMPARE(tracks->verticalScrollBar()->value(), 0);
    QCOMPARE(pane->currentIndex(), 73);
    filter->setText(QStringLiteral("no-matching-video-in-this-queue"));
    QTRY_COMPARE(visibleCount(), 0);
    QVERIFY(!activate->isEnabled());
    QVERIFY(!remove->isEnabled());
    QTest::mouseClick(locate, Qt::LeftButton);
    QCOMPARE(filter->text(), QString());
    QCOMPARE(visibleCount(), 120);
    QVERIFY(tracks->currentItem());
    QCOMPARE(tracks->currentItem()->data(Qt::UserRole).toInt(), 73);
    QTRY_VERIFY(tracks->viewport()->rect().intersects(tracks->visualItemRect(tracks->currentItem())));

    tracks->verticalScrollBar()->setValue(tracks->verticalScrollBar()->maximum());
    const int browsingPosition = tracks->verticalScrollBar()->value();
    pane->setRepeatMode(VideoPane::RepeatOne);
    QTRY_COMPARE(tracks->verticalScrollBar()->value(), browsingPosition);
    pane->setRepeatMode(VideoPane::NoRepeat);
    QTRY_COMPARE(tracks->verticalScrollBar()->value(), browsingPosition);

    // Live queue updates must not close the panel, discard a search or grow it.
    filter->setText(QStringLiteral("needle"));
    pane->appendUrls({queue.first()});
    QCOMPARE(tracks->count(), 121);
    QCOMPARE(filter->text(), QStringLiteral("needle"));
    QCOMPARE(visibleCount(), 13);
    QTest::mouseClick(next, Qt::LeftButton);
    QCOMPARE(pane->currentIndex(), 74);
    QVERIFY(panel->isVisible());
    QCOMPARE(filter->text(), QStringLiteral("needle"));
    QCOMPARE(panel->size(), initialSize);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QTest::mouseClick(previous, Qt::LeftButton);
    QCOMPARE(pane->currentIndex(), 73);
    // Loop and repeat exclude each other; shuffle combines with either.
    QTest::mouseClick(repeat, Qt::LeftButton);
    QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
    QVERIFY(repeat->isChecked() && !loop->isChecked());
    QTest::mouseClick(shuffle, Qt::LeftButton);
    QVERIFY(pane->shuffle() && shuffle->isChecked());
    QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
    QCOMPARE(pane->currentIndex(), 73);
    pane->setRepeatMode(VideoPane::RepeatOne);
    QVERIFY(loop->isChecked() && !repeat->isChecked() && shuffle->isChecked());
    QTest::mouseClick(loop, Qt::LeftButton);
    QCOMPARE(pane->repeatMode(), VideoPane::NoRepeat);
    QTest::mouseClick(shuffle, Qt::LeftButton);
    QVERIFY(!pane->shuffle() && !shuffle->isChecked());
    QCOMPARE(filter->text(), QStringLiteral("needle"));

    pane->showPlaylist();
    QCOMPARE(pane->findChildren<QDialog *>(QStringLiteral("panePlaylistPanel")).count(), 1);
    QCOMPARE(pane->findChild<QDialog *>(QStringLiteral("panePlaylistPanel")), panel);
    QTest::mouseClick(locate, Qt::LeftButton);
    tracks->setCurrentRow(119, QItemSelectionModel::ClearAndSelect);
    tracks->scrollToItem(tracks->currentItem());
    tracks->setFocus();
    QTest::keyClick(tracks, Qt::Key_Return);
    QCOMPARE(pane->currentIndex(), 119);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(!pane->playbackIntent());
    QVERIFY(panel->isVisible());

    // Filtered multiselection removes the intended original rows, not shifted
    // indices, and leaves the current video untouched.
    filter->setText(QStringLiteral("needle"));
    tracks->clearSelection();
    tracks->item(0)->setSelected(true);
    tracks->item(10)->setSelected(true);
    const QUrl current = pane->url();
    QTest::mouseClick(remove, Qt::LeftButton);
    QList<QUrl> expected = queue;
    expected.append(queue.first());
    expected.removeAt(10);
    expected.removeAt(0);
    QCOMPARE(pane->playlist(), expected);
    QCOMPARE(pane->currentIndex(), 117);
    QCOMPARE(pane->url(), current);
    QCOMPARE(filter->text(), QStringLiteral("needle"));
    QCOMPARE(visibleCount(), 11);
    QVERIFY(!pane->playbackIntent());
    tracks->setFocus();
    QTest::keyClick(tracks, Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(filter->hasFocus());
    QPointer<QDialog> closingPanel(panel);
    QTest::keyClick(filter, Qt::Key_Escape);
    QTRY_VERIFY(!closingPanel || !closingPanel->isVisible());
    QVERIFY(mWall->isVisible());
}

void VideoWallTest::shuffleVisitsEveryVideoOncePerRound()
{
    VideoPane *pane = mWall->panes().first();
    pane->setPlaybackIntent(false);
    QList<QUrl> queue;
    for (int index = 0; index < 8; ++index)
        queue.append(mUrls[index % 2]);
    pane->setPlaylist(queue, 3);
    pane->setShuffle(true);
    // Turning shuffle on keeps the playing video and starts the round with it.
    QCOMPARE(pane->currentIndex(), 3);
    QVERIFY(!pane->canGoPrevious());
    QList<int> visited{pane->currentIndex()};
    while (pane->canGoNext()) {
        pane->nextTrack();
        visited.append(pane->currentIndex());
        QVERIFY(visited.size() <= queue.size());
    }
    QCOMPARE(visited.size(), queue.size());
    QCOMPARE(QSet<int>(visited.cbegin(), visited.cend()).size(), queue.size());
    QVERIFY(!pane->playbackIntent());
    // Previous retraces the shuffled order rather than the list order.
    pane->previousTrack();
    QCOMPARE(pane->currentIndex(), visited.at(visited.size() - 2));
    pane->nextTrack();
    QCOMPARE(pane->currentIndex(), visited.last());

    // Videos queued mid-round are still to come, and repeat deals a new round.
    pane->selectTrack(visited.first());
    pane->appendUrls({mUrls[0]});
    QCOMPARE(pane->playlist().size(), 9);
    int remaining = 0;
    QSet<int> rest;
    while (pane->canGoNext()) {
        pane->nextTrack();
        rest.insert(pane->currentIndex());
        QVERIFY(++remaining <= 9);
    }
    QCOMPARE(remaining, 8);
    QVERIFY(rest.contains(8));
    pane->setRepeatMode(VideoPane::RepeatPlaylist);
    const int last = pane->currentIndex();
    QVERIFY(pane->canGoNext());
    pane->nextTrack();
    QVERIFY(pane->currentIndex() != last);

    pane->setShuffle(false);
    pane->selectTrack(4);
    pane->nextTrack();
    QCOMPARE(pane->currentIndex(), 5);
    QCOMPARE(pane->playlist().size(), 9);
}

void VideoWallTest::paneButtonsAndKeysToggleLoopRepeatShuffle()
{
    const auto players = mWall->panes();
    VideoPane *pane = players[0];
    auto loop = pane->findChild<QToolButton *>(QStringLiteral("loopButton"));
    auto repeat = pane->findChild<QToolButton *>(QStringLiteral("repeatButton"));
    auto shuffle = pane->findChild<QToolButton *>(QStringLiteral("shuffleButton"));
    QVERIFY(loop && repeat && shuffle);
    // All three are on every pane, single video or playlist.
    for (auto button : {loop, repeat, shuffle}) {
        QVERIFY(button->isVisible());
        QVERIFY(button->isCheckable() && !button->isChecked());
        QVERIFY(!button->icon().isNull() || !button->text().isEmpty());
        QVERIFY(!button->toolTip().isEmpty());
    }
    QTest::mouseClick(loop, Qt::LeftButton);
    QCOMPARE(pane->repeatMode(), VideoPane::RepeatOne);
    QVERIFY(loop->isChecked() && !repeat->isChecked());
    QTest::mouseClick(repeat, Qt::LeftButton);
    QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
    QVERIFY(!loop->isChecked() && repeat->isChecked());
    QTest::mouseClick(shuffle, Qt::LeftButton);
    QVERIFY(pane->shuffle() && shuffle->isChecked());
    QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
    QTest::mouseClick(repeat, Qt::LeftButton);
    QCOMPARE(pane->repeatMode(), VideoPane::NoRepeat);
    QVERIFY(pane->shuffle());
    QTest::mouseClick(shuffle, Qt::LeftButton);
    QVERIFY(!pane->shuffle());
    QCOMPARE(players[1]->repeatMode(), VideoPane::NoRepeat);
    QVERIFY(!players[1]->shuffle());

    // The same switches as plain keys on the focused video.
    auto video = players[1]->findChild<QVideoWidget *>();
    video->setFocus();
    QTRY_VERIFY(video->hasFocus());
    QTest::keyClick(video, Qt::Key_L);
    QCOMPARE(players[1]->repeatMode(), VideoPane::RepeatOne);
    QTest::keyClick(video, Qt::Key_R);
    QCOMPARE(players[1]->repeatMode(), VideoPane::RepeatPlaylist);
    QTest::keyClick(video, Qt::Key_S);
    QVERIFY(players[1]->shuffle());
    QTest::keyClick(video, Qt::Key_S);
    QTest::keyClick(video, Qt::Key_R);
    QVERIFY(!players[1]->shuffle());
    QCOMPARE(players[1]->repeatMode(), VideoPane::NoRepeat);
    QCOMPARE(pane->repeatMode(), VideoPane::NoRepeat);
    QTest::keyClick(video, Qt::Key_Space);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(pane->player()->playbackState(), QMediaPlayer::PlayingState);

    // The wall-wide chord shuffles the chosen sound source.
    mWall->selectAudioNumber(1);
    QAction *shuffleSource = mWindow->actionCollection()->action(QStringLiteral("wall_playlist_shuffle"));
    QVERIFY(shuffleSource && shuffleSource->isEnabled());
    QCOMPARE(shuffleSource->shortcut(), QKeySequence(QStringLiteral("Ctrl+Alt+S")));
    shuffleSource->trigger();
    QVERIFY(pane->shuffle());
    QVERIFY(!players[1]->shuffle());
}

void VideoWallTest::playlistReorderAndInsertKeepCurrentVideo()
{
    VideoPane *pane = mWall->panes().first();
    pane->setPlaybackIntent(false);
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    pane->setPlaylist({a, b, c}, 1);
    QTRY_COMPARE(pane->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_VERIFY(pane->player()->isSeekable());
    pane->player()->setPosition(3000);
    QTRY_VERIFY(qAbs(pane->player()->position() - 3000) < 200);
    const qint64 position = pane->player()->position();
    QSignalSpy sources(pane->player(), &QMediaPlayer::sourceChanged);

    pane->reorderPlaylist({2, 0, 1});
    QCOMPARE(pane->playlist(), (QList<QUrl>{c, a, b}));
    QCOMPARE(pane->currentIndex(), 2);
    QCOMPARE(pane->url(), b);
    pane->reorderPlaylist({0, 0, 1});
    QCOMPARE(pane->playlist(), (QList<QUrl>{c, a, b}));
    pane->insertUrls(0, {a});
    QCOMPARE(pane->playlist(), (QList<QUrl>{a, c, a, b}));
    QCOMPARE(pane->currentIndex(), 3);
    QCOMPARE(sources.count(), 0);
    QCOMPARE(pane->player()->position(), position);

    pane->showPlaylist();
    auto panel = pane->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    auto tracks = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    auto up = panel->findChild<QToolButton *>(QStringLiteral("playlistMoveUp"));
    auto down = panel->findChild<QToolButton *>(QStringLiteral("playlistMoveDown"));
    auto filter = panel->findChild<QLineEdit *>(QStringLiteral("playlistFilter"));
    QVERIFY(tracks && up && down && filter);
    QCOMPARE(tracks->dragDropMode(), QAbstractItemView::InternalMove);
    // The playing video is last: it can only move up.
    QCOMPARE(tracks->currentRow(), 3);
    QVERIFY(up->isEnabled() && !down->isEnabled());
    QTest::mouseClick(up, Qt::LeftButton);
    QCOMPARE(pane->playlist(), (QList<QUrl>{a, c, b, a}));
    QCOMPARE(pane->currentIndex(), 2);
    QCOMPARE(tracks->selectedItems().size(), 1);
    QCOMPARE(tracks->selectedItems().first()->data(Qt::UserRole).toInt(), 2);
    tracks->setFocus();
    QTest::keyClick(tracks, Qt::Key_Down, Qt::AltModifier);
    QCOMPARE(pane->playlist(), (QList<QUrl>{a, c, a, b}));
    QCOMPARE(pane->currentIndex(), 3);
    // A filtered view has no defined neighbours to swap with.
    filter->setText(QStringLiteral("feed"));
    tracks->item(0)->setSelected(true);
    QVERIFY(!up->isEnabled() && !down->isEnabled());
    filter->clear();
    tracks->clearSelection();
    tracks->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
    tracks->setFocus();
    QTest::keyClick(tracks, Qt::Key_Delete);
    QTRY_COMPARE(pane->playlist(), (QList<QUrl>{a, a, b}));
    QCOMPARE(pane->currentIndex(), 2);
    QCOMPARE(sources.count(), 0);
    QCOMPARE(pane->player()->position(), position);
    QVERIFY(!pane->playbackIntent());
}

void VideoWallTest::fullScreenWallHidesBrowserAndIdleControls()
{
    const auto players = mWall->panes();
    auto header = mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"));
    auto chromeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallChromeTimer"));
    auto fullScreenButton = mWindow->findChild<QToolButton *>(QStringLiteral("wallFullScreenButton"));
    QVERIFY(header && chromeTimer && fullScreenButton && fullScreenButton->isVisible());
    const auto bar = [](VideoPane *pane) {
        return pane->findChild<QWidget *>(QStringLiteral("paneControlBar"));
    };
    QVERIFY(mWall->browserVisible());
    QVERIFY(!mWall->isImmersive());
    // Windowed, the controls stay put.
    QTest::qWait(300);
    QVERIFY(bar(players[0])->isVisible());

    chromeTimer->setInterval(150);
    QTest::mouseClick(fullScreenButton, Qt::LeftButton);
    QTRY_VERIFY(mWindow->isFullScreen());
    QVERIFY(mWall->isImmersive());
    QVERIFY(!mWall->browserVisible());
    QTRY_VERIFY(mWall->chromeHidden());
    QVERIFY(!header->isVisible());
    for (auto pane : players) {
        QVERIFY(!bar(pane)->isVisible());
        QVERIFY(!pane->findChild<QWidget *>(QStringLiteral("paneTitleBar"))->isVisible());
        QCOMPARE(pane->player()->playbackState(), QMediaPlayer::PlayingState);
    }
    // Hidden controls give the videos the whole screen, edge to edge.
    QTRY_COMPARE(players[0]->findChild<QVideoWidget *>()->height(), players[0]->height() - 4);
    QCOMPARE(players[0]->geometry().right() + 1, players[1]->geometry().left());

    auto video = players[1]->findChild<QVideoWidget *>();
    // Window-level pointer motion, as the platform delivers it.
    QTest::mouseMove(mWindow->windowHandle(), video->mapTo(mWindow, QPoint(30, 30)));
    QTest::mouseMove(mWindow->windowHandle(), video->mapTo(mWindow, QPoint(60, 40)));
    QTRY_VERIFY(!mWall->chromeHidden());
    QVERIFY(header->isVisible());
    QVERIFY(bar(players[0])->isVisible());
    QTRY_VERIFY(mWall->chromeHidden());

    // Escape leaves fullscreen and stays on the wall with its browser back.
    QTest::keyClick(video, Qt::Key_Escape);
    QTRY_VERIFY(!mWindow->isFullScreen());
    QVERIFY(mWall->isVisible());
    QVERIFY(!mWall->isImmersive());
    QVERIFY(mWall->browserVisible());
    QVERIFY(!mWall->chromeHidden());
    QVERIFY(header->isVisible());
    QVERIFY(bar(players[0])->isVisible());
    QTest::qWait(400);
    QVERIFY(bar(players[0])->isVisible());
    QCOMPARE(mWall->panes(), players);
}

void VideoWallTest::doubleClickMaximizesPaneAndEscapeRestoresGrid()
{
    const auto players = mWall->panes();
    auto video = players[1]->findChild<QVideoWidget *>();
    auto enlarge = players[0]->findChild<QToolButton *>(QStringLiteral("enlargeButton"));
    QVERIFY(video && enlarge && enlarge->isVisible());
    // Qt Test's widget double-click omits the press that precedes a real one.
    QTest::mouseClick(video, Qt::LeftButton);
    QTest::mouseDClick(video, Qt::LeftButton);
    QVERIFY(mWall->isEnlarged());
    QCOMPARE(mWall->enlargedPaneNumber(), 2);
    QVERIFY(!players[0]->isVisible());
    QCOMPARE(mWall->audioPane(), players[1]);
    video->setFocus();
    QTRY_VERIFY(video->hasFocus());
    QTest::keyClick(video, Qt::Key_Escape);
    QTRY_VERIFY(!mWall->isEnlarged());
    QVERIFY(mWall->isVisible());
    QVERIFY(players[0]->isVisible());
    QTest::mouseClick(enlarge, Qt::LeftButton);
    QCOMPARE(mWall->enlargedPaneNumber(), 1);
    QTest::mouseClick(enlarge, Qt::LeftButton);
    QVERIFY(!mWall->isEnlarged());
    QTest::keyClick(video, Qt::Key_F);
    QCOMPARE(mWall->enlargedPaneNumber(), 2);
    mWall->restoreGrid();
}

void VideoWallTest::playingOnePaneLeavesPausedWallWaiting()
{
    const auto players = mWall->panes();
    QAction *pause = mWindow->actionCollection()->action(QStringLiteral("wall_pause_all"));
    pause->trigger();
    QTRY_COMPARE(players[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    auto play = players[0]->findChild<QToolButton *>(QStringLiteral("playPauseButton"));
    QCOMPARE(play->text(), QStringLiteral("Play"));
    QTest::mouseClick(play, Qt::LeftButton);
    QTRY_COMPARE(players[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    QCOMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(pause->text(), QStringLiteral("Resume wall"));
    pause->trigger();
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PlayingState);
    QCOMPARE(players[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    QCOMPARE(pause->text(), QStringLiteral("Pause all"));
}

void VideoWallTest::secondEscapeLeavesTheWall()
{
    const auto players = mWall->panes();
    auto status = mWindow->findChild<QWidget *>(QStringLiteral("wallStatus"));
    auto escapeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallEscapeTimer"));
    auto video = players[0]->findChild<QVideoWidget *>();
    QVERIFY(status && escapeTimer && video);
    const QString hint = QStringLiteral("Press Esc again to return to browsing");
    escapeTimer->setInterval(200);
    video->setFocus();
    QTRY_VERIFY(video->hasFocus());

    // One Escape asks; left alone, the question goes away.
    QTest::keyClick(video, Qt::Key_Escape);
    QVERIFY(mWall->isVisible());
    QCOMPARE(status->property("text").toString(), hint);
    QCOMPARE(players[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    QTRY_VERIFY(status->property("text").toString() != hint);
    QTest::keyClick(video, Qt::Key_Escape);
    QVERIFY(mWall->isVisible());
    QCOMPARE(status->property("text").toString(), hint);

    // A second Escape while it shows returns to Browse.
    QTest::keyClick(video, Qt::Key_Escape);
    QTRY_VERIFY(!mWall->isVisible());
    QVERIFY(mWindow->findChild<BrowseMainPage *>()->isVisible());
    QCOMPARE(mWall->panes(), players);
}

void VideoWallTest::newSingleVideoPanesLoopByDefault()
{
    // A fresh configuration loops; init() switched it off for the other cases.
    QVERIFY(KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("VideoWall")).readEntry("LoopNewVideos", true) == false);
    auto loopNew = mWall->findChild<QAction *>(QStringLiteral("wallLoopNewVideosAction"));
    QVERIFY(loopNew && loopNew->isCheckable() && !loopNew->isChecked());
    QCOMPARE(mWall->panes().first()->repeatMode(), VideoPane::NoRepeat);
    loopNew->setChecked(true);
    QVERIFY(KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("VideoWall")).readEntry("LoopNewVideos", false));
    mWall->addUrls({mUrls[0]});
    VideoPane *looping = mWall->panes().last();
    looping->audioOutput()->setVolume(0);
    QCOMPARE(looping->repeatMode(), VideoPane::RepeatOne);
    QVERIFY(looping->findChild<QToolButton *>(QStringLiteral("loopButton"))->isChecked());
    // Existing panes keep what they had; playlists still play through once.
    QCOMPARE(mWall->panes().first()->repeatMode(), VideoPane::NoRepeat);
    mWall->addPlaylist(mUrls);
    QCOMPARE(mWall->panes().last()->repeatMode(), VideoPane::NoRepeat);
    mWall->panes().last()->audioOutput()->setVolume(0);
    // Queueing behind a looping video turns the loop into a repeating list.
    QSignalSpy sources(looping->player(), &QMediaPlayer::sourceChanged);
    looping->appendUrls({mUrls[1]});
    QCOMPARE(looping->repeatMode(), VideoPane::RepeatPlaylist);
    QVERIFY(looping->canGoNext());
    QCOMPARE(sources.count(), 0);
    loopNew->setChecked(false);
    mWall->addUrls({mUrls[1]});
    QCOMPARE(mWall->panes().last()->repeatMode(), VideoPane::NoRepeat);
}

void VideoWallTest::keysLeaveFullScreenControlsHidden()
{
    mWall->panes()[0]->setPlaylist({mUrls[0], mUrls[1]}, 0);
    auto chromeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallChromeTimer"));
    auto fullScreenButton = mWindow->findChild<QToolButton *>(QStringLiteral("wallFullScreenButton"));
    chromeTimer->setInterval(150);
    // The pointer rests on the wall, where layout changes move videos under it.
    auto resting = mWall->panes()[1]->findChild<QVideoWidget *>();
    QCursor::setPos(resting->mapToGlobal(resting->rect().center()));
    QTRY_COMPARE(QCursor::pos(), resting->mapToGlobal(resting->rect().center()));
    QTest::mouseClick(fullScreenButton, Qt::LeftButton);
    QTRY_VERIFY(mWindow->isFullScreen());
    QTRY_VERIFY(mWall->chromeHidden());
    QCOMPARE(revealedChrome(true), QString());

    pressKeysOnHiddenWall(true);
    if (QTest::currentTestFailed())
        return;
    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshotDir.isEmpty()) {
        QVERIFY(QDir().mkpath(screenshotDir));
        QTest::qWait(300);
        QVERIFY(mWindow->screen()->grabWindow(mWindow->winId()).save(screenshotDir + QStringLiteral("/video-wall-fullscreen-after-keys.png")));
    }

    // The pointer still brings everything back.
    auto video = mWall->panes()[1]->findChild<QVideoWidget *>();
    QTest::mouseMove(mWindow->windowHandle(), video->mapTo(mWindow, QPoint(30, 30)));
    QTest::mouseMove(mWindow->windowHandle(), video->mapTo(mWindow, QPoint(60, 40)));
    QTRY_VERIFY(!mWall->chromeHidden());
    QVERIFY(mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"))->isVisible());
    for (auto pane : mWall->panes())
        QVERIFY(pane->findChild<QWidget *>(QStringLiteral("paneControlBar"))->isVisible());
    QVERIFY(mWall->findChild<QWidget *>(QStringLiteral("videoWallBackground"))->cursor().shape() != Qt::BlankCursor);
}

void VideoWallTest::keysLeaveWindowedAutoHiddenControlsHidden()
{
    mWall->panes()[0]->setPlaylist({mUrls[0], mUrls[1]}, 0);
    auto chromeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallChromeTimer"));
    auto autoHide = mWall->findChild<QAction *>(QStringLiteral("wallAutoHideAction"));
    QVERIFY(chromeTimer && autoHide);
    chromeTimer->setInterval(150);
    autoHide->setChecked(true);
    QTRY_VERIFY(mWall->chromeHidden());
    QVERIFY(!mWall->isImmersive());
    // Windowed, the header and the pointer stay.
    QVERIFY(mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"))->isVisible());
    QCOMPARE(revealedChrome(false), QString());

    pressKeysOnHiddenWall(false);
    if (QTest::currentTestFailed())
        return;

    auto video = mWall->panes()[1]->findChild<QVideoWidget *>();
    QTest::mouseMove(mWindow->windowHandle(), video->mapTo(mWindow, QPoint(30, 30)));
    QTest::mouseMove(mWindow->windowHandle(), video->mapTo(mWindow, QPoint(60, 40)));
    QTRY_VERIFY(!mWall->chromeHidden());
    for (auto pane : mWall->panes())
        QVERIFY(pane->findChild<QWidget *>(QStringLiteral("paneControlBar"))->isVisible());
    autoHide->setChecked(false);
}

void VideoWallTest::tabRevealsHiddenControls()
{
    auto chromeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallChromeTimer"));
    auto fullScreenButton = mWindow->findChild<QToolButton *>(QStringLiteral("wallFullScreenButton"));
    chromeTimer->setInterval(150);
    QTest::mouseClick(fullScreenButton, Qt::LeftButton);
    QTRY_VERIFY(mWindow->isFullScreen());
    QTRY_VERIFY(mWall->chromeHidden());
    chromeTimer->setInterval(60000);
    auto video = mWall->panes()[0]->findChild<QVideoWidget *>();
    video->setFocus();
    QTRY_VERIFY(video->hasFocus());
    // Plain Tab picks the next pane; Ctrl+Tab moves focus onto the
    // controls, which needs them on screen; focus lands on one.
    QTest::keyClick(video, Qt::Key_Tab, Qt::ControlModifier);
    QVERIFY(!mWall->chromeHidden());
    QVERIFY(mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"))->isVisible());
    QWidget *focus = QApplication::focusWidget();
    QVERIFY(focus && focus != video && focus->isVisible());
    // Keys typed into a visible control keep the controls up.
    chromeTimer->setInterval(150);
    chromeTimer->start();
    for (int i = 0; i < 10; ++i) {
        QTest::qWait(80);
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Shift);
    }
    QVERIFY(!mWall->chromeHidden());
    QTRY_VERIFY(mWall->chromeHidden());
}

void VideoWallTest::shortcutHelpTogglesByKeyAndMenuAndPersists()
{
    QWidget *help = shortcutHelp();
    QAction *toggle = mWindow->actionCollection()->action(QStringLiteral("wall_shortcut_help"));
    QVERIFY(help && toggle);
    QVERIFY(toggle->isCheckable() && !toggle->isChecked());
    QVERIFY(!help->isVisible());
    // Configurable in Configure Keyboard Shortcuts, `?` by default.
    QCOMPARE(mWindow->actionCollection()->defaultShortcut(toggle), QKeySequence(Qt::Key_Question));
    QCOMPARE(toggle->shortcut(), QKeySequence(QStringLiteral("?")));

    // `?` on a focused pane, as Shift+/ arrives from the keyboard.
    auto video = mWall->panes().first()->findChild<QVideoWidget *>();
    video->setFocus();
    QTRY_VERIFY(video->hasFocus());
    sendNativeKey(mWindow->windowHandle(), Qt::Key_Question, Qt::ShiftModifier, UsSlashScanCode, XQuestionKeySym, XShiftMask, QStringLiteral("?"));
    QTRY_VERIFY(help->isVisible());
    QVERIFY(toggle->isChecked());
    QVERIFY(video->hasFocus());
    // And as a plain `?` key event.
    QTest::keyClick(video, Qt::Key_Question);
    QTRY_VERIFY(!help->isVisible());
    QVERIFY(!toggle->isChecked());

    // A German layout gives `?` as Shift+ß on keycode 20, which is `-` on US.
    QProcess layout;
    layout.start(QStringLiteral("setxkbmap"), {QStringLiteral("de")});
    if (layout.waitForFinished(5000) && layout.exitCode() == 0) {
        QTest::qWait(300);
        sendNativeKey(mWindow->windowHandle(), Qt::Key_Question, Qt::ShiftModifier, 20, XQuestionKeySym, XShiftMask, QStringLiteral("?"));
        const bool germanShown = QTest::qWaitFor([help] {
            return help->isVisible();
        });
        QProcess::execute(QStringLiteral("setxkbmap"), {QStringLiteral("us")});
        QTest::qWait(300);
        QVERIFY2(germanShown, "Shift+ß on a German layout should toggle the reference");
        QTest::keyClick(video, Qt::Key_Question);
        QTRY_VERIFY(!help->isVisible());
    } else {
        qWarning("setxkbmap unavailable; German layout not checked");
    }

    // The More menu carries the same switch.
    auto menuButton = mWindow->findChild<QToolButton *>(QStringLiteral("wallMenuButton"));
    QVERIFY(menuButton && menuButton->menu());
    QVERIFY(menuButton->menu()->actions().contains(toggle));
    toggle->trigger();
    QTRY_VERIFY(help->isVisible());
    QVERIFY(KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("VideoWall")).readEntry("ShowShortcutHelp", false));

    // It stays up until switched off, also across a restart.
    QTest::qWait(500);
    QVERIFY(help->isVisible());
    delete mWindow;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    mWindow = new MainWindow;
    mWindow->resize(1500, 900);
    mWindow->setInitialUrl(QUrl::fromLocalFile(mFixtures.path()));
    mWall = mWindow->findChild<VideoWallPage *>();
    QVERIFY(mWall);
    mWindow->showVideoWall(mUrls);
    mWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(mWindow));
    QTRY_VERIFY(shortcutHelp()->isVisible());
    toggle = mWindow->actionCollection()->action(QStringLiteral("wall_shortcut_help"));
    QVERIFY(toggle->isChecked());
    toggle->trigger();
    QVERIFY(!shortcutHelp()->isVisible());
    QVERIFY(!KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("VideoWall")).readEntry("ShowShortcutHelp", true));
}

void VideoWallTest::shortcutHelpListsTheLiveShortcuts()
{
    QAction *toggle = mWindow->actionCollection()->action(QStringLiteral("wall_shortcut_help"));
    toggle->trigger();
    QTRY_VERIFY(shortcutHelp()->isVisible());
    QStringList lines = shortcutHelpLines();
    // Both groups, the fixed pane keys from the table that handles them.
    QVERIFY(lines.contains(QStringLiteral("Focused pane")));
    QVERIFY(lines.contains(QStringLiteral("Wall")));
    for (const auto &row : VideoPane::keyReference())
        QVERIFY2(lines.contains(row.keys + QLatin1Char('\t') + row.action), qPrintable(row.keys));
    QVERIFY(lines.contains(QStringLiteral("Space / K\tPlay or pause")));
    QVERIFY(lines.contains(QStringLiteral("Esc\tLeave fullscreen, then the maximized pane; twice: browse")));
    // Wall commands with their current keys, the reference's own key too.
    QVERIFY(lines.contains(QStringLiteral("Ctrl+Alt+M\tMute wall")));
    QVERIFY(lines.contains(QStringLiteral("?\tShow keyboard shortcuts")));
    QVERIFY(lines.contains(QStringLiteral("Alt+1 … Alt+6\tChoose sound from pane 1–6")));
    QVERIFY(shortcutHelp()->findChild<QWidget *>(QStringLiteral("wallShortcutHelpSurface")));
    // Commands without a shortcut are left out.
    for (const QString &name : {QStringLiteral("wall_clear"), QStringLiteral("wall_videos_only"), QStringLiteral("wall_restore_session")}) {
        QAction *action = mWindow->actionCollection()->action(name);
        QVERIFY(action && action->shortcut().isEmpty());
        const QString text = KLocalizedString::removeAcceleratorMarker(action->text());
        for (const QString &line : std::as_const(lines))
            QVERIFY2(!line.endsWith(QLatin1Char('\t') + text), qPrintable(line));
    }

    // A shortcut changed in the shortcuts dialog shows its new key.
    QAction *pause = mWindow->actionCollection()->action(QStringLiteral("wall_pause_all"));
    const QString pauseText = KLocalizedString::removeAcceleratorMarker(pause->text());
    QVERIFY(lines.contains(QStringLiteral("Ctrl+Alt+P\t") + pauseText));
    pause->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+Y")));
    QTRY_VERIFY(shortcutHelpLines().contains(QStringLiteral("Ctrl+Alt+Y\t") + pauseText));
    QVERIFY(!shortcutHelpLines().contains(QStringLiteral("Ctrl+Alt+P\t") + pauseText));
    // Removing one takes the line away.
    QAction *mute = mWindow->actionCollection()->action(QStringLiteral("wall_mute"));
    mute->setShortcut(QKeySequence());
    QTRY_VERIFY(!shortcutHelpLines().contains(QStringLiteral("Ctrl+Alt+M\tMute wall")));
    // A broken series is listed key by key.
    mWindow->actionCollection()->action(QStringLiteral("wall_source_3"))->setShortcut(QKeySequence(QStringLiteral("Ctrl+3")));
    QTRY_VERIFY(shortcutHelpLines().contains(QStringLiteral("Ctrl+3\tChoose sound from pane 3")));
    QVERIFY(shortcutHelpLines().contains(QStringLiteral("Alt+1\tChoose sound from pane 1")));
    QVERIFY(shortcutHelpLines().contains(QStringLiteral("Alt+4 … Alt+6\tChoose sound from pane 4–6")));

    // Commands that later work adds show up without touching the reference.
    QAction extra(QStringLiteral("Split folder across panes"), mWindow);
    extra.setObjectName(QStringLiteral("wall_split_folder"));
    extra.setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+J")));
    mWall->addShortcutReference(&extra);
    QTRY_VERIFY(shortcutHelpLines().contains(QStringLiteral("Ctrl+Alt+J\tSplit folder across panes")));
}

void VideoWallTest::shortcutHelpLeavesKeysAndPointerToPanes()
{
    const auto players = mWall->panes();
    auto video = players[1]->findChild<QVideoWidget *>();
    video->setFocus();
    QTRY_VERIFY(video->hasFocus());
    mWindow->actionCollection()->action(QStringLiteral("wall_shortcut_help"))->trigger();
    QWidget *help = shortcutHelp();
    QTRY_VERIFY(help->isVisible());
    // It takes no focus: plain keys keep acting on the focused pane.
    QVERIFY(video->hasFocus());
    QCOMPARE(help->focusPolicy(), Qt::NoFocus);
    QTest::keyClick(video, Qt::Key_Space);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(players[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    QTest::keyClick(video, Qt::Key_K);
    QTRY_COMPARE(players[1]->player()->playbackState(), QMediaPlayer::PlayingState);
    QVERIFY(help->isVisible());

    // It sits in the bottom-right corner of the wall, over the panes, and
    // the pointer passes through it to what lies beneath.
    const QRect helpRect(help->mapTo(mWindow, QPoint()), help->size());
    const QRect paneRect(players[1]->mapTo(mWindow, QPoint()), players[1]->size());
    const QRect wallRect(mWall->mapTo(mWindow, QPoint()), mWall->size());
    QVERIFY2(wallRect.contains(helpRect), qPrintable(QStringLiteral("%1 %2").arg(QDebug::toString(helpRect), QDebug::toString(wallRect))));
    QVERIFY(wallRect.right() - helpRect.right() < 40 && wallRect.bottom() - helpRect.bottom() < 40);
    QVERIFY(helpRect.width() < wallRect.width() * 3 / 4 && helpRect.height() < wallRect.height() * 3 / 4);
    QVERIFY(helpRect.intersects(paneRect));
    auto surface = help->findChild<QWidget *>(QStringLiteral("wallShortcutHelpSurface"));
    QVERIFY(surface && surface->windowHandle());
    QVERIFY(surface->windowHandle()->flags() & Qt::WindowTransparentForInput);
    const QPoint inside = help->mapToGlobal(help->rect().center());
    QWidget *under = QApplication::widgetAt(inside);
    QVERIFY(under && under != help && under != surface);
    QVERIFY(players[1] == under || players[1]->isAncestorOf(under));
    // Only the reference's own window is native; the panes stay as they were.
    QVERIFY(!help->internalWinId());
}

void VideoWallTest::shortcutHelpShowsOverPlayingVideo()
{
    const auto players = mWall->panes();
    auto video = players[1]->findChild<QVideoWidget *>();
    QTRY_VERIFY_WITH_TIMEOUT(video->videoSink()->videoFrame().isValid(), 10000);
    mWindow->actionCollection()->action(QStringLiteral("wall_shortcut_help"))->trigger();
    QWidget *help = shortcutHelp();
    QTRY_VERIFY(help->isVisible());
    QVERIFY(QRect(video->mapToGlobal(QPoint()), video->size()).intersects(QRect(help->mapToGlobal(QPoint()), help->size())));
    // A pane added afterwards brings its own video window; the reference
    // must still stack above it.
    mWall->addUrls({mUrls[0]});
    mWall->panes().last()->audioOutput()->setVolume(0);
    QCOMPARE(mWall->paneCount(), 3);
    QTRY_VERIFY_WITH_TIMEOUT(mWall->panes().last()->findChild<QVideoWidget *>()->videoSink()->videoFrame().isValid(), 10000);

    // What the screen shows, native video windows included, not a widget grab.
    QColor background = help->palette().color(QPalette::Window);
    background.setAlpha(255);
    const auto samples = [help] {
        const int inset = 3;
        return QList<QPoint>{QPoint(inset, help->height() / 2),
                             QPoint(help->width() / 2, help->height() - 1 - inset),
                             QPoint(help->width() - 1 - inset, help->height() - 1 - inset),
                             QPoint(inset, help->height() - 1 - inset)};
    };
    const qint64 before = mWall->panes().last()->player()->position();
    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    const auto shownOnScreen = [&] {
        const QImage screen = mWindow->screen()->grabWindow(0).toImage();
        if (!screenshotDir.isEmpty()) {
            QDir().mkpath(screenshotDir);
            screen.save(screenshotDir + QStringLiteral("/shortcut-help-windowed.png"));
        }
        const qreal ratio = screen.devicePixelRatio();
        for (const QPoint &point : samples()) {
            const QPoint global = help->mapToGlobal(point) - mWindow->screen()->geometry().topLeft();
            const QColor pixel = screen.pixelColor(qRound(global.x() * ratio), qRound(global.y() * ratio));
            if (pixel != background)
                return false;
        }
        return true;
    };
    QTRY_VERIFY_WITH_TIMEOUT(shownOnScreen(), 5000);
    // And it stays on top while the videos keep presenting frames.
    for (int round = 0; round < 3; ++round) {
        QTest::qWait(250);
        QVERIFY(shownOnScreen());
    }
    QVERIFY(mWall->panes().last()->player()->position() > before);
    QCOMPARE(players[1]->player()->playbackState(), QMediaPlayer::PlayingState);
}

void VideoWallTest::shortcutHelpLeavesFullscreenChromeHidden()
{
    auto header = mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"));
    auto chromeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallChromeTimer"));
    auto fullScreenButton = mWindow->findChild<QToolButton *>(QStringLiteral("wallFullScreenButton"));
    QAction *toggle = mWindow->actionCollection()->action(QStringLiteral("wall_shortcut_help"));
    QVERIFY(header && chromeTimer && fullScreenButton && toggle);
    chromeTimer->setInterval(150);
    QTest::mouseClick(fullScreenButton, Qt::LeftButton);
    QTRY_VERIFY(mWindow->isFullScreen());
    QTRY_VERIFY(mWall->chromeHidden());
    QVERIFY(!header->isVisible());

    // Switching the reference on is no reason to bring the controls back.
    toggle->trigger();
    QWidget *help = shortcutHelp();
    QTRY_VERIFY(help->isVisible());
    QTest::qWait(400);
    QVERIFY(mWall->chromeHidden());
    QVERIFY(!header->isVisible());
    // With the header gone, the reference sits in the window's corner (Xvfb
    // has no window manager to give a fullscreen window the whole screen).
    const QRect screen(mWindow->mapToGlobal(QPoint()), mWindow->size());
    const QRect helpRect(help->mapToGlobal(QPoint()), help->size());
    QVERIFY(screen.contains(helpRect));
    QVERIFY2(screen.right() - helpRect.right() < 40 && screen.bottom() - helpRect.bottom() < 40,
             qPrintable(QStringLiteral("%1 %2").arg(QDebug::toString(helpRect), QDebug::toString(screen))));

    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshotDir.isEmpty()) {
        QVERIFY(QDir().mkpath(screenshotDir));
        QVERIFY(mWindow->screen()->grabWindow(0).save(screenshotDir + QStringLiteral("/shortcut-help-fullscreen.png")));
    }

    // Controls that come back with the pointer leave the reference alone.
    auto video = mWall->panes()[1]->findChild<QVideoWidget *>();
    QTest::mouseMove(mWindow->windowHandle(), video->mapTo(mWindow, QPoint(30, 30)));
    QTest::mouseMove(mWindow->windowHandle(), video->mapTo(mWindow, QPoint(60, 40)));
    QTRY_VERIFY(!mWall->chromeHidden());
    QVERIFY(help->isVisible());
    QTRY_VERIFY(mWall->chromeHidden());
    QVERIFY(help->isVisible());

    // The `?` key itself, typed with focus on a pane, hides the reference and
    // leaves the controls hidden too.
    QVERIFY(QApplication::focusWidget() && mWall->isAncestorOf(QApplication::focusWidget()));
    sendNativeKey(mWindow->windowHandle(), Qt::Key_Question, Qt::ShiftModifier, UsSlashScanCode, XQuestionKeySym, XShiftMask, QStringLiteral("?"));
    QTRY_VERIFY(!help->isVisible());
    QVERIFY(!toggle->isChecked());
    QTest::qWait(300);
    QVERIFY(mWall->chromeHidden());
    QVERIFY(!header->isVisible());
}

void VideoWallTest::questionMarkStillTypesIntoTextFields()
{
    QWidget *help = shortcutHelp();
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QAction *find = mWindow->actionCollection()->action(QStringLiteral("wall_find"));
    QVERIFY(help && browser && find);
    find->trigger();
    auto editor = browser->findChild<NameFilterWidget *>()->findChild<QLineEdit *>();
    QVERIFY(editor);
    QTRY_VERIFY(editor->hasFocus());
    QTest::keyClicks(editor, QStringLiteral("a?"));
    QCOMPARE(editor->text(), QStringLiteral("a?"));
    sendNativeKey(mWindow->windowHandle(), Qt::Key_Question, Qt::ShiftModifier, UsSlashScanCode, XQuestionKeySym, XShiftMask, QStringLiteral("?"));
    QCOMPARE(editor->text(), QStringLiteral("a??"));
    QTest::qWait(100);
    QVERIFY(!help->isVisible());
    QTest::keyClick(editor, Qt::Key_Escape);

    // The playlist window's search, too.
    VideoPane *pane = mWall->panes().first();
    pane->showPlaylist();
    auto panel = pane->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel);
    QVERIFY(QTest::qWaitForWindowExposed(panel));
    auto filter = panel->findChild<QLineEdit *>(QStringLiteral("playlistFilter"));
    QVERIFY(filter);
    panel->activateWindow();
    filter->setFocus();
    QTRY_VERIFY(filter->hasFocus());
    QTest::keyClicks(filter, QStringLiteral("?"));
    QCOMPARE(filter->text(), QStringLiteral("?"));
    sendNativeKey(panel->windowHandle(), Qt::Key_Question, Qt::ShiftModifier, UsSlashScanCode, XQuestionKeySym, XShiftMask, QStringLiteral("?"));
    QCOMPARE(filter->text(), QStringLiteral("??"));
    QTest::qWait(100);
    QVERIFY(!help->isVisible());
    panel->close();
}

void VideoWallTest::wallShortcutsAreUnambiguous()
{
    // Two enabled actions on one key cancel each other out: Qt fires neither,
    // and the shortcut list would name a key that does nothing.
    QHash<QKeySequence, QString> owners;
    QStringList clashes;
    const auto actions = mWindow->actionCollection()->actions();
    for (QAction *action : actions) {
        if (!action->isEnabled())
            continue;
        for (const QKeySequence &key : action->shortcuts()) {
            if (key.isEmpty())
                continue;
            if (owners.contains(key))
                clashes << key.toString() + QStringLiteral(": ") + owners.value(key) + QStringLiteral(" / ") + action->objectName();
            else
                owners.insert(key, action->objectName());
        }
    }
    QVERIFY2(clashes.isEmpty(), qPrintable(clashes.join(QStringLiteral("; "))));

    // The find command's own key reaches it from the wall.
    QAction *find = mWindow->actionCollection()->action(QStringLiteral("wall_find"));
    QVERIFY(find && !find->shortcut().isEmpty());
    QSignalSpy found(find, &QAction::triggered);
    mWall->panes()[0]->focusVideo();
    QTRY_VERIFY(QApplication::focusWidget() && mWall->isAncestorOf(QApplication::focusWidget()));
    const QKeyCombination combination = find->shortcut()[0];
    QTest::keyClick(QApplication::focusWidget(), combination.key(), combination.keyboardModifiers());
    QTRY_COMPARE(found.count(), 1);
    QVERIFY(!mWindow->isFullScreen());

    // In a playlist window the same key searches that window's list instead.
    VideoPane *pane = mWall->panes().first();
    pane->setPlaylist({mUrls[0], mUrls[1]}, 0);
    pane->showPlaylist();
    auto panel = pane->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel);
    QVERIFY(QTest::qWaitForWindowExposed(panel));
    auto filter = panel->findChild<QLineEdit *>(QStringLiteral("playlistFilter"));
    auto tracks = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    QVERIFY(filter && tracks);
    tracks->setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), tracks);
    QTest::keyClick(tracks, combination.key(), combination.keyboardModifiers());
    QTRY_COMPARE(QApplication::focusWidget(), filter);
    QCOMPARE(found.count(), 1);
    panel->close();
}

namespace
{
QVideoWidget *videoOf(VideoPane *pane)
{
    return pane->findChild<QVideoWidget *>();
}
}

void VideoWallTest::digitsPickPaneForKeysAndSound()
{
    const auto players = mWall->panes();
    QCOMPARE(players.size(), 2);
    videoOf(players[0])->setFocus();
    QTRY_VERIFY(videoOf(players[0])->hasFocus());
    QCOMPARE(mWall->audioPane(), players[0]);

    // From a pane: one key gives the keyboard and the sound to another.
    pressOnFocus(Qt::Key_2);
    QCOMPARE(pickedPane(), players[1]);
    QVERIFY(videoOf(players[1])->hasFocus());
    QCOMPARE(audibleCount(), 1);
    QVERIFY(!players[1]->audioOutput()->isMuted());
    // The keypad's digits too.
    pressOnFocus(Qt::Key_1, Qt::KeypadModifier);
    QCOMPARE(pickedPane(), players[0]);
    // The pane keys then act on the picked pane alone.
    pressOnFocus(Qt::Key_Space);
    QTRY_COMPARE(players[0]->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(players[1]->player()->playbackState(), QMediaPlayer::PlayingState);
    pressOnFocus(Qt::Key_Space);
    QTRY_COMPARE(players[0]->player()->playbackState(), QMediaPlayer::PlayingState);

    // From the wall background and the wall page itself.
    auto background = mWall->findChild<QWidget *>(QStringLiteral("videoWallBackground"));
    background->setFocus();
    QTRY_VERIFY(background->hasFocus());
    pressOnFocus(Qt::Key_2);
    QCOMPARE(pickedPane(), players[1]);
    mWall->setFocus();
    QTRY_VERIFY(mWall->hasFocus());
    pressOnFocus(Qt::Key_1);
    QCOMPARE(pickedPane(), players[0]);
    // From a header control.
    auto pauseButton = mWindow->findChild<QToolButton *>(QStringLiteral("pauseAllButton"));
    pauseButton->setFocus();
    QTRY_VERIFY(pauseButton->hasFocus());
    pressOnFocus(Qt::Key_2);
    QCOMPARE(pickedPane(), players[1]);
    QCOMPARE(players[0]->player()->playbackState(), QMediaPlayer::PlayingState);

    // The chosen-pane chords follow the pick.
    QCOMPARE(players[1]->repeatMode(), VideoPane::NoRepeat);
    pressOnFocus(Qt::Key_R, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(players[1]->repeatMode(), VideoPane::RepeatOne);
    QCOMPARE(players[0]->repeatMode(), VideoPane::NoRepeat);
    players[1]->setRepeatMode(VideoPane::NoRepeat);
    // Alt+1 … Alt+6 still choose only the sound; the keyboard stays.
    pressOnFocus(Qt::Key_1, Qt::AltModifier);
    QCOMPARE(mWall->audioPane(), players[0]);
    QVERIFY(videoOf(players[1])->hasFocus());
}

void VideoWallTest::digitForEmptySlotChangesNothing()
{
    const auto players = mWall->panes();
    auto status = mWindow->findChild<QWidget *>(QStringLiteral("wallStatus"));
    QVERIFY(status);
    videoOf(players[1])->setFocus();
    QTRY_VERIFY(videoOf(players[1])->hasFocus());
    pressOnFocus(Qt::Key_2);
    QCOMPARE(pickedPane(), players[1]);
    for (int key : {Qt::Key_3, Qt::Key_6}) {
        pressOnFocus(key);
        QCOMPARE(pickedPane(), players[1]);
        QCOMPARE(audibleCount(), 1);
        QCOMPARE(status->property("text").toString(), QStringLiteral("There is no pane %1; the wall has 2 panes.").arg(key - Qt::Key_0));
    }
    QCOMPARE(mWall->paneCount(), 2);
    // Beyond the wall's six slots a digit is no pane key at all.
    pressOnFocus(Qt::Key_7);
    QCOMPARE(pickedPane(), players[1]);
    QVERIFY(!status->property("text").toString().contains(QStringLiteral("pane 7")));
}

void VideoWallTest::tabAndPagingKeysCyclePanes()
{
    mWall->addUrls({mUrls[0]});
    mWall->panes().last()->audioOutput()->setVolume(0);
    const auto players = mWall->panes();
    QCOMPARE(players.size(), 3);
    videoOf(players[0])->setFocus();
    QTRY_VERIFY(videoOf(players[0])->hasFocus());
    const auto step = [this, &players](int key, Qt::KeyboardModifiers modifiers, int expected) {
        pressOnFocus(key, modifiers);
        QVERIFY2(pickedPane() == players[expected],
                 qPrintable(QStringLiteral("%1 picked %2, not pane %3")
                                .arg(QKeySequence(QKeyCombination(modifiers, Qt::Key(key))).toString())
                                .arg(players.indexOf(mWall->audioPane()) + 1)
                                .arg(expected + 1)));
    };
    // Forward, wrapping around after the last pane.
    step(Qt::Key_Tab, Qt::NoModifier, 1);
    step(Qt::Key_Tab, Qt::NoModifier, 2);
    step(Qt::Key_Tab, Qt::NoModifier, 0);
    // Backward, as Shift+Tab arrives both ways, wrapping before the first.
    step(Qt::Key_Tab, Qt::ShiftModifier, 2);
    step(Qt::Key_Backtab, Qt::ShiftModifier, 1);
    // The paging keys for the right hand.
    step(Qt::Key_PageDown, Qt::NoModifier, 2);
    step(Qt::Key_PageDown, Qt::NoModifier, 0);
    step(Qt::Key_PageUp, Qt::NoModifier, 2);
    step(Qt::Key_PageUp, Qt::KeypadModifier, 1);
    QCOMPARE(audibleCount(), 1);
    // Without a focused pane the step counts from the pane heard.
    auto background = mWall->findChild<QWidget *>(QStringLiteral("videoWallBackground"));
    background->setFocus();
    QTRY_VERIFY(background->hasFocus());
    step(Qt::Key_Tab, Qt::NoModifier, 2);
    // Ctrl+Alt+N is the same step, configurable.
    step(Qt::Key_N, Qt::ControlModifier | Qt::AltModifier, 0);
}

void VideoWallTest::tabAndPagingKeysStayOnControls()
{
    const auto players = mWall->panes();
    videoOf(players[0])->setFocus();
    QTRY_VERIFY(videoOf(players[0])->hasFocus());
    auto slider = players[0]->findChild<QSlider *>(QStringLiteral("seekSlider"));
    QVERIFY(slider && slider->isVisible());
    // On the seek slider the paging keys seek 30 seconds.
    players[0]->player()->setPosition(6000);
    QTRY_VERIFY(players[0]->player()->position() >= 6000);
    slider->setFocus();
    QTRY_VERIFY(slider->hasFocus());
    pressOnFocus(Qt::Key_PageDown);
    QTRY_VERIFY(players[0]->player()->position() < 4000);
    QVERIFY(slider->hasFocus());
    QCOMPARE(mWall->audioPane(), players[0]);
    // Tab moves on through the controls instead of to the next pane, and
    // never onto a video, where the keyboard would part from the sound.
    for (int i = 0; i < 12; ++i) {
        pressOnFocus(i % 3 == 2 ? Qt::Key_Backtab : Qt::Key_Tab, i % 3 == 2 ? Qt::ShiftModifier : Qt::NoModifier);
        QWidget *focus = QApplication::focusWidget();
        QVERIFY(focus && focus->isVisible());
        QVERIFY2(!qobject_cast<QVideoWidget *>(focus), qPrintable(QString::number(i)));
        // The header counts as the wall's in the toolbar row too.
        QVERIFY(mWall->isAncestorOf(focus) || mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"))->isAncestorOf(focus));
        QCOMPARE(mWall->audioPane(), players[0]);
    }
    // A digit goes back to a pane from there.
    pressOnFocus(Qt::Key_1);
    QCOMPARE(pickedPane(), players[0]);
    // Back on the video, Tab picks again.
    videoOf(players[0])->setFocus();
    QTRY_VERIFY(videoOf(players[0])->hasFocus());
    pressOnFocus(Qt::Key_Tab);
    QCOMPARE(pickedPane(), players[1]);
}

void VideoWallTest::pickingPaneSwitchesMaximizedPane()
{
    const auto players = mWall->panes();
    videoOf(players[0])->setFocus();
    QTRY_VERIFY(videoOf(players[0])->hasFocus());
    pressOnFocus(Qt::Key_F);
    QCOMPARE(mWall->enlargedPaneNumber(), 1);
    // The maximized view shows whichever pane is picked.
    pressOnFocus(Qt::Key_2);
    QCOMPARE(mWall->enlargedPaneNumber(), 2);
    QCOMPARE(pickedPane(), players[1]);
    QVERIFY(players[1]->isVisible());
    QVERIFY(!players[0]->isVisible());
    pressOnFocus(Qt::Key_Tab);
    QCOMPARE(mWall->enlargedPaneNumber(), 1);
    QCOMPARE(pickedPane(), players[0]);
    pressOnFocus(Qt::Key_PageUp);
    QCOMPARE(mWall->enlargedPaneNumber(), 2);
    QCOMPARE(pickedPane(), players[1]);
    // The hidden pane plays on, and Escape returns to the grid with the pick kept.
    QCOMPARE(players[0]->player()->playbackState(), QMediaPlayer::PlayingState);
    pressOnFocus(Qt::Key_Escape);
    QTRY_VERIFY(!mWall->isEnlarged());
    QVERIFY(players[0]->isVisible() && players[1]->isVisible());
    QCOMPARE(mWall->audioPane(), players[1]);
}

void VideoWallTest::pickingPanesInFullScreenLeavesControlsHidden()
{
    const auto players = mWall->panes();
    auto chromeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallChromeTimer"));
    auto fullScreenButton = mWindow->findChild<QToolButton *>(QStringLiteral("wallFullScreenButton"));
    chromeTimer->setInterval(150);
    // The pointer rests on the wall, where a maximized pane moves under it.
    auto resting = videoOf(players[1]);
    QCursor::setPos(resting->mapToGlobal(resting->rect().center()));
    QTRY_COMPARE(QCursor::pos(), resting->mapToGlobal(resting->rect().center()));
    QTest::mouseClick(fullScreenButton, Qt::LeftButton);
    QTRY_VERIFY(mWindow->isFullScreen());
    QTRY_VERIFY(mWall->chromeHidden());
    QCOMPARE(revealedChrome(true), QString());
    // From here on a reveal would stay, so a key that reveals cannot hide it.
    chromeTimer->setInterval(60000);
    videoOf(players[0])->setFocus();
    QTRY_VERIFY(videoOf(players[0])->hasFocus());
    const auto press = [this](int key, Qt::KeyboardModifiers modifiers, VideoPane *expected) {
        pressOnFocus(key, modifiers);
        QTest::qWait(40);
        const QString shown = revealedChrome(true);
        QVERIFY2(shown.isEmpty(), qPrintable(QStringLiteral("%1 revealed %2").arg(QKeySequence(QKeyCombination(modifiers, Qt::Key(key))).toString(), shown)));
        QVERIFY2(pickedPane() == expected, qPrintable(QKeySequence(QKeyCombination(modifiers, Qt::Key(key))).toString()));
    };
    press(Qt::Key_2, Qt::NoModifier, players[1]);
    press(Qt::Key_Tab, Qt::NoModifier, players[0]);
    press(Qt::Key_Tab, Qt::ShiftModifier, players[1]);
    press(Qt::Key_PageDown, Qt::NoModifier, players[0]);
    press(Qt::Key_5, Qt::NoModifier, players[0]);
    // Maximized, picking flips the pane shown, still without controls.
    press(Qt::Key_F, Qt::NoModifier, players[0]);
    QCOMPARE(mWall->enlargedPaneNumber(), 1);
    press(Qt::Key_2, Qt::NoModifier, players[1]);
    QCOMPARE(mWall->enlargedPaneNumber(), 2);
    press(Qt::Key_F, Qt::NoModifier, players[1]);
    QVERIFY(!mWall->isEnlarged());

    // The picked pane stands out by its own border, the controls hidden.
    const auto border = [](VideoPane *pane) {
        QImage frame(pane->size(), QImage::Format_ARGB32_Premultiplied);
        frame.fill(Qt::transparent);
        pane->render(&frame, QPoint(), QRegion(), QWidget::DrawWindowBackground);
        return frame.pixelColor(1, pane->height() / 2).rgba();
    };
    QColor highlight = players[1]->palette().color(QPalette::Highlight);
    highlight.setAlpha(255);
    QColor mid = players[0]->palette().color(QPalette::Mid);
    mid.setAlpha(255);
    QTRY_COMPARE(border(players[1]), highlight.rgba());
    QCOMPARE(border(players[0]), mid.rgba());
    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshotDir.isEmpty()) {
        QVERIFY(QDir().mkpath(screenshotDir));
        QTest::qWait(300);
        QVERIFY(mWindow->screen()->grabWindow(0).save(screenshotDir + QStringLiteral("/video-wall-fullscreen-picked-pane-2.png")));
    }
}

void VideoWallTest::digitsStayTextInFieldsAndBrowser()
{
    const auto players = mWall->panes();
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QAction *find = mWindow->actionCollection()->action(QStringLiteral("wall_find"));
    QVERIFY(browser && find);
    QCOMPARE(mWall->audioPane(), players[0]);
    // The browser's name filter.
    find->trigger();
    auto editor = browser->findChild<NameFilterWidget *>()->findChild<QLineEdit *>();
    QTRY_VERIFY(editor->hasFocus());
    QTest::keyClicks(editor, QStringLiteral("2b1"));
    QCOMPARE(editor->text(), QStringLiteral("2b1"));
    QCOMPARE(mWall->audioPane(), players[0]);
    QVERIFY(editor->hasFocus());
    editor->clear();
    QTest::keyClick(editor, Qt::Key_Escape);

    // The playlist window's search.
    VideoPane *pane = players[1];
    pane->setPlaylist({mUrls[0], mUrls[1]}, 0);
    pane->showPlaylist();
    auto panel = pane->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel);
    QVERIFY(QTest::qWaitForWindowExposed(panel));
    auto filter = panel->findChild<QLineEdit *>(QStringLiteral("playlistFilter"));
    panel->activateWindow();
    filter->setFocus();
    QTRY_VERIFY(filter->hasFocus());
    QTest::keyClicks(filter, QStringLiteral("1b"));
    QCOMPARE(filter->text(), QStringLiteral("1b"));
    QCOMPARE(mWall->audioPane(), players[0]);
    panel->close();

    // The file list keeps digits and letters for its type-ahead search.
    mWindow->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(mWindow));
    auto view = browser->thumbnailView();
    view->setFocus();
    QTRY_VERIFY(view->hasFocus());
    for (int key : {Qt::Key_2, Qt::Key_B}) {
        pressOnFocus(key);
        QVERIFY(view->hasFocus());
        QCOMPARE(mWall->audioPane(), players[0]);
    }
    QTest::qWait(QApplication::keyboardInputInterval() + 100);
    pressOnFocus(Qt::Key_I);
    QTRY_VERIFY(view->currentIndex().data().toString().startsWith(QStringLiteral("image")));
}

void VideoWallTest::browserAndWallJumpBothWays()
{
    const auto players = mWall->panes();
    auto browser = mWindow->findChild<BrowseMainPage *>();
    auto view = browser->thumbnailView();
    videoOf(players[1])->setFocus();
    QTRY_VERIFY(videoOf(players[1])->hasFocus());
    pressOnFocus(Qt::Key_2);
    QCOMPARE(pickedPane(), players[1]);
    // B goes to the browser's file list; the sound stays.
    pressOnFocus(Qt::Key_B);
    QTRY_VERIFY(view->hasFocus());
    QCOMPARE(mWall->audioPane(), players[1]);
    // Tab there comes back to the picked pane.
    pressOnFocus(Qt::Key_Tab);
    QCOMPARE(pickedPane(), players[1]);
    // A hidden browser comes back for B.
    mWindow->actionCollection()->action(QStringLiteral("wall_hide_browser"))->setChecked(true);
    QTRY_VERIFY(!view->isVisible());
    QVERIFY(videoOf(players[1])->hasFocus());
    pressOnFocus(Qt::Key_B);
    QTRY_VERIFY(view->isVisible());
    QTRY_VERIFY(view->hasFocus());
    // Ctrl+Alt+N from the browser returns to the picked pane as well.
    pressOnFocus(Qt::Key_N, Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(pickedPane(), players[1]);
    QCOMPARE(mWall->audioPane(), players[1]);
}

void VideoWallTest::shortcutHelpListsPanePickingFirst()
{
    mWindow->actionCollection()->action(QStringLiteral("wall_shortcut_help"))->trigger();
    QTRY_VERIFY(shortcutHelp()->isVisible());
    const QStringList lines = shortcutHelpLines();
    const auto native = [](QKeyCombination key) {
        return QKeySequence(key).toString(QKeySequence::NativeText);
    };
    // The picking keys lead the list, ahead of the pane keys and the chords.
    QCOMPARE(lines.value(0), QStringLiteral("Pick a pane"));
    QCOMPARE(lines.value(1), QStringLiteral("1 … 6\tPick that pane: its keys and its sound"));
    QCOMPARE(lines.value(2), native(Qt::Key_Tab) + QStringLiteral(" / ") + native(Qt::Key_PageDown) + QStringLiteral("\tNext pane"));
    QCOMPARE(lines.value(3), native(Qt::SHIFT | Qt::Key_Tab) + QStringLiteral(" / ") + native(Qt::Key_PageUp) + QStringLiteral("\tPrevious pane"));
    QCOMPARE(lines.value(4), QStringLiteral("B\tGo to the browser (Tab comes back)"));
    QVERIFY(lines.contains(QStringLiteral("Ctrl+Tab\tShow the controls and move onto them")));
    QVERIFY(lines.indexOf(QStringLiteral("Focused pane")) > 4);
    QVERIFY(lines.indexOf(QStringLiteral("Wall")) > lines.indexOf(QStringLiteral("Focused pane")));
    // The chords stay as alternatives under Wall.
    QVERIFY(lines.indexOf(QStringLiteral("Alt+1 … Alt+6\tChoose sound from pane 1–6")) > lines.indexOf(QStringLiteral("Wall")));
    QVERIFY(lines.indexOf(QStringLiteral("Ctrl+Alt+N\tPick the next pane")) > lines.indexOf(QStringLiteral("Wall")));

    // The wall claims these keys before the window's commands; none of those
    // may be left unreachable from the wall.
    QStringList shadowed;
    for (QAction *action : mWindow->actionCollection()->actions()) {
        if (!action->isEnabled())
            continue;
        for (const QKeySequence &shortcut : action->shortcuts()) {
            if (shortcut.count() != 1)
                continue;
            const QKeyCombination combination = shortcut[0];
            const Qt::KeyboardModifiers modifiers = combination.keyboardModifiers() & ~Qt::KeypadModifier;
            const int key = combination.key();
            const bool digit = key >= Qt::Key_1 && key <= Qt::Key_6 && modifiers == Qt::NoModifier;
            const bool tab = (key == Qt::Key_Tab || key == Qt::Key_Backtab) && (modifiers & ~(Qt::ShiftModifier | Qt::ControlModifier)) == Qt::NoModifier;
            const bool plain = (key == Qt::Key_PageUp || key == Qt::Key_PageDown || key == Qt::Key_B) && modifiers == Qt::NoModifier;
            if (digit || tab || plain)
                shadowed << shortcut.toString() + QStringLiteral(": ") + action->objectName();
        }
    }
    QVERIFY2(shadowed.isEmpty(), qPrintable(shadowed.join(QStringLiteral("; "))));
}

void VideoWallTest::browseTo(const QString &path)
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QVERIFY(browser);
    const QUrl url = QUrl::fromLocalFile(path);
    browser->urlNavigator()->setLocationUrl(url);
    QTRY_COMPARE(mWindow->contextManager()->currentDirUrl(), url);
}

QMenu *VideoWallTest::openSplitActionMenu()
{
    auto split = qobject_cast<KActionMenu *>(mWindow->actionCollection()->action(QStringLiteral("wall_split_folder")));
    if (!split || !split->isEnabled())
        return nullptr;
    split->trigger();
    QMenu *menu = split->menu();
    if (!QTest::qWaitFor([menu] {
            return menu->isVisible();
        }))
        return nullptr;
    return menu;
}

QMenu *VideoWallTest::contextSplitMenu(QMenu *popup) const
{
    return popup ? popup->findChild<QMenu *>(QStringLiteral("splitFolderMenu")) : nullptr;
}

void VideoWallTest::withContextMenu(const std::function<void()> &open, const std::function<void(QMenu *)> &inspect)
{
    bool inspected = false;
    // The menu runs its own event loop; look at it from inside that loop.
    QTimer::singleShot(0, this, [&] {
        auto popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        inspected = popup != nullptr;
        if (!popup)
            return;
        inspect(popup);
        popup->close();
    });
    open();
    QVERIFY(inspected);
}

// Menu text as shown, without the accelerator marks KDE adds on its own.
static QString menuText(const QAction *action)
{
    return action->text().remove(QLatin1Char('&'));
}

static QStringList playlistNames(VideoPane *pane)
{
    QStringList names;
    for (const QUrl &url : pane->playlist())
        names.append(url.fileName());
    return names;
}

static int videoRows(QAbstractItemModel *model)
{
    int count = 0;
    for (int row = 0; row < model->rowCount(); ++row)
        count += model->index(row, 0).data().toString().endsWith(QLatin1String(".mp4"));
    return count;
}

void VideoWallTest::splitChunksAreConsecutiveAndBalanced()
{
    QList<QUrl> urls;
    for (int i = 0; i < 17; ++i)
        urls.append(QUrl::fromLocalFile(QStringLiteral("/videos/%1.mp4").arg(i)));
    for (int count = 1; count <= VideoWallPage::MaxPaneCount; ++count) {
        const auto chunks = VideoWallPage::splitIntoChunks(urls, count);
        QCOMPARE(chunks.size(), count);
        QList<QUrl> joined;
        for (int i = 0; i < chunks.size(); ++i) {
            joined += chunks[i];
            QVERIFY(qAbs(chunks[i].size() - chunks.first().size()) <= 1);
            if (i > 0)
                QVERIFY(chunks[i].size() <= chunks[i - 1].size());
        }
        QCOMPARE(joined, urls);
    }
    const auto seven = VideoWallPage::splitIntoChunks(urls.mid(0, 7), 4);
    QCOMPARE(seven.size(), 4);
    QCOMPARE(seven[0], urls.mid(0, 2));
    QCOMPARE(seven[3], urls.mid(6, 1));
    QCOMPARE(VideoWallPage::splitIntoChunks(urls.mid(0, 3), 6).size(), 3);
    QVERIFY(VideoWallPage::splitIntoChunks({}, 3).isEmpty());
}

void VideoWallTest::splitCurrentFolderIntoPanes_data()
{
    QTest::addColumn<int>("count");
    QTest::addColumn<QList<int>>("sizes");
    QTest::newRow("2 panes") << 2 << QList<int>{4, 3};
    QTest::newRow("3 panes") << 3 << QList<int>{3, 2, 2};
    QTest::newRow("4 panes") << 4 << QList<int>{2, 2, 2, 1};
}

void VideoWallTest::splitCurrentFolderIntoPanes()
{
    QFETCH(int, count);
    QFETCH(QList<int>, sizes);
    mWall->clear();
    browseTo(splitFolder(QStringLiteral("series")));
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QTRY_COMPARE(videoRows(browser->thumbnailView()->model()), 7);
    QVERIFY(browser->splitFolderButton() && browser->splitFolderButton()->isVisible());
    QMenu *menu = openSplitActionMenu();
    QVERIFY(menu);
    QAction *entry = menu->findChild<QAction *>(QStringLiteral("splitInto%1").arg(count));
    QVERIFY(entry && entry->isEnabled());
    QVERIFY2(!menuText(entry).contains(QStringLiteral("replaces")), qPrintable(menuText(entry)));
    menu->hide();
    entry->trigger();
    QCOMPARE(mWall->paneCount(), count);
    QStringList order;
    for (int i = 0; i < count; ++i) {
        VideoPane *pane = mWall->panes()[i];
        QCOMPARE(pane->playlist().size(), sizes[i]);
        QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
        QVERIFY(pane->playbackIntent());
        order += playlistNames(pane);
    }
    // Every video once, consecutive and in browser order; cover.png and notes.txt are left out.
    QCOMPARE(order, splitSeries());
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), count);
    for (VideoPane *pane : mWall->panes())
        QTRY_VERIFY_WITH_TIMEOUT(pane->player()->playbackState() == QMediaPlayer::PlayingState, 10000);
}

void VideoWallTest::splitMenuDisablesImpossibleCounts()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    browseTo(splitFolder(QStringLiteral("three")));
    QTRY_COMPARE(videoRows(browser->thumbnailView()->model()), 3);
    QTRY_VERIFY(browser->splitFolderButton()->isVisible());
    QMenu *menu = openSplitActionMenu();
    QVERIFY(menu);
    for (int count = 2; count <= VideoWallPage::MaxPaneCount; ++count) {
        QAction *entry = menu->findChild<QAction *>(QStringLiteral("splitInto%1").arg(count));
        QVERIFY(entry);
        QCOMPARE(entry->isEnabled(), count <= 3);
        if (count > 3)
            QVERIFY2(entry->toolTip().contains(QStringLiteral("Needs at least %1 videos").arg(count)), qPrintable(entry->toolTip()));
    }
    menu->hide();

    for (const auto &[folder, reason] : {std::pair{QStringLiteral("single"), QStringLiteral("Only 1 video")}, std::pair{QStringLiteral("empty"), QStringLiteral("No videos")}}) {
        browseTo(splitFolder(folder));
        QTRY_VERIFY(browser->thumbnailView()->model()->rowCount() >= 1);
        QTRY_COMPARE(videoRows(browser->thumbnailView()->model()), folder == QStringLiteral("single") ? 1 : 0);
        // Nothing to split: the bar keeps no button, the command still explains.
        QTRY_VERIFY(!browser->splitFolderButton()->isVisible());
        menu = openSplitActionMenu();
        QVERIFY(menu);
        QVERIFY(!menu->findChild<QAction *>(QStringLiteral("splitInto2")));
        const auto actions = menu->actions();
        QCOMPARE(actions.size(), 1);
        QVERIFY(!actions.first()->isEnabled());
        QVERIFY2(menuText(actions.first()).contains(reason), qPrintable(menuText(actions.first())));
        menu->hide();
    }

    // The same reasons on a right-clicked subfolder, without opening it.
    browseTo(mFixtures.path() + QStringLiteral("/split"));
    QTRY_COMPARE(browser->thumbnailView()->model()->rowCount(), 5);
    for (const auto &[folder, reason] : {std::pair{QStringLiteral("single"), QStringLiteral("only 1 video")}, std::pair{QStringLiteral("empty"), QStringLiteral("no videos")}}) {
        const QUrl url = QUrl::fromLocalFile(splitFolder(folder));
        mWindow->contextManager()->setUrlToSelect(url);
        QTRY_COMPARE(mWindow->contextManager()->selectedFileItemList().size(), 1);
        QTRY_COMPARE(mWindow->contextManager()->selectedFileItemList().first().url(), url);
        withContextMenu(
            [browser] {
                Q_EMIT browser->thumbnailView()->customContextMenuRequested(QPoint(10, 10));
            },
            [this, reason](QMenu *popup) {
                QMenu *split = contextSplitMenu(popup);
                QVERIFY(split);
                QTRY_VERIFY(!menuText(split->menuAction()).contains(QStringLiteral("counting")));
                QVERIFY(!split->menuAction()->isEnabled());
                QVERIFY2(menuText(split->menuAction()).contains(reason), qPrintable(menuText(split->menuAction())));
            });
    }
    QCOMPARE(mWall->paneCount(), 2);
}

void VideoWallTest::splitFitsBesideOpenPanes()
{
    browseTo(splitFolder(QStringLiteral("series")));
    QTRY_COMPARE(videoRows(mWindow->findChild<BrowseMainPage *>()->thumbnailView()->model()), 7);
    const auto before = mWall->panes();
    QMenu *menu = openSplitActionMenu();
    QVERIFY(menu);
    for (int count = 2; count <= VideoWallPage::MaxPaneCount; ++count) {
        QAction *entry = menu->findChild<QAction *>(QStringLiteral("splitInto%1").arg(count));
        QVERIFY(entry && entry->isEnabled());
        // Two panes are open: up to four more fit beside them.
        QCOMPARE(menuText(entry).contains(QStringLiteral("replaces wall")), count > 4);
    }
    QAction *four = menu->findChild<QAction *>(QStringLiteral("splitInto4"));
    menu->hide();
    four->trigger();
    QCOMPARE(mWall->paneCount(), 6);
    QCOMPARE(mWall->panes().mid(0, 2), before);
    QCOMPARE(before[0]->repeatMode(), VideoPane::NoRepeat);
    QStringList order;
    for (VideoPane *pane : mWall->panes().mid(2)) {
        QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
        order += playlistNames(pane);
    }
    QCOMPARE(order, splitSeries());
    // Adding beside the wall removes nothing, so it leaves nothing to undo.
    QVERIFY(!mWindow->actionCollection()->action(QStringLiteral("wall_undo"))->isEnabled());
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), 6);
}

void VideoWallTest::splitWithoutRoomReplacesWallAndUndoRestores()
{
    mWall->addUrls({mUrls[1], mSilentUrl});
    QCOMPARE(mWall->paneCount(), 4);
    for (VideoPane *pane : mWall->panes())
        pane->audioOutput()->setVolume(0);
    const QList<QUrl> before = mWall->urls();
    browseTo(splitFolder(QStringLiteral("series")));
    QTRY_COMPARE(videoRows(mWindow->findChild<BrowseMainPage *>()->thumbnailView()->model()), 7);
    QMenu *menu = openSplitActionMenu();
    QVERIFY(menu);
    QAction *two = menu->findChild<QAction *>(QStringLiteral("splitInto2"));
    QAction *three = menu->findChild<QAction *>(QStringLiteral("splitInto3"));
    QVERIFY(two && three);
    QVERIFY(!menuText(two).contains(QStringLiteral("replaces wall")));
    QVERIFY2(menuText(three).contains(QStringLiteral("replaces wall")), qPrintable(menuText(three)));
    QVERIFY2(three->toolTip().contains(QStringLiteral("Closes the 4 open panes")), qPrintable(three->toolTip()));
    menu->hide();
    three->trigger();
    QCOMPARE(mWall->paneCount(), 3);
    // The replaced panes release their players at once.
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), 3);
    QStringList order;
    for (VideoPane *pane : mWall->panes())
        order += playlistNames(pane);
    QCOMPARE(order, splitSeries());
    QVERIFY(mWall->audioPane() == mWall->panes().first());
    for (VideoPane *pane : mWall->panes())
        QTRY_VERIFY_WITH_TIMEOUT(pane->player()->playbackState() == QMediaPlayer::PlayingState, 10000);

    QAction *undo = mWindow->actionCollection()->action(QStringLiteral("wall_undo"));
    QVERIFY(undo && undo->isEnabled());
    undo->trigger();
    QCOMPARE(mWall->paneCount(), 4);
    QCOMPARE(mWall->urls(), before);
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), 4);
    QVERIFY(!undo->isEnabled());
}

void VideoWallTest::folderContextMenuSplitsSubfolderInBrowserOrder()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    browseTo(mFixtures.path() + QStringLiteral("/split"));
    QTRY_COMPARE(browser->thumbnailView()->model()->rowCount(), 5);
    const QUrl series = QUrl::fromLocalFile(splitFolder(QStringLiteral("series")));
    mWindow->contextManager()->setUrlToSelect(series);
    QTRY_COMPARE(mWindow->contextManager()->selectedFileItemList().size(), 1);
    QTRY_COMPARE(mWindow->contextManager()->selectedFileItemList().first().url(), series);
    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    const auto openMenu = [browser] {
        auto view = browser->thumbnailView();
        Q_EMIT view->customContextMenuRequested(view->rect().center());
    };
    withContextMenu(openMenu, [this, screenshotDir](QMenu *popup) {
        QMenu *split = contextSplitMenu(popup);
        QVERIFY(split);
        // Listed in the background; the entry fills in when the count is known.
        QTRY_VERIFY(split->menuAction()->isEnabled());
        QCOMPARE(menuText(split->menuAction()), QStringLiteral("Split 7 videos across panes"));
        QAction *three = split->findChild<QAction *>(QStringLiteral("splitInto3"));
        QVERIFY(three && three->isEnabled());
        QVERIFY(!menuText(three).contains(QStringLiteral("replaces")));
        if (!screenshotDir.isEmpty()) {
            popup->setActiveAction(split->menuAction());
            split->popup(popup->mapToGlobal(popup->actionGeometry(split->menuAction()).topRight()));
            QTest::qWait(300);
            QVERIFY(QGuiApplication::primaryScreen()->grabWindow(0).save(screenshotDir + QStringLiteral("/split-folder-context-menu.png")));
            split->hide();
        }
        popup->hide();
        three->trigger();
    });
    QCOMPARE(mWall->paneCount(), 5);
    QStringList order;
    for (VideoPane *pane : mWall->panes().mid(2)) {
        QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
        order += playlistNames(pane);
    }
    QCOMPARE(order, splitSeries());
    QCOMPARE(playlistNames(mWall->panes()[2]), splitSeries().mid(0, 3));

    // A descending browser sort reverses the order of the listed subfolder too.
    QAction *descending = mWindow->actionCollection()->action(QStringLiteral("sort_desc"));
    QVERIFY(descending);
    descending->setChecked(true);
    QTRY_COMPARE(mWindow->contextManager()->selectedFileItemList().size(), 1);
    withContextMenu(openMenu, [this](QMenu *popup) {
        QMenu *split = contextSplitMenu(popup);
        QVERIFY(split);
        QTRY_VERIFY(split->menuAction()->isEnabled());
        QAction *two = split->findChild<QAction *>(QStringLiteral("splitInto2"));
        QVERIFY(two && menuText(two).contains(QStringLiteral("replaces wall")));
        popup->hide();
        two->trigger();
    });
    descending->setChecked(false);
    QCOMPARE(mWall->paneCount(), 2);
    QStringList reversed = splitSeries();
    std::reverse(reversed.begin(), reversed.end());
    QCOMPARE(playlistNames(mWall->panes()[0]) + playlistNames(mWall->panes()[1]), reversed);
}

void VideoWallTest::folderTreeMenuOffersSplit()
{
    auto tree = mWindow->findChild<FolderViewContextManagerItem *>();
    QVERIFY(tree);
    withContextMenu(
        [this, tree] {
            Q_EMIT tree->folderContextMenuRequested(QUrl::fromLocalFile(splitFolder(QStringLiteral("series"))), mWindow->geometry().center());
        },
        [this](QMenu *popup) {
            QCOMPARE(popup->objectName(), QStringLiteral("folderTreeMenu"));
            QMenu *split = contextSplitMenu(popup);
            QVERIFY(split);
            QTRY_VERIFY(split->menuAction()->isEnabled());
            QCOMPARE(menuText(split->menuAction()), QStringLiteral("Split 7 videos across panes"));
            QAction *two = split->findChild<QAction *>(QStringLiteral("splitInto2"));
            QVERIFY(two);
            popup->hide();
            two->trigger();
        });
    QCOMPARE(mWall->paneCount(), 4);
    QCOMPARE(playlistNames(mWall->panes()[2]), splitSeries().mid(0, 4));
    QCOMPARE(playlistNames(mWall->panes()[3]), splitSeries().mid(4));
}

void VideoWallTest::splitActionFromBrowseSwitchesToWall()
{
    QAction *split = mWindow->actionCollection()->action(QStringLiteral("wall_split_folder"));
    QVERIFY(split);
    // Registered with the wall like its other commands; no default shortcut.
    QVERIFY(split->shortcut().isEmpty());
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(!mWall->isVisible());
    auto browser = mWindow->findChild<BrowseMainPage *>();
    browseTo(splitFolder(QStringLiteral("series")));
    QTRY_COMPARE(videoRows(browser->thumbnailView()->model()), 7);
    QVERIFY(split->isEnabled());
    QVERIFY(browser->splitFolderButton()->isVisible());
    QMenu *menu = openSplitActionMenu();
    QVERIFY(menu);
    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshotDir.isEmpty()) {
        QTest::qWait(300);
        QVERIFY(QGuiApplication::primaryScreen()->grabWindow(0).save(screenshotDir + QStringLiteral("/split-folder-button-browse.png")));
    }
    QAction *two = menu->findChild<QAction *>(QStringLiteral("splitInto2"));
    QVERIFY(two && two->isEnabled());
    menu->hide();
    two->trigger();
    QVERIFY(mWall->isVisible());
    QCOMPARE(mWall->paneCount(), 4);
    QCOMPARE(playlistNames(mWall->panes()[2]) + playlistNames(mWall->panes()[3]), splitSeries());
    // As with Add selected from Browse, the returning wall waits for Resume.
    QVERIFY(mWall->panes()[2]->playbackIntent());
    if (!screenshotDir.isEmpty()) {
        mWall->togglePauseAll();
        for (VideoPane *pane : mWall->panes())
            QTRY_VERIFY_WITH_TIMEOUT(pane->findChild<QVideoWidget *>()->videoSink()->videoFrame().isValid(), 10000);
        QTest::qWait(300);
        QVERIFY(mWindow->screen()->grabWindow(mWindow->winId()).save(screenshotDir + QStringLiteral("/split-folder-result.png")));
    }
}

void VideoWallTest::largeFolderSplitCreatesOnlyPanePlayers()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    browseTo(mFixtures.path() + QStringLiteral("/split"));
    QTRY_COMPARE(browser->thumbnailView()->model()->rowCount(), 5);
    const QUrl large = QUrl::fromLocalFile(splitFolder(QStringLiteral("large")));
    mWindow->contextManager()->setUrlToSelect(large);
    QTRY_COMPARE(mWindow->contextManager()->selectedFileItemList().size(), 1);
    QTRY_COMPARE(mWindow->contextManager()->selectedFileItemList().first().url(), large);
    // Opening the menu and listing the folder must leave the event loop running.
    QElapsedTimer gap;
    qint64 longestGap = 0;
    QTimer ticker;
    ticker.setInterval(10);
    connect(&ticker, &QTimer::timeout, this, [&] {
        longestGap = qMax(longestGap, gap.restart());
    });
    gap.start();
    ticker.start();
    withContextMenu(
        [browser] {
            Q_EMIT browser->thumbnailView()->customContextMenuRequested(QPoint(10, 10));
        },
        [&](QMenu *popup) {
            QMenu *split = contextSplitMenu(popup);
            QVERIFY(split);
            QTRY_VERIFY_WITH_TIMEOUT(split->menuAction()->isEnabled(), 15000);
            ticker.stop();
            longestGap = qMax(longestGap, gap.elapsed());
            QCOMPARE(menuText(split->menuAction()), QStringLiteral("Split 240 videos across panes"));
            QAction *six = split->findChild<QAction *>(QStringLiteral("splitInto6"));
            QVERIFY(six);
            QVERIFY2(menuText(six).contains(QStringLiteral("40 videos each")), qPrintable(menuText(six)));
            QVERIFY(menuText(six).contains(QStringLiteral("replaces wall")));
            popup->hide();
            six->trigger();
        });
    qInfo() << "Longest event-loop gap while listing 240 videos:" << longestGap << "ms";
    QVERIFY2(longestGap < 1000, qPrintable(QString::number(longestGap)));
    QCOMPARE(mWall->paneCount(), 6);
    QStringList order;
    for (VideoPane *pane : mWall->panes()) {
        QCOMPARE(pane->playlist().size(), 40);
        order += playlistNames(pane);
    }
    QCOMPARE(order.size(), 240);
    QCOMPARE(order.first(), QStringLiteral("clip-001.mp4"));
    QCOMPARE(order.last(), QStringLiteral("clip-240.mp4"));
    QStringList sorted = order;
    sorted.sort();
    QCOMPARE(order, sorted);
    // Queued entries are only URLs: one player per pane.
    QCOMPARE(mWall->findChildren<QMediaPlayer *>().count(), 6);
}

void VideoWallTest::wallButtonsGetNoAutomaticAccelerators()
{
    // KDE's accelerator manager rewrote "1/110" as "1/11&0" and gave only
    // the first pane Alt+L, Alt+R and Alt+H; the wall has its own keys.
    QList<QUrl> queue;
    for (int i = 0; i < 110; ++i)
        queue << mUrls[i % mUrls.size()];
    mWall->panes()[0]->setPlaylist(queue, 0);
    mWall->panes()[1]->setPlaylist({mUrls[0], mUrls[1]}, 1);
    QTest::qWait(300);
    // The browser beside the wall keeps Gwenview's own accelerators.
    QList<QWidget *> parts{mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"))};
    for (auto pane : mWall->panes())
        parts << pane;
    QStringList marked;
    for (auto part : std::as_const(parts)) {
        QVERIFY(part);
        for (auto button : part->findChildren<QAbstractButton *>())
            if (button->text().contains(QLatin1Char('&')))
                marked << button->objectName() + QStringLiteral("=") + button->text();
    }
    QVERIFY2(marked.isEmpty(), qPrintable(marked.join(QStringLiteral(", "))));
    auto playlist = mWall->panes()[0]->findChild<QToolButton *>(QStringLiteral("playlistButton"));
    QVERIFY(playlist);
    QCOMPARE(playlist->text(), QStringLiteral("1/110"));
    // Transport icons at a size where ringed theme glyphs stay whole.
    for (const char *name : {"previousTrackButton", "playPauseButton", "nextTrackButton"})
        QCOMPARE(mWall->panes()[0]->findChild<QToolButton *>(QLatin1String(name))->iconSize(), QSize(24, 24));
}

void VideoWallTest::wallHeaderSharesTheToolbarRow()
{
    auto header = mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"));
    auto background = mWall->findChild<QWidget *>(QStringLiteral("videoWallBackground"));
    KToolBar *bar = mWindow->toolBar();
    QVERIFY(header && background && bar);
    QVERIFY(mWall->headerInToolBar());
    QVERIFY(bar->isAncestorOf(header) && header->isVisible());
    // One row: the header lies in the toolbar's band, between the mode
    // buttons and the hamburger menu, and the panes start at the wall's top.
    const auto inWindow = [this](const QWidget *widget) {
        return QRect(widget->mapTo(mWindow, QPoint()), widget->size());
    };
    QVERIFY(inWindow(bar).contains(inWindow(header)));
    for (const char *name : {"browse", "view", "video_wall"})
        QVERIFY(inWindow(bar->widgetForAction(mWindow->actionCollection()->action(QLatin1String(name)))).right() < inWindow(header).left());
    QVERIFY(inWindow(bar->widgetForAction(mWindow->actionCollection()->action(QStringLiteral("hamburger_menu")))).left() > inWindow(header).right());
    QVERIFY(!background->isAncestorOf(header));
    QCOMPARE(mWall->panes()[0]->mapTo(background, QPoint()).y(), 0);
    // Against the header in a row of its own, the panes gain about that row.
    const int mergedTop = inWindow(mWall->panes()[0]).top();
    mWall->headerAction()->setVisible(false);
    QTRY_VERIFY(background->isAncestorOf(header));
    QTRY_VERIFY2(inWindow(mWall->panes()[0]).top() >= mergedTop + header->height() * 3 / 4,
                 qPrintable(QStringLiteral("%1 %2 %3").arg(mergedTop).arg(inWindow(mWall->panes()[0]).top()).arg(header->height())));
    mWall->headerAction()->setVisible(true);
    QTRY_VERIFY(bar->isAncestorOf(header));
    QTRY_COMPARE(inWindow(mWall->panes()[0]).top(), mergedTop);
    // A hidden toolbar leaves the header above the panes, and takes it back.
    bar->hide();
    QTRY_VERIFY(background->isAncestorOf(header));
    QVERIFY(header->isVisible());
    QCOMPARE(header->y(), 0);
    bar->show();
    QTRY_VERIFY(bar->isAncestorOf(header));
    QVERIFY(header->isVisible());
    // In the toolbar the wall's buttons still get no KDE accelerators.
    QTest::qWait(200);
    for (auto button : header->findChildren<QAbstractButton *>())
        QVERIFY2(!button->text().contains(QLatin1Char('&')), qPrintable(button->text()));
}

void VideoWallTest::pathBarCarriesPreviousAndNextOnTheWall()
{
    KToolBar *bar = mWindow->toolBar();
    KActionCollection *actions = mWindow->actionCollection();
    QAction *previous = actions->action(QStringLiteral("go_previous"));
    QAction *next = actions->action(QStringLiteral("go_next"));
    QAction *fullScreen = actions->action(QStringLiteral("fullscreen"));
    QAction *hamburger = actions->action(QStringLiteral("hamburger_menu"));
    auto previousButton = mWindow->findChild<QToolButton *>(QStringLiteral("pathBarPreviousButton"));
    auto nextButton = mWindow->findChild<QToolButton *>(QStringLiteral("pathBarNextButton"));
    KUrlNavigator *navigator = mWindow->findChild<BrowseMainPage *>()->urlNavigator();
    QVERIFY(previous && next && fullScreen && hamburger && previousButton && nextButton && navigator);
    // On the wall they sit in the browser's path bar, before the path.
    QVERIFY(previousButton->isVisible() && nextButton->isVisible());
    QCOMPARE(previousButton->defaultAction(), previous);
    QCOMPARE(nextButton->defaultAction(), next);
    QCOMPARE(previousButton->parentWidget(), navigator->parentWidget());
    QVERIFY(previousButton->x() < nextButton->x() && nextButton->x() < navigator->x());
    for (QAction *action : {previous, next, fullScreen})
        QVERIFY(!bar->actions().contains(action));
    // Fullscreen once: the header's button.
    QVERIFY(mWindow->findChild<QToolButton *>(QStringLiteral("wallFullScreenButton"))->isVisible());
    // The shortcuts stay with the window.
    QVERIFY(fullScreen->isEnabled() && !fullScreen->shortcuts().isEmpty());

    const auto spacerAt = [bar](int index) {
        const QWidget *widget = bar->widgetForAction(bar->actions().value(index));
        return widget && widget->metaObject() == &QWidget::staticMetaObject && (widget->sizePolicy().horizontalPolicy() & QSizePolicy::ExpandFlag);
    };
    // Browse gets the toolbar back as it was built: the navigation, a
    // spacer that expands again, fullscreen, the menu.
    actions->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(!mWall->isVisible());
    const QList<QAction *> browse = bar->actions();
    const qsizetype first = browse.indexOf(previous);
    QVERIFY(first >= 0 && browse.indexOf(next) == first + 1);
    QVERIFY(browse.indexOf(fullScreen) > first && browse.indexOf(hamburger) == browse.indexOf(fullScreen) + 1);
    QVERIFY(spacerAt(browse.indexOf(fullScreen) - 1));
    QTRY_VERIFY(bar->widgetForAction(previous)->isVisible() && bar->widgetForAction(fullScreen)->isVisible());
    QVERIFY(!mWall->headerAction()->isVisible());
    QVERIFY(!previousButton->isVisible() && !nextButton->isVisible());
    // View, and another round trip through the wall, change nothing.
    actions->action(QStringLiteral("view"))->trigger();
    QCOMPARE(bar->actions(), browse);
    actions->action(QStringLiteral("video_wall"))->trigger();
    QTRY_VERIFY(mWall->isVisible());
    QVERIFY(!bar->actions().contains(previous) && mWall->headerInToolBar());
    actions->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(!mWall->isVisible());
    QCOMPARE(bar->actions(), browse);
    QVERIFY(spacerAt(browse.indexOf(fullScreen) - 1));
}

void VideoWallTest::headerLabelsFollowTheWidthOnly()
{
    auto status = mWindow->findChild<QLabel *>(QStringLiteral("wallStatus"));
    auto add = mWindow->findChild<QToolButton *>(QStringLiteral("addSelectedButton"));
    QList<QToolButton *> others;
    for (const char *name : {"pauseAllButton", "wallMuteButton", "wallUndoButton", "wallFullScreenButton"})
        others << mWindow->findChild<QToolButton *>(QLatin1String(name));
    QVERIFY(status && add && !others.contains(nullptr));
    QVERIFY(mWall->headerInToolBar());
    // 0 all labels, 1 Add selected only, 2 icons.
    const auto level = [&] {
        const bool addNamed = add->toolButtonStyle() != Qt::ToolButtonIconOnly;
        int named = 0;
        for (auto button : std::as_const(others))
            named += button->toolButtonStyle() != Qt::ToolButtonIconOnly;
        // Add selected keeps its label longest, the others go together.
        if (named != 0 && named != others.size())
            return -1;
        if (named && !addNamed)
            return -2;
        return named ? 0 : addNamed ? 1 : 2;
    };
    QList<int> widths;
    for (int width = 2400; width >= 900; width -= 60)
        widths << width;
    QHash<int, int> down;
    // QVERIFY returns from the lambda, so the result goes out by reference.
    const auto measure = [&](int width, int &seen) {
        seen = -9;
        mWindow->resize(width, 900);
        QTRY_COMPARE(mWindow->width(), width);
        QTest::qWait(60);
        seen = level();
        // No flicker: a width settles on one choice.
        QTest::qWait(150);
        QCOMPARE(level(), seen);
        QVERIFY2(seen >= 0, qPrintable(QStringLiteral("labels mixed at %1").arg(width)));
        // While a label can still go, the status line is never cut off.
        if (seen < 2)
            QVERIFY2(status->width() >= status->fontMetrics().horizontalAdvance(status->text()),
                     qPrintable(QStringLiteral("%1 at %2: %3 < %4").arg(status->text()).arg(width).arg(status->width()).arg(status->fontMetrics().horizontalAdvance(status->text()))));
        // Icon-only buttons say what they do.
        if (seen > 0)
            for (auto button : std::as_const(others))
                QVERIFY(!button->toolTip().isEmpty());
    };
    int previous = 0;
    for (int width : std::as_const(widths)) {
        int seen;
        measure(width, seen);
        if (QTest::currentTestFailed())
            return;
        // Narrower never brings labels back.
        QVERIFY2(seen >= previous, qPrintable(QString::number(width)));
        previous = seen;
        down.insert(width, seen);
    }
    QCOMPARE(down.value(widths.first()), 0);
    QCOMPARE(down.value(widths.last()), 2);
    QVERIFY(std::find(down.cbegin(), down.cend(), 1) != down.cend());
    // The way back makes the same choices: the width alone decides.
    for (auto it = widths.crbegin(); it != widths.crend(); ++it) {
        int seen;
        measure(*it, seen);
        if (QTest::currentTestFailed())
            return;
        QCOMPARE(seen, down.value(*it));
    }
}

void VideoWallTest::fullScreenPutsTheHeaderAboveThePanes()
{
    auto header = mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"));
    auto background = mWall->findChild<QWidget *>(QStringLiteral("videoWallBackground"));
    auto chromeTimer = mWall->findChild<QTimer *>(QStringLiteral("wallChromeTimer"));
    auto fullScreenButton = mWindow->findChild<QToolButton *>(QStringLiteral("wallFullScreenButton"));
    QVERIFY(header && background && chromeTimer && fullScreenButton);
    QVERIFY(mWindow->toolBar()->isAncestorOf(header));
    // Long enough to look at the header before it hides.
    chromeTimer->setInterval(60000);
    QTest::mouseClick(fullScreenButton, Qt::LeftButton);
    QTRY_VERIFY(mWindow->isFullScreen());
    QTRY_VERIFY(background->isAncestorOf(header));
    QVERIFY(!mWindow->toolBar()->isVisible());
    QVERIFY(header->isVisible());
    QCOMPARE(header->y(), 0);
    QVERIFY(mWall->panes()[0]->y() > header->geometry().bottom());
    QCOMPARE(fullScreenButton->text(), QStringLiteral("Exit fullscreen"));
    QCOMPARE(fullScreenButton->toolButtonStyle(), Qt::ToolButtonTextBesideIcon);
    // Back in the window, the header returns to the toolbar row.
    QTest::mouseClick(fullScreenButton, Qt::LeftButton);
    QTRY_VERIFY(!mWindow->isFullScreen());
    QTRY_VERIFY(mWindow->toolBar()->isAncestorOf(header));
    QVERIFY(header->isVisible());
    QTRY_COMPARE(mWall->panes()[0]->mapTo(background, QPoint()).y(), 0);
}

void VideoWallTest::shortcutHelpSitsInTheWallCorner()
{
    auto header = mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"));
    auto background = mWall->findChild<QWidget *>(QStringLiteral("videoWallBackground"));
    QAction *toggle = mWindow->actionCollection()->action(QStringLiteral("wall_shortcut_help"));
    QWidget *help = shortcutHelp();
    QVERIFY(header && background && toggle && help);
    toggle->trigger();
    QTRY_VERIFY(help->isVisible());
    const auto inCorner = [&] {
        const QRect area = background->rect();
        const QRect rect = help->geometry();
        return area.contains(rect) && area.right() - rect.right() < 40 && area.bottom() - rect.bottom() < 40;
    };
    // The header in the toolbar row takes nothing from the wall's corner.
    QTRY_VERIFY2(inCorner(), qPrintable(QDebug::toString(help->geometry()) + QDebug::toString(background->rect())));
    // With the header above the panes in a short window, the reference stays below it.
    mWindow->resize(1500, 560);
    mWindow->toolBar()->hide();
    QTRY_VERIFY(background->isAncestorOf(header));
    QTRY_VERIFY2(inCorner() && help->geometry().top() > header->geometry().bottom(),
                 qPrintable(QDebug::toString(help->geometry()) + QDebug::toString(header->geometry())));
    mWindow->toolBar()->show();
    QTRY_VERIFY(mWindow->toolBar()->isAncestorOf(header));
    QTRY_VERIFY(inCorner());
    toggle->trigger();
}

void VideoWallTest::toolbarRebuildKeepsTheHeader()
{
    // Configure Toolbars rebuilds the GUI by taking the window's client out
    // and back in; the toolbar's widgets go, the header must not.
    QPointer<QWidget> header = mWindow->findChild<QWidget *>(QStringLiteral("videoWallHeader"));
    QAction *previous = mWindow->actionCollection()->action(QStringLiteral("go_previous"));
    QVERIFY(header && mWall->headerInToolBar());
    mWindow->guiFactory()->removeClient(mWindow);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(header);
    mWindow->guiFactory()->addClient(mWindow);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QVERIFY(header);
    QTRY_VERIFY(mWall->headerInToolBar());
    QVERIFY(mWindow->toolBar()->isAncestorOf(header) && header->isVisible());
    QVERIFY(!mWindow->toolBar()->actions().contains(previous));
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(!mWall->isVisible());
    QVERIFY(mWindow->toolBar()->actions().contains(previous));
}

void VideoWallTest::selectAllCountsEachFileOnce()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    auto view = browser->thumbnailView();
    mWindow->actionCollection()->action(QStringLiteral("wall_videos_only"))->setChecked(true);
    browseTo(splitFolder(QStringLiteral("series")));
    QTRY_COMPARE(view->model()->rowCount(), 7);
    view->setFocus();
    QTRY_VERIFY(view->hasFocus());
    QTest::keyClick(view, Qt::Key_A, Qt::ControlModifier);
    // The model has a column per file detail; a file is still one file.
    QCOMPARE(view->selectionModel()->selectedIndexes().size(), 7);
    QCOMPARE(mWindow->contextManager()->selectedFileItemList().size(), 7);
    auto count = browser->findChild<QLabel *>(QStringLiteral("mDocumentCountLabel"));
    QVERIFY(count);
    QTRY_VERIFY2(count->text().startsWith(QStringLiteral("Selected 7 of 7")), qPrintable(count->text()));
    // What a drag of the selection carries.
    QList<QUrl> dragged;
    for (const QModelIndex &index : view->selectionModel()->selectedIndexes())
        dragged.append(index.data(KDirModel::FileItemRole).value<KFileItem>().url());
    QCOMPARE(QSet<QUrl>(dragged.cbegin(), dragged.cend()).size(), dragged.size());
    // Added as one playlist, each video is there once.
    mWall->clear();
    mWindow->actionCollection()->action(QStringLiteral("wall_playlist_add"))->trigger();
    QCOMPARE(mWall->paneCount(), 1);
    QCOMPARE(playlistNames(mWall->panes().first()), splitSeries());
}

void VideoWallTest::selectInBrowser(const QStringList &names)
{
    auto view = mWindow->findChild<BrowseMainPage *>()->thumbnailView();
    auto model = view->model();
    QItemSelection selection;
    QTRY_VERIFY([&] {
        selection.clear();
        for (int row = 0; row < model->rowCount(); ++row)
            if (names.contains(model->index(row, 0).data().toString()))
                selection.select(model->index(row, 0), model->index(row, 0));
        return selection.indexes().size() == names.size();
    }());
    view->selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect);
    QTRY_COMPARE(mWindow->contextManager()->selectedFileItemList().size(), names.size());
}

bool VideoWallTest::dropOn(QWidget *target, const QMimeData *data, Qt::DropAction action, const QPoint &position)
{
    const QPoint where = position.x() < 0 ? target->rect().center() : position;
    QDragEnterEvent enter(where, action, data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target, &enter);
    if (!enter.isAccepted())
        return false;
    QDropEvent event(QPointF(where), action, data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target, &event);
    return event.isAccepted();
}

bool VideoWallTest::dropUrls(QWidget *target, const QList<QUrl> &urls)
{
    QMimeData data;
    data.setUrls(urls);
    return dropOn(target, &data);
}

QString VideoWallTest::wallStatus() const
{
    return mWindow->findChild<KSqueezedTextLabel *>(QStringLiteral("wallStatus"))->fullText();
}

QWidget *VideoWallTest::newPaneStrip() const
{
    return mWall->findChild<QWidget *>(QStringLiteral("wallNewPaneDrop"));
}

QMimeData *VideoWallTest::playlistRowsMime(VideoPane *pane, const QList<int> &rows)
{
    pane->showPlaylist();
    auto list = pane->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    if (!list)
        return nullptr;
    QModelIndexList indexes;
    for (int row : rows)
        indexes.append(list->model()->index(row, 0));
    return list->model()->mimeData(indexes);
}

void VideoWallTest::fullWallOffersAStripForANewPane()
{
    QWidget *strip = newPaneStrip();
    QVERIFY(strip);
    QCOMPARE(mWall->paneCount(), 2);
    QVERIFY(!strip->isVisible());
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QMimeData videos;
    videos.setUrls({mUrls[1], mSilentUrl});
    const auto dragOver = [&videos](QWidget *widget) {
        QDragEnterEvent enter(widget->rect().center(), Qt::CopyAction, &videos, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(widget, &enter);
    };
    const auto leave = [](QWidget *widget) {
        QDragLeaveEvent event;
        QApplication::sendEvent(widget, &event);
    };
    // Two panes fill the wall. A drag that starts in the browser shows where
    // a third can go, above the panes and not over them.
    dragOver(browser->thumbnailView());
    QVERIFY(strip->isVisible());
    QTest::qWait(50);
    for (VideoPane *pane : mWall->panes())
        QVERIFY(strip->geometry().bottom() < pane->geometry().top());
    QVERIFY(strip->findChild<QLabel *>()->text().contains(QStringLiteral("4 spaces left")));
    const QString screenshots = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshots.isEmpty()) {
        dragOver(strip);
        QTest::qWait(400);
        QVERIFY(mWindow->screen()->grabWindow(mWindow->winId()).save(screenshots + QStringLiteral("/wall-new-pane-strip.png")));
    }
    // Moving on from widget to widget keeps it; a drag that leaves ends it.
    leave(browser->thumbnailView());
    dragOver(mWall->panes().first());
    QTest::qWait(400);
    QVERIFY(strip->isVisible());
    leave(mWall->panes().first());
    QTRY_VERIFY(!strip->isVisible());

    // Dropped on a pane, videos still join its playlist.
    dragOver(browser->thumbnailView());
    QVERIFY(strip->isVisible());
    QVERIFY(dropOn(mWall->panes()[1]->findChild<QVideoWidget *>(), &videos));
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->panes()[1]->playlist(), (QList<QUrl>{mUrls[1], mUrls[1], mSilentUrl}));
    QTRY_VERIFY(!strip->isVisible());

    // Dropped on the strip, they play in a pane of their own.
    dragOver(browser->thumbnailView());
    QVERIFY(dropOn(strip, &videos));
    QCOMPARE(mWall->paneCount(), 3);
    QCOMPARE(mWall->panes()[2]->playlist(), (QList<QUrl>{mUrls[1], mSilentUrl}));
    QTRY_VERIFY(!strip->isVisible());

    // Three panes leave an empty cell, which is that place already.
    dragOver(browser->thumbnailView());
    QVERIFY(!strip->isVisible());
    leave(browser->thumbnailView());
    mWall->addUrls({mUrls[0]});
    QCOMPARE(mWall->paneCount(), 4);
    dragOver(browser->thumbnailView());
    QVERIFY(strip->isVisible());
    // Pictures are no reason to show it, and a full wall has no room.
    leave(browser->thumbnailView());
    QTRY_VERIFY(!strip->isVisible());
    QMimeData picture;
    picture.setUrls({QUrl::fromLocalFile(mFixtures.path() + QStringLiteral("/image.png"))});
    QDragEnterEvent pictureEnter(QPoint(5, 5), Qt::CopyAction, &picture, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(browser->thumbnailView(), &pictureEnter);
    QVERIFY(!strip->isVisible());
    mWall->addUrls({mUrls[0], mUrls[0]});
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    dragOver(browser->thumbnailView());
    QVERIFY(!strip->isVisible());
}

void VideoWallTest::foldersPlayAsPlaylists()
{
    browseTo(mFixtures.path() + QStringLiteral("/split"));
    const QUrl series = QUrl::fromLocalFile(splitFolder(QStringLiteral("series")));
    const QUrl three = QUrl::fromLocalFile(splitFolder(QStringLiteral("three")));
    const QStringList parts{QStringLiteral("part-1.mp4"), QStringLiteral("part-2.mp4"), QStringLiteral("part-3.mp4")};
    auto add = mWindow->actionCollection()->action(QStringLiteral("wall_add_selected"));

    // Add selected: each folder becomes one pane playing its videos on
    // repeat; a folder without videos is named and left out.
    selectInBrowser({QStringLiteral("three"), QStringLiteral("single"), QStringLiteral("empty")});
    QTRY_VERIFY(add->isEnabled());
    add->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(mWall->paneCount(), 4, 10000);
    QStringList names;
    for (VideoPane *pane : mWall->panes().mid(2)) {
        QCOMPARE(pane->repeatMode(), VideoPane::RepeatPlaylist);
        names += playlistNames(pane).join(QLatin1Char(','));
    }
    QCOMPARE(names, (QStringList{QStringLiteral("only.mp4"), parts.join(QLatin1Char(','))}));
    QVERIFY2(wallStatus().contains(QStringLiteral("Added 2 folders as playlists")), qPrintable(wallStatus()));
    QVERIFY2(wallStatus().contains(QStringLiteral("1 folder has no videos")), qPrintable(wallStatus()));

    // A folder dropped on a pane adds its videos to that playlist.
    VideoPane *first = mWall->panes().first();
    QVERIFY(dropUrls(first->findChild<QVideoWidget *>(), {three}));
    QTRY_COMPARE_WITH_TIMEOUT(first->playlist().size(), 4, 10000);
    QCOMPARE(playlistNames(first).mid(1), parts);
    QCOMPARE(first->url(), mUrls[0]);

    // Dropped for a new pane, folders and videos become one playlist in
    // the order given.
    mWall->clear();
    QVERIFY(dropUrls(mWall, {series, mUrls[1], three}));
    QTRY_COMPARE_WITH_TIMEOUT(mWall->paneCount(), 1, 10000);
    QCOMPARE(playlistNames(mWall->panes().first()), splitSeries() + QStringList{mUrls[1].fileName()} + parts);

    // New playlist from the selection takes folders too.
    mWall->clear();
    selectInBrowser({QStringLiteral("series"), QStringLiteral("three")});
    auto playlist = mWindow->actionCollection()->action(QStringLiteral("wall_playlist_add"));
    QTRY_VERIFY(playlist->isEnabled());
    playlist->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(mWall->paneCount(), 1, 10000);
    QCOMPARE(playlistNames(mWall->panes().first()), splitSeries() + parts);

    // A folder reached over the network is not listed, and never taken for
    // a video to play.
    FolderVideoCollector remote({QUrl(QStringLiteral("sftp://example.invalid/clips")), mUrls[0]}, 0, Qt::AscendingOrder, false);
    QSignalSpy listed(&remote, &FolderVideoCollector::finished);
    QTRY_COMPARE(listed.size(), 1);
    QCOMPARE(remote.groups(), (QList<QList<QUrl>>{{}, {mUrls[0]}}));

    // A picture or a folder of nothing is no reason to accept a drag.
    QMimeData nothing;
    nothing.setUrls({QUrl::fromLocalFile(mFixtures.path() + QStringLiteral("/image.png"))});
    QVERIFY(!dropOn(mWall, &nothing));
    QVERIFY(dropUrls(mWall, {QUrl::fromLocalFile(splitFolder(QStringLiteral("empty")))}));
    QTRY_VERIFY(wallStatus().contains(QStringLiteral("No supported videos")));
    QCOMPARE(mWall->paneCount(), 1);
}

void VideoWallTest::severalFoldersSplitTogetherOrPlayAPaneEach()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    browseTo(mFixtures.path() + QStringLiteral("/split"));
    const QStringList parts{QStringLiteral("part-1.mp4"), QStringLiteral("part-2.mp4"), QStringLiteral("part-3.mp4")};
    selectInBrowser({QStringLiteral("series"), QStringLiteral("three"), QStringLiteral("empty")});
    const QString screenshotDir = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    const auto openMenu = [browser] {
        auto view = browser->thumbnailView();
        Q_EMIT view->customContextMenuRequested(view->rect().center());
    };
    // A pane per folder, beside the two that play.
    withContextMenu(openMenu, [&](QMenu *popup) {
        auto split = popup->findChild<QMenu *>(QStringLiteral("splitFoldersMenu"));
        QVERIFY(split);
        QVERIFY(!contextSplitMenu(popup));
        QTRY_VERIFY_WITH_TIMEOUT(split->menuAction()->isEnabled(), 10000);
        QCOMPARE(menuText(split->menuAction()), QStringLiteral("Split 10 videos from 3 folders across panes"));
        QAction *perFolder = split->findChild<QAction *>(QStringLiteral("splitPerFolder"));
        QVERIFY(perFolder && perFolder->isEnabled());
        QCOMPARE(menuText(perFolder), QStringLiteral("One pane per folder · 2 panes"));
        QVERIFY(perFolder->toolTip().contains(QStringLiteral("1 folder has no videos")));
        QAction *three = split->findChild<QAction *>(QStringLiteral("splitInto3"));
        QVERIFY(three && menuText(three).contains(QStringLiteral("3–4 videos each")));
        if (!screenshotDir.isEmpty()) {
            popup->setActiveAction(split->menuAction());
            split->popup(popup->mapToGlobal(popup->actionGeometry(split->menuAction()).topRight()));
            QTest::qWait(300);
            QVERIFY(QGuiApplication::primaryScreen()->grabWindow(0).save(screenshotDir + QStringLiteral("/split-folders-context-menu.png")));
            split->hide();
        }
        popup->hide();
        perFolder->trigger();
    });
    QCOMPARE(mWall->paneCount(), 4);
    QCOMPARE(playlistNames(mWall->panes()[2]), splitSeries());
    QCOMPARE(playlistNames(mWall->panes()[3]), parts);
    QCOMPARE(mWall->panes()[3]->repeatMode(), VideoPane::RepeatPlaylist);

    // Or all their videos as one run, dealt across panes; five more do not
    // fit beside four, so they take the wall and Undo gives it back.
    selectInBrowser({QStringLiteral("series"), QStringLiteral("three")});
    withContextMenu(openMenu, [&](QMenu *popup) {
        auto split = popup->findChild<QMenu *>(QStringLiteral("splitFoldersMenu"));
        QVERIFY(split);
        QTRY_VERIFY_WITH_TIMEOUT(split->menuAction()->isEnabled(), 10000);
        QCOMPARE(menuText(split->menuAction()), QStringLiteral("Split 10 videos from 2 folders across panes"));
        QAction *perFolder = split->findChild<QAction *>(QStringLiteral("splitPerFolder"));
        QVERIFY(perFolder && !menuText(perFolder).contains(QStringLiteral("replaces")));
        QAction *five = split->findChild<QAction *>(QStringLiteral("splitInto5"));
        QVERIFY(five && menuText(five).contains(QStringLiteral("replaces wall")));
        popup->hide();
        five->trigger();
    });
    QCOMPARE(mWall->paneCount(), 5);
    QStringList order;
    for (VideoPane *pane : mWall->panes()) {
        QCOMPARE(pane->playlist().size(), 2);
        order += playlistNames(pane);
    }
    QCOMPARE(order, splitSeries() + parts);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 4);

    // One folder alone keeps its own menu; folders mixed with files have none.
    selectInBrowser({QStringLiteral("series")});
    withContextMenu(openMenu, [&](QMenu *popup) {
        QVERIFY(contextSplitMenu(popup));
        QVERIFY(!popup->findChild<QMenu *>(QStringLiteral("splitFoldersMenu")));
    });
}

void VideoWallTest::playingVideoMovesToAnotherPane()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaylist({a, b, c});
    mWall->selectAudioNumber(1);
    const auto move = [this](int number) {
        mWindow->actionCollection()->action(QStringLiteral("wall_move_video_%1").arg(number))->trigger();
    };
    // Ctrl+Alt+2: the playing video joins pane 2's playlist, and the next
    // one plays here.
    QCOMPARE(mWindow->actionCollection()->action(QStringLiteral("wall_move_video_2"))->shortcut(), QKeySequence(QStringLiteral("Ctrl+Alt+2")));
    move(2);
    QCOMPARE(first->playlist(), (QList<QUrl>{b, c}));
    QCOMPARE(first->url(), b);
    QCOMPARE(second->playlist(), (QList<QUrl>{b, a}));
    QCOMPARE(second->url(), b);
    QVERIFY2(wallStatus().contains(QStringLiteral("Moved 1 video to pane 2")), qPrintable(wallStatus()));
    QTRY_VERIFY_WITH_TIMEOUT(first->player()->position() > 100, 10000);
    // Its own pane, or a pane that is not there, changes nothing.
    move(1);
    QVERIFY(wallStatus().contains(QStringLiteral("in pane 1 already")));
    move(5);
    QVERIFY(wallStatus().contains(QStringLiteral("There is no pane 5")));
    QCOMPARE(first->playlist(), (QList<QUrl>{b, c}));
    // One past the last pane makes a new pane for it.
    move(3);
    QCOMPARE(mWall->paneCount(), 3);
    VideoPane *third = mWall->panes()[2];
    QCOMPARE(third->playlist(), (QList<QUrl>{b}));
    QCOMPARE(first->playlist(), (QList<QUrl>{c}));
    QVERIFY(third->playbackIntent());
    // The last video of a pane can go to another pane, and its own closes;
    // it cannot be made a new pane of, being one.
    move(4);
    QCOMPARE(mWall->paneCount(), 3);
    QVERIFY(wallStatus().contains(QStringLiteral("already is their pane")));
    QPointer<VideoPane> emptied = first;
    move(3);
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->panes(), (QList<VideoPane *>{second, third}));
    QCOMPARE(third->playlist(), (QList<QUrl>{b, c}));
    // Asked for as pane 3, which closing pane 1 renumbers.
    QCOMPARE(wallStatus(), QStringLiteral("Moved 1 video to pane 3, now pane 2; pane 1 was left empty and closed."));
    // The sound went along to a pane that is still there.
    QVERIFY(mWall->audioPane() == second || mWall->audioPane() == third);
    QTRY_VERIFY(!emptied);

    // The pane menu offers the same for its playing video.
    QTimer::singleShot(0, this, [] {
        auto popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        QVERIFY(popup);
        // Whatever the checks below say, the menu goes: the test would wait
        // inside it otherwise.
        const auto close = qScopeGuard([popup] {
            popup->hide();
        });
        auto target = popup->findChild<QAction *>(QStringLiteral("moveToPane1"));
        QVERIFY(target);
        QVERIFY(!popup->findChild<QAction *>(QStringLiteral("moveToPane2")));
        auto fresh = popup->findChild<QAction *>(QStringLiteral("moveToNewPane"));
        QVERIFY(fresh && fresh->isEnabled());
        popup->hide();
        target->trigger();
    });
    Q_EMIT third->contextMenuRequested(third->mapToGlobal(third->rect().center()));
    QTRY_COMPARE(second->playlist(), (QList<QUrl>{b, a, b}));
    QCOMPARE(third->playlist(), (QList<QUrl>{c}));
}

void VideoWallTest::playlistWindowMovesVideosToOtherPanes()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    first->setPlaylist({a, b, c, a}, 0);
    first->showPlaylist();
    auto panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    auto moveTo = panel->findChild<QToolButton *>(QStringLiteral("playlistMoveTo"));
    QVERIFY(list && moveTo);
    const auto select = [list](const QList<int> &rows) {
        list->clearSelection();
        for (int row : rows)
            list->item(row)->setSelected(true);
        list->setFocus();
    };
    // Alt and a digit send the selected videos to that pane, as in Sort mode.
    select({1, 2});
    QVERIFY(moveTo->isEnabled());
    QTest::keyClick(list, Qt::Key_2, Qt::AltModifier);
    QTRY_COMPARE(first->playlist(), (QList<QUrl>{a, a}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b, c}));
    // What played keeps playing where it was.
    QCOMPARE(first->currentIndex(), 0);
    QVERIFY(panel->isVisible());
    QCOMPARE(list->count(), 2);

    // The button lists the other panes and a new one.
    select({1});
    QMenu *targets = moveTo->menu();
    const QString screenshots = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshots.isEmpty()) {
        targets->popup(moveTo->mapToGlobal(QPoint(0, moveTo->height())));
        QTest::qWait(400);
        QVERIFY(QGuiApplication::primaryScreen()->grabWindow(0).save(screenshots + QStringLiteral("/playlist-move-to-pane.png")));
        targets->hide();
    }
    // Filled each time it opens.
    Q_EMIT targets->aboutToShow();
    QVERIFY(!targets->findChild<QAction *>(QStringLiteral("moveToPane1")));
    QAction *toSecond = targets->findChild<QAction *>(QStringLiteral("moveToPane2"));
    QAction *toNew = targets->findChild<QAction *>(QStringLiteral("moveToNewPane"));
    QVERIFY(toSecond && toNew && toNew->isEnabled());
    QCOMPARE(menuText(toSecond), QStringLiteral("Pane 2 — %1\tAlt+2").arg(b.fileName()));
    toNew->trigger();
    QTRY_COMPARE(mWall->paneCount(), 3);
    QCOMPARE(first->playlist(), (QList<QUrl>{a}));
    QCOMPARE(mWall->panes()[2]->playlist(), (QList<QUrl>{a}));

    // Ctrl+Alt and a digit do the same here; on the wall they would move the
    // playing video of the pane with the sound.
    mWall->selectAudioNumber(2);
    second->showPlaylist();
    auto secondList = second->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    QVERIFY(secondList && QTest::qWaitForWindowExposed(secondList->window()));
    secondList->clearSelection();
    secondList->item(2)->setSelected(true);
    secondList->setFocus();
    QTRY_VERIFY(secondList->hasFocus());
    pressOnFocus(Qt::Key_3, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(second->playlist(), (QList<QUrl>{b, b}));
    QCOMPARE(mWall->panes()[2]->playlist(), (QList<QUrl>{a, c}));

    // The last video's move closes the pane and its window with it.
    QPointer<QDialog> firstPanel = panel;
    QPointer<VideoPane> emptied = first;
    select({0});
    QTest::keyClick(list, Qt::Key_2, Qt::AltModifier);
    QTRY_COMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->panes().first(), second);
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b, a}));
    QTRY_VERIFY(!firstPanel);
    QTRY_VERIFY(!emptied);
}

void VideoWallTest::draggedPlaylistRowsMoveBetweenPanes()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    first->setPlaylist({a, b, c}, 0);
    second->setPlaylist({b, a}, 0);
    std::unique_ptr<QMimeData> rows(playlistRowsMime(first, {1, 2}));
    QVERIFY(rows);
    // Entries, not files: nothing a file manager would move.
    QVERIFY(!rows->hasUrls());
    const WallEntries entries = WallDrag::entries(rows.get());
    QVERIFY(entries.isValid());
    QCOMPARE(entries.rows, (QList<int>{1, 2}));
    QCOMPARE(entries.urls, (QList<QUrl>{b, c}));
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QVERIFY(!dropOn(browser->thumbnailView(), rows.get(), Qt::MoveAction));
    QCOMPARE(first->playlist().size(), 3);

    // Over the wall, a drag of rows shows the strip too; dropped back on
    // their own pane they stay put.
    auto firstList = first->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    QVERIFY(!dropOn(first->findChild<QVideoWidget *>(), rows.get(), Qt::MoveAction));
    QVERIFY(newPaneStrip()->isVisible());
    QCOMPARE(first->playlist().size(), 3);

    // Onto another pane's video: they leave here and queue there.
    QVERIFY(dropOn(second->findChild<QVideoWidget *>(), rows.get(), Qt::MoveAction));
    QCOMPARE(first->playlist(), (QList<QUrl>{a}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, a, b, c}));
    QCOMPARE(second->currentIndex(), 0);
    // The same drag again finds the playlist changed and moves nothing.
    QVERIFY(dropOn(second->findChild<QVideoWidget *>(), rows.get(), Qt::MoveAction));
    QCOMPARE(second->playlist().size(), 4);
    QCOMPARE(first->playlist().size(), 1);

    // Into another playlist window, at the place they are dropped.
    rows.reset(playlistRowsMime(second, {2, 3}));
    QVERIFY(rows);
    first->setPlaylist({a, a}, 0);
    first->showPlaylist();
    firstList = first->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    QVERIFY(QTest::qWaitForWindowExposed(firstList->window()));
    QTRY_COMPARE(firstList->count(), 2);
    const QRect secondRow = firstList->visualItemRect(firstList->item(1));
    QVERIFY(dropOn(firstList->viewport(), rows.get(), Qt::MoveAction, QPoint(secondRow.center().x(), secondRow.top() + 2)));
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b, c, a}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, a}));
    QTRY_COMPARE(firstList->count(), 4);

    // Onto the strip: a pane of their own.
    rows.reset(playlistRowsMime(first, {1, 2}));
    QDragEnterEvent again(QPoint(5, 5), Qt::MoveAction, rows.get(), Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(second, &again);
    QVERIFY(newPaneStrip()->isVisible());
    QVERIFY(dropOn(newPaneStrip(), rows.get(), Qt::MoveAction));
    QCOMPARE(mWall->paneCount(), 3);
    QCOMPARE(mWall->panes()[2]->playlist(), (QList<QUrl>{b, c}));
    QCOMPARE(first->playlist(), (QList<QUrl>{a, a}));
    QTRY_VERIFY(!newPaneStrip()->isVisible());

    // All of a pane's videos dragged away close it, window and all, without
    // pulling the list out from under the drag that began in it.
    QPointer<VideoPane> emptied = first;
    QPointer<QWidget> window = firstList->window();
    rows.reset(playlistRowsMime(first, {0, 1}));
    QVERIFY(dropOn(second->findChild<QVideoWidget *>(), rows.get(), Qt::MoveAction));
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(second->playlist(), (QList<QUrl>{b, a, a, a}));
    QVERIFY(emptied);
    QVERIFY(!emptied->isVisible());
    QTRY_VERIFY(!emptied);
    QVERIFY(!window);
    QCOMPARE(mWall->findChildren<VideoPane *>().size(), 2);
}

void VideoWallTest::dragWithMouse(QWidget *from, const QPoint &press, QWidget *to, const QPoint &release, const std::function<void()> &midway, QWidget *via)
{
    QWindow *sourceWindow = from->window()->windowHandle();
    QWindow *targetWindow = to->window()->windowHandle();
    const QPoint start = from->mapTo(from->window(), press);
    // Worked out when needed: the wall's layout can change during a drag.
    const auto end = [to, release] {
        return to->mapTo(to->window(), release.x() < 0 ? to->rect().center() : release);
    };
    QTest::mousePress(sourceWindow, Qt::LeftButton, Qt::NoModifier, start);
    // From the first move on, the drag runs an event loop of its own; the
    // rest of the gesture is fed into that loop.
    if (via)
        QTimer::singleShot(250, this, [via] {
            QTest::mouseMove(via->window()->windowHandle(), via->mapTo(via->window(), via->rect().center()));
        });
    QTimer::singleShot(500, this, [targetWindow, end] {
        QTest::mouseMove(targetWindow, end() - QPoint(5, 5));
    });
    QTimer::singleShot(700, this, [targetWindow, end] {
        QTest::mouseMove(targetWindow, end());
    });
    QTimer::singleShot(900, this, [midway] {
        if (midway)
            midway();
    });
    QTimer::singleShot(1200, this, [targetWindow, end] {
        QTest::mouseRelease(targetWindow, Qt::LeftButton, Qt::NoModifier, end());
    });
    QTest::mouseMove(sourceWindow, start + QPoint(0, QApplication::startDragDistance() + 4));
    // Everything queued has run, drag or no drag.
    QTest::qWait(1400);
}

void VideoWallTest::mouseDragsRunTheRealMachinery()
{
    // A Wayland compositor starts a drag only for a press it delivered itself.
    if (QGuiApplication::platformName() != QLatin1String("xcb"))
        QSKIP("Drags driven by synthesized mouse events need X11");
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    first->setPlaylist({a, b, c}, 0);
    first->showPlaylist();
    auto panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    // Over the browser, clear of both panes.
    panel->move(mWindow->mapToGlobal(QPoint(10, 120)));
    panel->resize(420, 420);
    QTest::qWait(300);
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    const auto rowCentre = [list](int row) {
        return list->visualItemRect(list->item(row)).center();
    };
    const auto clickRow = [&](int row) {
        QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, rowCentre(row));
    };
    QWidget *strip = newPaneStrip();

    // A row dragged within its list still changes places.
    clickRow(0);
    dragWithMouse(list->viewport(), rowCentre(0), list->viewport(), QPoint(rowCentre(2).x(), list->visualItemRect(list->item(2)).bottom() - 1));
    QTRY_COMPARE(first->playlist(), (QList<QUrl>{b, c, a}));
    QCOMPARE(first->url(), a);
    QCOMPARE(mWall->paneCount(), 2);

    // Dragged onto another pane's video, it moves there; the strip for a
    // new pane shows while the drag is under way and goes when it ends.
    bool stripShown = false;
    clickRow(0);
    auto surface = second->findChild<QVideoWidget *>();
    dragWithMouse(list->viewport(), rowCentre(0), surface, surface->rect().center(), [&] {
        stripShown = strip->isVisible();
    });
    QTRY_COMPARE(second->playlist(), (QList<QUrl>{b, b}));
    QCOMPARE(first->playlist(), (QList<QUrl>{c, a}));
    QVERIFY(stripShown);
    QTRY_VERIFY(!strip->isVisible());

    // Dragged onto the strip, which shows once the drag is over the wall,
    // it gets a pane of its own.
    QVERIFY(!strip->isVisible());
    clickRow(0);
    dragWithMouse(list->viewport(), rowCentre(0), strip, QPoint(-1, -1), {}, second);
    QTRY_COMPARE(mWall->paneCount(), 3);
    QCOMPARE(mWall->panes()[2]->playlist(), (QList<QUrl>{c}));
    QCOMPARE(first->playlist(), (QList<QUrl>{a}));
    QTRY_VERIFY(!strip->isVisible());

    // The last row dragged away closes the pane and this window, whose list
    // the drag started in, without a crash.
    QPointer<VideoPane> emptied = first;
    QPointer<QDialog> window = panel;
    clickRow(0);
    surface = second->findChild<QVideoWidget *>();
    dragWithMouse(list->viewport(), rowCentre(0), surface, surface->rect().center());
    QTRY_COMPARE(mWall->paneCount(), 2);
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b, a}));
    QTRY_VERIFY(!emptied);
    QVERIFY(!window);

    // Videos dragged out of the browser land on the strip the same way.
    auto browser = mWindow->findChild<BrowseMainPage *>();
    auto view = browser->thumbnailView();
    mWall->addUrls({a, a});
    QCOMPARE(mWall->paneCount(), 4);
    selectInBrowser({a.fileName(), b.fileName()});
    QModelIndex dragged;
    for (int row = 0; row < view->model()->rowCount(); ++row)
        if (view->model()->index(row, 0).data().toString() == a.fileName())
            dragged = view->model()->index(row, 0);
    QVERIFY(dragged.isValid());
    view->scrollTo(dragged);
    // Onto a pane they queue behind what it plays, each video once.
    stripShown = false;
    VideoPane *target = mWall->panes().first();
    const QList<QUrl> before = target->playlist();
    surface = target->findChild<QVideoWidget *>();
    dragWithMouse(view->viewport(), view->visualRect(dragged).center(), surface, surface->rect().center(), [&] {
        stripShown = strip->isVisible();
    });
    QVERIFY(stripShown);
    QTRY_COMPARE(target->playlist(), (before + QList<QUrl>{a, b}));
    QCOMPARE(mWall->paneCount(), 4);
    QTRY_VERIFY(!strip->isVisible());
    // Onto the strip they open the fifth pane, which four panes left no
    // other place to drop for.
    selectInBrowser({a.fileName(), b.fileName()});
    dragWithMouse(view->viewport(), view->visualRect(dragged).center(), strip, QPoint(-1, -1));
    QTRY_COMPARE(mWall->paneCount(), 5);
    QCOMPARE(mWall->panes()[4]->playlist(), (QList<QUrl>{a, b}));
    QTRY_VERIFY(!strip->isVisible());
}

void VideoWallTest::moveKeysActOncePerPressAndFromTheSearchField()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    // A held chord must not send video after video.
    for (int number = 1; number <= VideoWallPage::MaxPaneCount; ++number)
        QVERIFY(!mWindow->actionCollection()->action(QStringLiteral("wall_move_video_%1").arg(number))->autoRepeat());

    // The playlist window opens with the keyboard in its search field and
    // the playing video selected: Alt+2 sends that video to pane 2 and types
    // nothing.
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    first->setPlaylist({a, b, c}, 1);
    first->showPlaylist();
    auto panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    auto filter = panel->findChild<QLineEdit *>(QStringLiteral("playlistFilter"));
    QTRY_VERIFY(filter->hasFocus());
    QTest::keyClick(filter, Qt::Key_2, Qt::AltModifier);
    QTRY_COMPARE(first->playlist(), (QList<QUrl>{a, c}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b}));
    QVERIFY2(filter->text().isEmpty(), qPrintable(filter->text()));
    // Held down, the key moves nothing more.
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    list->item(0)->setSelected(true);
    QKeyEvent repeat(QEvent::KeyPress, Qt::Key_2, Qt::AltModifier, QStringLiteral("2"), true);
    QApplication::sendEvent(filter, &repeat);
    QTest::qWait(200);
    QCOMPARE(first->playlist().size(), 2);
    QVERIFY(filter->text().isEmpty());
    // Digits without Alt are still typed into the search.
    QTest::keyClick(filter, Qt::Key_2);
    QCOMPARE(filter->text(), QStringLiteral("2"));
}

void VideoWallTest::stripKeepsOutOfReordersAndAMaximizedPane()
{
    QWidget *strip = newPaneStrip();
    VideoPane *first = mWall->panes()[0];
    first->setPlaylist({mUrls[0], mUrls[1], mSilentUrl});
    std::unique_ptr<QMimeData> rows(playlistRowsMime(first, {1}));
    QVERIFY(rows);
    auto list = first->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    const auto enter = [&rows](QWidget *widget) {
        QDragEnterEvent event(widget->rect().center(), Qt::MoveAction, rows.get(), Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(widget, &event);
    };
    // Rows dragged about inside their playlist window leave the wall alone;
    // the strip comes once they are dragged over the main window.
    enter(list->viewport());
    QVERIFY(!strip->isVisible());
    enter(mWall->panes()[1]);
    QVERIFY(strip->isVisible());
    QDragLeaveEvent leave;
    QApplication::sendEvent(mWall->panes()[1], &leave);
    QTRY_VERIFY(!strip->isVisible());

    // With one pane maximized a new pane would open out of sight.
    mWall->toggleEnlargedPane(1);
    QVERIFY(mWall->isEnlarged());
    enter(first);
    QVERIFY(!strip->isVisible());
    mWall->restoreGrid();
    enter(mWall->panes()[1]);
    QVERIFY(strip->isVisible());
}

void VideoWallTest::movingManyRowsChangesThePlaylistOnce()
{
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    QList<QUrl> many;
    for (int i = 0; i < 300; ++i)
        many.append(mUrls[i % 2]);
    many[250] = mSilentUrl;
    first->setPlaylist(many, 100);
    first->showPlaylist();
    QList<int> rows;
    for (int i = 50; i < 250; ++i)
        rows.append(i);
    QSignalSpy changed(first, &VideoPane::playlistChanged);
    QSignalSpy tracks(first, &VideoPane::currentTrackChanged);
    QVERIFY(mWall->moveEntries(first, rows, second));
    // One change for the window to redraw from, not one per row.
    QCOMPARE(changed.size(), 1);
    QCOMPARE(tracks.size(), 1);
    QCOMPARE(first->playlist().size(), 100);
    QCOMPARE(second->playlist().size(), 201);
    QCOMPARE(first->findChild<QListWidget *>(QStringLiteral("playlistTracks"))->count(), 100);
    // The playing video went along; the first one after the gap plays.
    QCOMPARE(first->currentIndex(), 50);
    QCOMPARE(first->url(), mSilentUrl);

    // Rows before the playing one: it keeps playing, renumbered. Rows named
    // twice or out of order count once.
    first->selectTrack(60);
    changed.clear();
    tracks.clear();
    QVERIFY(mWall->moveEntries(first, {99, 0, 2, 1, 2}, second));
    QCOMPARE(changed.size(), 1);
    QCOMPARE(tracks.size(), 0);
    QCOMPARE(first->currentIndex(), 57);
    QCOMPARE(first->playlist().size(), 96);

    // Shuffled, what plays next is the next in the shuffled order, and the
    // round still reaches every video that is left exactly once.
    first->setShuffle(true);
    const int playing = first->currentIndex();
    rows.clear();
    for (int i = playing - 20; i < playing + 20; ++i)
        rows.append(i);
    tracks.clear();
    QVERIFY(mWall->moveEntries(first, rows, second));
    QCOMPARE(tracks.size(), 1);
    QCOMPARE(first->playlist().size(), 56);
    QSet<int> visited{first->currentIndex()};
    while (first->canGoNext()) {
        first->nextTrack();
        QVERIFY(!visited.contains(first->currentIndex()));
        visited.insert(first->currentIndex());
    }
    QCOMPARE(visited.size(), 56);
}

void VideoWallTest::selectionStaysWithItsVideos()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    first->setPlaylist({a, b, c, a, b, c}, 0);
    first->showPlaylist();
    auto panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    auto count = panel->findChild<KSqueezedTextLabel *>(QStringLiteral("playlistCount"));
    auto moveTo = panel->findChild<QToolButton *>(QStringLiteral("playlistMoveTo"));
    auto filter = panel->findChild<QLineEdit *>(QStringLiteral("playlistFilter"));
    QVERIFY(list && count && moveTo && filter);
    const auto selectedRows = [list] {
        QList<int> rows;
        for (int row = 0; row < list->count(); ++row)
            if (list->item(row)->isSelected())
                rows.append(row);
        return rows;
    };
    list->clearSelection();
    list->item(1)->setSelected(true);
    list->item(2)->setSelected(true);
    list->setFocus();
    // The line under the list says what the keys would act on.
    QVERIFY2(count->fullText().startsWith(QStringLiteral("2 of 6 selected")), qPrintable(count->fullText()));
    const QString screenshots = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshots.isEmpty()) {
        QTest::qWait(300);
        QVERIFY(panel->grab().save(screenshots + QStringLiteral("/playlist-selected-count.png")));
    }
    QTest::keyClick(list, Qt::Key_2, Qt::AltModifier);
    QTRY_COMPARE(first->playlist(), (QList<QUrl>{a, a, b, c}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b, c}));
    // The videos took their selection along. Left behind on rows 1 and 2,
    // it would hand the next key two videos that nobody chose.
    QCOMPARE(selectedRows(), QList<int>());
    QVERIFY(!moveTo->isEnabled());
    QVERIFY2(count->fullText().startsWith(QStringLiteral("4 videos")), qPrintable(count->fullText()));
    QTest::keyClick(list, Qt::Key_2, Qt::AltModifier);
    QTest::qWait(200);
    QCOMPARE(first->playlist().size(), 4);

    // Videos that arrive or leave above a selected one do not shift the
    // selection onto its neighbour either.
    list->item(2)->setSelected(true);
    first->insertUrls(0, {c});
    QCOMPARE(selectedRows(), QList<int>{3});
    QVERIFY(list->item(3)->text().endsWith(b.fileName()));
    first->removeTracks({0, 1});
    QCOMPARE(selectedRows(), QList<int>{1});
    QVERIFY(list->item(1)->text().endsWith(b.fileName()));
    // Another playlist altogether has none of it.
    first->setPlaylist({a, b, c}, 0);
    QCOMPARE(selectedRows(), QList<int>());

    // Searching, the count is of what shows.
    filter->setText(b.fileName());
    list->item(1)->setSelected(true);
    QVERIFY2(count->fullText().startsWith(QStringLiteral("1 selected of the 1 shown")), qPrintable(count->fullText()));
}

void VideoWallTest::aMoveCanBeUndone()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    auto undo = mWindow->actionCollection()->action(QStringLiteral("wall_undo"));
    first->setPlaylist({a, b, c}, 1);
    QTRY_VERIFY_WITH_TIMEOUT(first->player()->position() > 300, 10000);
    QVERIFY(!undo->isEnabled());

    // The playing video sent to another pane by a slip of the hand: Undo
    // puts it back on its row, playing, and takes it out of the other
    // playlist.
    mWall->selectAudioNumber(1);
    mWindow->actionCollection()->action(QStringLiteral("wall_move_video_2"))->trigger();
    QCOMPARE(first->playlist(), (QList<QUrl>{a, c}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b}));
    QVERIFY(undo->isEnabled());
    undo->trigger();
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b, c}));
    QCOMPARE(first->currentIndex(), 1);
    QCOMPARE(first->url(), b);
    QCOMPARE(second->playlist(), (QList<QUrl>{b}));
    QCOMPARE(wallStatus(), QStringLiteral("Undo: moved 1 video back to pane 1."));
    QVERIFY(!undo->isEnabled());
    QTRY_COMPARE_WITH_TIMEOUT(first->player()->playbackState(), QMediaPlayer::PlayingState, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(first->player()->position() > 300, 10000);

    // A single looping video that got a queue repeats the playlist instead;
    // alone again after Undo, it loops again. A repeat mode chosen after
    // the move stays as chosen.
    second->setRepeatMode(VideoPane::RepeatOne);
    QVERIFY(mWall->moveEntries(first, {0}, second));
    QCOMPARE(second->repeatMode(), VideoPane::RepeatPlaylist);
    first->setRepeatMode(VideoPane::RepeatPlaylist);
    mWall->undo();
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b, c}));
    QCOMPARE(second->repeatMode(), VideoPane::RepeatOne);
    QCOMPARE(first->repeatMode(), VideoPane::RepeatPlaylist);
    first->setRepeatMode(VideoPane::NoRepeat);
    second->setRepeatMode(VideoPane::NoRepeat);

    // Rows that were apart go back apart, out of the middle of the other
    // playlist.
    second->setPlaylist({b, a, b, a}, 0);
    QVERIFY(mWall->moveEntries(second, {1, 3}, first, 1));
    QCOMPARE(first->playlist(), (QList<QUrl>{a, a, a, b, c}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b}));
    mWall->undo();
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b, c}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, a, b, a}));

    // The pane a move opened closes again.
    QVERIFY(mWall->moveEntries(first, {0, 2}, nullptr));
    QCOMPARE(mWall->paneCount(), 3);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b, c}));

    // The pane a move emptied and closed opens again, where it was.
    first->setPlaylist({c}, 0);
    QVERIFY(mWall->moveEntries(first, {0}, second));
    QCOMPARE(mWall->paneCount(), 1);
    QVERIFY(undo->isEnabled());
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->panes()[1], second);
    first = mWall->panes()[0];
    QCOMPARE(first->playlist(), (QList<QUrl>{c}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, a, b, a}));
    // It was playing when it closed, and plays again.
    QTRY_COMPARE_WITH_TIMEOUT(first->player()->playbackState(), QMediaPlayer::PlayingState, 10000);

    // Once either playlist has changed, the move cannot be taken back any
    // more, and Undo shows that by going grey.
    first->setPlaylist({a, b, c}, 0);
    QVERIFY(mWall->moveEntries(first, {2}, second));
    QVERIFY(undo->isEnabled());
    second->appendUrls({c});
    QTRY_VERIFY(!undo->isEnabled());
    mWall->undo();
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b}));
    QCOMPARE(second->playlist().size(), 6);

    // Shuffled, the video that went and came back is where it was in the
    // round, with all the others still to come. Put back at random it could
    // come last, and the round would end with videos unplayed.
    first->setPlaylist({a, b, c}, 0);
    second->setPlaylist({b}, 0);
    first->setShuffle(true);
    QVERIFY(mWall->moveEntries(first, {0}, second));
    mWall->undo();
    QCOMPARE(first->currentIndex(), 0);
    QSet<int> round{first->currentIndex()};
    while (first->canGoNext() && round.size() < 5) {
        first->nextTrack();
        round.insert(first->currentIndex());
    }
    QCOMPARE(round.size(), 3);
    first->setShuffle(false);

    // A video put on since the move stays on: Undo only returns the moved
    // one to the list. How the other pane was set to repeat since stays too.
    first->setPlaylist({a, b, c}, 0);
    second->setPlaylist({b, c}, 0);
    second->setRepeatMode(VideoPane::RepeatOne);
    QVERIFY(mWall->moveEntries(first, {0}, second));
    QCOMPARE(second->repeatMode(), VideoPane::RepeatOne);
    first->selectTrack(1);
    second->setRepeatMode(VideoPane::RepeatPlaylist);
    mWall->undo();
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b, c}));
    QCOMPARE(first->currentIndex(), 2);
    QCOMPARE(first->url(), c);
    QCOMPARE(second->repeatMode(), VideoPane::RepeatPlaylist);
    second->setRepeatMode(VideoPane::NoRepeat);

    // A pane the move opened, given the sound and then closed by Undo, hands
    // the sound back with the video.
    first->setPlaylist({a, b, c}, 0);
    QVERIFY(mWall->moveEntries(first, {1}, nullptr));
    QCOMPARE(mWall->paneCount(), 3);
    mWall->selectAudioNumber(3);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->audioPane(), first);

    // A file renamed in a pane that had no part in the move leaves the move
    // as undoable as it was.
    mWall->addUrls({mUnreadableUrl});
    QCOMPARE(mWall->paneCount(), 3);
    QVERIFY(mWall->moveEntries(first, {1}, second));
    QVERIFY(undo->isEnabled());
    mWall->relocate({{mUnreadableUrl, QUrl::fromLocalFile(mFixtures.filePath(QStringLiteral("another-folder/renamed.mp4")))}});
    QVERIFY(undo->isEnabled());
    mWall->undo();
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b, c}));

    // The pane a move closed needs a space to come back to. On a full wall
    // Undo says so, and that closing a pane now would take its place.
    mWall->addUrls({a, a});
    first->setPlaylist({c}, 0);
    QVERIFY(mWall->moveEntries(first, {0}, second));
    mWall->addUrls({a, a});
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    QVERIFY2(wallStatus().contains(QStringLiteral("Closing a pane creates a new Undo step")), qPrintable(wallStatus()));
    QVERIFY(undo->isEnabled());
}

void VideoWallTest::aMoveTakesOverUndo()
{
    // Pane 1 plays A with C queued, pane 2 plays B. Pane 2 is replaced by A,
    // then C moves into the replacement. Undoing the replacement now would
    // delete the pane that C went to, and C with it.
    const QUrl a = mUrls[0], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaylist({a, c}, 0);
    mWall->setSelectedBrowserUrl(a);
    QTimer::singleShot(0, this, [] {
        auto menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        QVERIFY(menu);
        const auto close = qScopeGuard([menu] {
            menu->hide();
        });
        for (QAction *action : menu->actions())
            if (menuText(action) == QStringLiteral("Replace with selected browser video")) {
                menu->hide();
                action->trigger();
                return;
            }
        QFAIL("The pane menu has no Replace entry");
    });
    Q_EMIT second->contextMenuRequested(second->mapToGlobal(second->rect().center()));
    QCOMPARE(mWall->paneCount(), 2);
    VideoPane *replacement = mWall->panes()[1];
    QCOMPARE(replacement->url(), a);
    QVERIFY(mWall->moveEntries(first, {1}, replacement));
    QCOMPARE(replacement->playlist(), (QList<QUrl>{a, c}));
    mWall->undo();
    // The move is what was undone: every video is still on the wall.
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->panes()[0]->playlist(), (QList<QUrl>{a, c}));
    QCOMPARE(mWall->panes()[1]->playlist(), (QList<QUrl>{a}));

    // A pane closed after a move is what Undo brings back, the moved video
    // in it.
    QVERIFY(mWall->moveEntries(mWall->panes()[0], {1}, mWall->panes()[1]));
    Q_EMIT mWall->panes()[1]->closeRequested();
    QCOMPARE(mWall->paneCount(), 1);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->panes()[0]->playlist(), (QList<QUrl>{a}));
    QCOMPARE(mWall->panes()[1]->playlist(), (QList<QUrl>{a, c}));
    // As it was: playing.
    QTRY_COMPARE_WITH_TIMEOUT(mWall->panes()[1]->player()->playbackState(), QMediaPlayer::PlayingState, 10000);
}

void VideoWallTest::staleRowsAreNotMoved()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    // The same video twice: its name does not tell the two rows apart.
    first->setPlaylist({a, a, c}, 1);
    std::unique_ptr<QMimeData> rows(playlistRowsMime(first, {1}));
    QVERIFY(rows);
    first->insertUrls(0, {a});
    QVERIFY(dropOn(second->findChild<QVideoWidget *>(), rows.get(), Qt::MoveAction));
    QCOMPARE(first->playlist(), (QList<QUrl>{a, a, a, c}));
    QCOMPARE(first->currentIndex(), 2);
    QCOMPARE(second->playlist(), (QList<QUrl>{b}));
    QVERIFY2(wallStatus().contains(QStringLiteral("changed while")), qPrintable(wallStatus()));

    // A menu opened on one state of the playlist does not act on another.
    auto panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel);
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    QMenu *targets = panel->findChild<QToolButton *>(QStringLiteral("playlistMoveTo"))->menu();
    list->clearSelection();
    list->item(3)->setSelected(true);
    Q_EMIT targets->aboutToShow();
    QAction *toSecond = targets->findChild<QAction *>(QStringLiteral("moveToPane2"));
    QVERIFY(toSecond);
    first->insertUrls(0, {b});
    toSecond->trigger();
    QTRY_VERIFY2(wallStatus().contains(QStringLiteral("changed in the meantime")), qPrintable(wallStatus()));
    QCOMPARE(first->playlist(), (QList<QUrl>{b, a, a, a, c}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b}));

    // Nor does it reach for a pane that has closed since.
    Q_EMIT targets->aboutToShow();
    toSecond = targets->findChild<QAction *>(QStringLiteral("moveToPane2"));
    QVERIFY(toSecond);
    Q_EMIT second->closeRequested();
    QCOMPARE(mWall->paneCount(), 1);
    toSecond->trigger();
    QTest::qWait(200);
    QCOMPARE(mWall->paneCount(), 1);
    QCOMPARE(first->playlist().size(), 5);
}

void VideoWallTest::repeatingPlaylistStartsOverWhenItsLastVideoLeaves()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    // On repeat, the first video follows the last, also when the last one is
    // taken away while it plays.
    first->setPlaylist({a, b, c}, 2);
    first->setRepeatMode(VideoPane::RepeatPlaylist);
    QVERIFY(mWall->moveEntries(first, {2}, second));
    QCOMPARE(first->playlist(), (QList<QUrl>{a, b}));
    QCOMPARE(first->currentIndex(), 0);
    // Played once through, nothing follows the last video: the one before it
    // takes the screen.
    first->setPlaylist({a, b, c}, 2);
    first->setRepeatMode(VideoPane::NoRepeat);
    QVERIFY(mWall->moveEntries(first, {2}, second));
    QCOMPARE(first->currentIndex(), 1);

    // Shuffled and on repeat, a new round begins, which reaches every video
    // that is left once.
    QList<QUrl> many;
    for (int i = 0; i < 12; ++i)
        many.append(mUrls[i % 2]);
    first->setPlaylist(many, 0);
    first->setRepeatMode(VideoPane::RepeatPlaylist);
    first->setShuffle(true);
    for (int i = 0; i < 11; ++i)
        first->nextTrack();
    QVERIFY(mWall->moveEntries(first, {first->currentIndex()}, second));
    QCOMPARE(first->playlist().size(), 11);
    QSet<int> visited{first->currentIndex()};
    for (int i = 0; i < 10; ++i) {
        first->nextTrack();
        QVERIFY(!visited.contains(first->currentIndex()));
        visited.insert(first->currentIndex());
    }
    QCOMPARE(visited.size(), 11);
}

void VideoWallTest::moveKeysWorkFromEveryControlOfThePlaylistWindow()
{
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    first->setPlaylist({a, b, c}, 0);
    first->showPlaylist();
    auto panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    // With the keyboard on a button, the keys still mean the selected rows.
    list->clearSelection();
    list->item(1)->setSelected(true);
    auto next = panel->findChild<QToolButton *>(QStringLiteral("playlistNext"));
    next->setFocus();
    QTRY_VERIFY(next->hasFocus());
    pressOnFocus(Qt::Key_2, Qt::AltModifier);
    QTRY_COMPARE(first->playlist(), (QList<QUrl>{a, c}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b}));
    QCOMPARE(first->currentIndex(), 0);
    list->item(1)->setSelected(true);
    auto locate = panel->findChild<QPushButton *>(QStringLiteral("playlistLocateCurrent"));
    locate->setFocus();
    QTRY_VERIFY(locate->hasFocus());
    pressOnFocus(Qt::Key_2, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(first->playlist(), (QList<QUrl>{a}));
    QCOMPARE(second->playlist(), (QList<QUrl>{b, b, c}));
}

void VideoWallTest::closingTheSourceOfARowDragIsSafe()
{
    // A Wayland compositor starts a drag only for a press it delivered itself.
    if (QGuiApplication::platformName() != QLatin1String("xcb"))
        QSKIP("Drags driven by synthesized mouse events need X11");
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    first->setPlaylist({a, b, c}, 0);
    first->showPlaylist();
    QPointer<QDialog> panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    panel->move(mWindow->mapToGlobal(QPoint(10, 120)));
    panel->resize(420, 420);
    QTest::qWait(300);
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    const QPoint firstRow = list->visualItemRect(list->item(0)).center();
    auto surface = second->findChild<QVideoWidget *>();

    // The playlist window closed while one of its rows is in the air. The
    // drag runs inside the window's list: the window goes once it is over.
    bool hidden = false;
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, firstRow);
    dragWithMouse(list->viewport(), firstRow, surface, surface->rect().center(), [&] {
        panel->close();
        hidden = panel && !panel->isVisible();
    });
    QVERIFY(hidden);
    QTRY_VERIFY(!panel);
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(first->playlist().size() + second->playlist().size(), 4);

    // The pane itself closed in the middle of such a drag. It leaves the
    // wall at once and is deleted after the drop, which finds no pane to
    // take the row from; Undo has the pane as it was.
    const QList<QUrl> playlist = first->playlist();
    first->showPlaylist();
    panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    panel->move(mWindow->mapToGlobal(QPoint(10, 120)));
    panel->resize(420, 420);
    QTest::qWait(300);
    list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    const QList<QUrl> other = second->playlist();
    QPointer<VideoPane> closed = first;
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, firstRow);
    dragWithMouse(list->viewport(), firstRow, surface, surface->rect().center(), [&] {
        Q_EMIT first->closeRequested();
    });
    QTRY_VERIFY(!closed);
    QVERIFY(!panel);
    QCOMPARE(mWall->paneCount(), 1);
    QCOMPARE(second->playlist(), other);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(mWall->panes()[0]->playlist(), playlist);

    // The wall replaced while a row of the maximized pane is in the air.
    // That pane lives on until the drop, but is no longer the maximized
    // one: as such it would keep every new pane hidden.
    first = mWall->panes()[0];
    first->setPlaylist({a, b, c}, 0);
    first->showPlaylist();
    panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    panel->move(mWindow->mapToGlobal(QPoint(10, 120)));
    panel->resize(420, 420);
    mWall->toggleEnlargedPane(1);
    QVERIFY(mWall->isEnlarged());
    QTest::qWait(300);
    panel->raise();
    panel->activateWindow();
    list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    QTRY_COMPARE(list->count(), 3);
    closed = first;
    bool dragging = false;
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, firstRow);
    dragWithMouse(list->viewport(), firstRow, list->viewport(), list->visualItemRect(list->item(2)).center(), [&] {
        dragging = first->dragsRows();
        mWall->splitIntoPanes({a, b, c, a, b}, 5);
    });
    QVERIFY(dragging);
    QTRY_VERIFY(!closed);
    QCOMPARE(mWall->paneCount(), 5);
    QVERIFY(!mWall->isEnlarged());
    for (VideoPane *pane : mWall->panes())
        QVERIFY(pane->isVisible());
}

void VideoWallTest::droppedFilesAreNeverMoved()
{
    // A file manager's drag with Shift held proposes to move the files. The
    // wall only plays them: it answers with a copy, and turns away a source
    // that offers files for moving and nothing else.
    QMimeData video;
    video.setUrls({mUrls[1]});
    const auto drop = [&video](QWidget *target, Qt::DropActions offered, Qt::KeyboardModifiers modifiers) {
        const QPoint where = target->rect().center();
        QDragEnterEvent enter(where, offered, &video, Qt::LeftButton, modifiers);
        QApplication::sendEvent(target, &enter);
        if (!enter.isAccepted())
            return Qt::IgnoreAction;
        QDropEvent event(QPointF(where), offered, &video, Qt::LeftButton, modifiers);
        QApplication::sendEvent(target, &event);
        return event.isAccepted() ? event.dropAction() : Qt::IgnoreAction;
    };
    VideoPane *first = mWall->panes()[0];
    auto surface = first->findChild<QVideoWidget *>();
    QCOMPARE(drop(surface, Qt::CopyAction | Qt::MoveAction, Qt::ShiftModifier), Qt::CopyAction);
    QCOMPARE(first->playlist().size(), 2);
    QCOMPARE(drop(surface, Qt::MoveAction, Qt::NoModifier), Qt::IgnoreAction);
    QCOMPARE(first->playlist().size(), 2);
    QCOMPARE(drop(surface, Qt::LinkAction, Qt::NoModifier), Qt::LinkAction);
    QCOMPARE(first->playlist().size(), 3);
    // The same in a playlist window and on the strip for a new pane.
    first->showPlaylist();
    auto list = first->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    QVERIFY(list && QTest::qWaitForWindowExposed(list->window()));
    QCOMPARE(drop(list->viewport(), Qt::CopyAction | Qt::MoveAction, Qt::ShiftModifier), Qt::CopyAction);
    QCOMPARE(first->playlist().size(), 4);
    QCOMPARE(drop(list->viewport(), Qt::MoveAction, Qt::NoModifier), Qt::IgnoreAction);
    // A drag that nothing here would take brings no strip either.
    QDragEnterEvent moveOnly(QPoint(5, 5), Qt::MoveAction, &video, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(mWall->panes()[1], &moveOnly);
    QVERIFY(!newPaneStrip()->isVisible());
    QDragEnterEvent show(QPoint(5, 5), Qt::CopyAction, &video, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(mWall->panes()[1], &show);
    QVERIFY(newPaneStrip()->isVisible());
    // On the way across the strip the answer is the same as on arrival.
    QDragMoveEvent across(newPaneStrip()->rect().center(), Qt::CopyAction | Qt::MoveAction, &video, Qt::LeftButton, Qt::ShiftModifier);
    QApplication::sendEvent(newPaneStrip(), &across);
    QVERIFY(across.isAccepted());
    QCOMPARE(across.dropAction(), Qt::CopyAction);
    QCOMPARE(drop(newPaneStrip(), Qt::CopyAction | Qt::MoveAction, Qt::ShiftModifier), Qt::CopyAction);
    QCOMPARE(mWall->paneCount(), 3);
    QCOMPARE(drop(newPaneStrip(), Qt::MoveAction, Qt::NoModifier), Qt::IgnoreAction);
    QCOMPARE(mWall->paneCount(), 3);
}

void VideoWallTest::slowFoldersKeepTheirNoticeAndAHiddenWallQuiet()
{
    // A disk that takes its time: the test holds the listing back.
    VideoWallPage::FoldersListed release;
    QList<QUrl> asked;
    mWall->setFolderExpander([&](const QList<QUrl> &urls, QObject *, const VideoWallPage::FoldersListed &done) {
        asked = urls;
        release = done;
    });
    const QUrl folder = QUrl::fromLocalFile(splitFolder(QStringLiteral("three")));
    QList<QUrl> parts;
    for (int i = 1; i <= 3; ++i)
        parts.append(QUrl::fromLocalFile(splitFolder(QStringLiteral("three")) + QStringLiteral("/part-%1.mp4").arg(i)));
    mWall->clear();
    mWall->addUrls({folder});
    QCOMPARE(asked, (QList<QUrl>{folder}));
    QVERIFY2(wallStatus().startsWith(QStringLiteral("Looking for the videos in 1 folder")), qPrintable(wallStatus()));
    // Other notices give way after six seconds. This one says what is still
    // going on.
    QTest::qWait(6500);
    QVERIFY2(wallStatus().startsWith(QStringLiteral("Looking for the videos in 1 folder")), qPrintable(wallStatus()));

    // The wall left for Browse in the meantime: what arrives late does not
    // start playing behind it.
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(!mWall->isVisible());
    release({parts}, {});
    QCOMPARE(mWall->paneCount(), 1);
    QPointer<VideoPane> pane = mWall->panes().first();
    QCOMPARE(pane->playlist(), parts);
    QVERIFY(pane->isSuspended());
    QTest::qWait(600);
    QVERIFY(pane->player()->playbackState() != QMediaPlayer::PlayingState);
    mWindow->actionCollection()->action(QStringLiteral("video_wall"))->trigger();
    QTRY_VERIFY(mWall->isVisible());
    QVERIFY2(!wallStatus().startsWith(QStringLiteral("Looking for")), qPrintable(wallStatus()));

    // A pane closed before its folder was read gets nothing, and the wall
    // says so.
    mWall->appendToPane(pane, {folder});
    QVERIFY2(wallStatus().startsWith(QStringLiteral("Looking for")), qPrintable(wallStatus()));
    Q_EMIT pane->closeRequested();
    QCOMPARE(mWall->paneCount(), 0);
    release({parts}, {});
    QVERIFY2(wallStatus().contains(QStringLiteral("closed before its videos were found")), qPrintable(wallStatus()));
    QCOMPARE(mWall->paneCount(), 0);
}

void VideoWallTest::addAndAdvanceWaitsForWhatWasAdded()
{
    // An empty folder among the files of the browsed folder.
    const QString nothing = QStringLiteral("aaa-nothing-here");
    QVERIFY(QDir().mkpath(mFixtures.filePath(nothing)));
    const auto remove = qScopeGuard([&] {
        QDir(mFixtures.filePath(nothing)).removeRecursively();
    });
    auto view = mWindow->findChild<BrowseMainPage *>()->thumbnailView();
    auto advance = mWindow->actionCollection()->action(QStringLiteral("wall_add_advance"));
    const auto choose = [&](const QString &name) {
        selectInBrowser({name});
        for (int row = 0; row < view->model()->rowCount(); ++row)
            if (view->model()->index(row, 0).data().toString() == name)
                view->selectionModel()->setCurrentIndex(view->model()->index(row, 0), QItemSelectionModel::NoUpdate);
        return view->currentIndex();
    };
    // Nothing was added: the selection stays where it is.
    const QModelIndex empty = choose(nothing);
    QCOMPARE(empty.data().toString(), nothing);
    QTRY_VERIFY(advance->isEnabled());
    advance->trigger();
    QTRY_VERIFY2(wallStatus().contains(QStringLiteral("1 folder has no videos")), qPrintable(wallStatus()));
    QTest::qWait(200);
    QCOMPARE(mWall->paneCount(), 2);
    QCOMPARE(view->currentIndex().data().toString(), nothing);

    // A folder with a video in it: once its pane is there, the selection
    // moves on to the next video.
    const QModelIndex filled = choose(QStringLiteral("another-folder"));
    QCOMPARE(filled.data().toString(), QStringLiteral("another-folder"));
    advance->trigger();
    QTRY_COMPARE_WITH_TIMEOUT(mWall->paneCount(), 3, 10000);
    QTRY_VERIFY2(view->currentIndex().data().toString().endsWith(QStringLiteral(".mp4")), qPrintable(view->currentIndex().data().toString()));
    QVERIFY(view->currentIndex().row() > filled.row());

    // A folder still being read when something else is added: that is not
    // the folder's answer and moves nothing on. Nor does the folder's own,
    // once the selection has gone elsewhere. The test holds the listing back.
    VideoWallPage::FoldersListed release;
    mWall->setFolderExpander([&release](const QList<QUrl> &, QObject *, const VideoWallPage::FoldersListed &done) {
        release = done;
    });
    choose(QStringLiteral("another-folder"));
    advance->trigger();
    QVERIFY(release);
    const QModelIndex chosen = choose(mSilentUrl.fileName());
    QCOMPARE(chosen.data().toString(), mSilentUrl.fileName());
    mWindow->actionCollection()->action(QStringLiteral("wall_add_selected"))->trigger();
    QCOMPARE(mWall->paneCount(), 4);
    QCOMPARE(view->currentIndex().data().toString(), mSilentUrl.fileName());
    release({{mUrls[1]}}, {});
    QCOMPARE(mWall->paneCount(), 5);
    QCOMPARE(view->currentIndex().data().toString(), mSilentUrl.fileName());
}

void VideoWallTest::stripSaysWhatADropDoes()
{
    QWidget *strip = newPaneStrip();
    auto hint = strip->findChild<QLabel *>(QStringLiteral("wallNewPaneHint"));
    auto view = mWindow->findChild<BrowseMainPage *>()->thumbnailView();
    QVERIFY(hint);
    const auto enter = [](QWidget *widget, const QMimeData *data, Qt::DropAction action = Qt::CopyAction) {
        QDragEnterEvent event(widget->rect().center(), action, data, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(widget, &event);
    };
    const auto leave = [](QWidget *widget) {
        QDragLeaveEvent event;
        QApplication::sendEvent(widget, &event);
    };
    // One video: a new pane. Several: one pane for them all, where Add
    // selected would give each its own.
    QMimeData one;
    one.setUrls({mUrls[1]});
    enter(view, &one);
    QVERIFY(strip->isVisible());
    QCOMPARE(hint->text(), QStringLiteral("Drop here for a new pane · 4 spaces left"));
    QCOMPARE(strip->accessibleName(), hint->text());
    leave(view);
    QTRY_VERIFY(!strip->isVisible());
    QMimeData three;
    three.setUrls({mUrls[1], mSilentUrl, mUrls[0]});
    enter(view, &three);
    QCOMPARE(hint->text(), QStringLiteral("Drop here for a new pane that plays all 3 as one playlist · 4 spaces left"));
    QCOMPARE(strip->accessibleName(), hint->text());
    leave(view);
    QTRY_VERIFY(!strip->isVisible());

    // The plus sign has the colour of the words beside it, under the
    // window's colours and under those of fullscreen. Taken from the icon
    // theme once, it stayed white when the strip turned light.
    const auto plusIsDrawnInTextColour = [&] {
        QWidget *plus = nullptr;
        for (QWidget *child : strip->findChildren<QWidget *>(Qt::FindDirectChildrenOnly))
            if (child != hint)
                plus = child;
        if (!plus || !plus->isVisible())
            return false;
        const QColor text = hint->palette().color(QPalette::Active, QPalette::WindowText);
        const QImage image = strip->grab(plus->geometry()).toImage();
        int inked = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x) {
                const QColor pixel = image.pixelColor(x, y);
                inked += qAbs(pixel.red() - text.red()) + qAbs(pixel.green() - text.green()) + qAbs(pixel.blue() - text.blue()) < 40;
            }
        return inked > 20;
    };
    enter(view, &three);
    QVERIFY(strip->isVisible());
    QVERIFY(plusIsDrawnInTextColour());
    leave(view);
    QTRY_VERIFY(!strip->isVisible());
    QTest::mouseClick(mWindow->findChild<QToolButton *>(QStringLiteral("wallFullScreenButton")), Qt::LeftButton);
    QTRY_VERIFY(mWindow->isFullScreen());
    enter(mWall->panes()[0], &three);
    QTRY_VERIFY(strip->isVisible());
    QTest::qWait(200);
    QVERIFY(plusIsDrawnInTextColour());
    const QString screenshots = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshots.isEmpty())
        QVERIFY(mWindow->screen()->grabWindow(mWindow->winId()).save(screenshots + QStringLiteral("/wall-new-pane-strip-fullscreen.png")));
    leave(mWall->panes()[0]);
    QTRY_VERIFY(!strip->isVisible());
    mWindow->actionCollection()->action(QStringLiteral("fullscreen"))->trigger();
    QTRY_VERIFY(!mWindow->isFullScreen());

    // The whole of a pane's playlist has its pane already: no strip is
    // offered for it, and the empty cell of a wall of three takes it no more
    // than that.
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaylist({mUrls[0], mUrls[1]});
    std::unique_ptr<QMimeData> all(playlistRowsMime(first, {0, 1}));
    std::unique_ptr<QMimeData> some(playlistRowsMime(first, {1}));
    QVERIFY(all && some);
    enter(second, all.get(), Qt::MoveAction);
    QVERIFY(!strip->isVisible());
    enter(second, some.get(), Qt::MoveAction);
    QVERIFY(strip->isVisible());
    leave(second);
    QTRY_VERIFY(!strip->isVisible());
    mWall->addUrls({mSilentUrl});
    QCOMPARE(mWall->paneCount(), 3);
    QWidget *vacant = nullptr;
    for (QWidget *widget : mWall->findChildren<QWidget *>())
        if (widget != strip && widget->acceptDrops() && widget->isVisible() && !qobject_cast<VideoPane *>(widget) && widget->findChild<QPushButton *>()
            && !widget->findChild<VideoPane *>())
            vacant = widget;
    QVERIFY(vacant);
    QVERIFY(!dropOn(vacant, all.get(), Qt::MoveAction));
    QCOMPARE(mWall->paneCount(), 3);
    QVERIFY(dropOn(vacant, some.get(), Qt::MoveAction));
    QCOMPARE(mWall->paneCount(), 4);
    QCOMPARE(mWall->panes()[3]->playlist(), (QList<QUrl>{mUrls[1]}));

    // A full wall has no strip. It says where a drop still goes.
    mWall->addUrls({mUrls[0], mUrls[0]});
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    enter(view, &one);
    QVERIFY(!strip->isVisible());
    QVERIFY2(wallStatus().startsWith(QStringLiteral("The wall is full. Drop onto an existing pane")), qPrintable(wallStatus()));
}

void VideoWallTest::addSelectedSpeaksUpOnAFullWall()
{
    mWall->addUrls({mUrls[0], mUrls[1], mUrls[0], mUrls[1]});
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    selectInBrowser({mSilentUrl.fileName()});
    // Greyed out, it kept its menu shut too, with the entries that still
    // work on a full wall.
    auto add = mWindow->actionCollection()->action(QStringLiteral("wall_add_selected"));
    auto button = mWindow->findChild<QToolButton *>(QStringLiteral("addSelectedButton"));
    QTRY_VERIFY(add->isEnabled());
    QVERIFY(button->isEnabled());
    add->trigger();
    QCOMPARE(mWall->paneCount(), VideoWallPage::MaxPaneCount);
    const QString keys = mWindow->actionCollection()->action(QStringLiteral("wall_playlist_append"))->shortcut().toString(QKeySequence::NativeText);
    QVERIFY(!keys.isEmpty());
    QCOMPARE(wallStatus(), QStringLiteral("The wall is full. Close a pane, or append the selection to the chosen pane (%1).").arg(keys));
    // Which it does.
    VideoPane *chosen = mWall->audioPane();
    QVERIFY(chosen);
    const int before = chosen->playlist().size();
    mWindow->actionCollection()->action(QStringLiteral("wall_playlist_append"))->trigger();
    QCOMPARE(chosen->playlist().size(), before + 1);
    QCOMPARE(chosen->playlist().last(), mSilentUrl);
}

void VideoWallTest::moveMenusNameTheirKeys()
{
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaylist({mUrls[0], mUrls[1], mSilentUrl});
    mWall->selectAudioNumber(1);
    QStringList texts;
    const auto readMenu = [&texts] {
        auto popup = qobject_cast<QMenu *>(QApplication::activePopupWidget());
        QVERIFY(popup);
        const auto close = qScopeGuard([popup] {
            popup->hide();
        });
        for (const char *name : {"moveToPane1", "moveToPane2", "moveToNewPane"})
            if (auto action = popup->findChild<QAction *>(QLatin1String(name)))
                texts << menuText(action);
    };
    // The wall's key moves the playing video of the pane with the sound, so
    // that pane's menu names it; in another pane's menu it would mislead.
    QTimer::singleShot(0, this, readMenu);
    Q_EMIT first->contextMenuRequested(first->mapToGlobal(first->rect().center()));
    QCOMPARE(texts, (QStringList{QStringLiteral("Pane 2 — %1\tCtrl+Alt+2").arg(second->url().fileName()), QStringLiteral("New pane\tCtrl+Alt+3")}));
    texts.clear();
    QTimer::singleShot(0, this, readMenu);
    Q_EMIT second->contextMenuRequested(second->mapToGlobal(second->rect().center()));
    QCOMPARE(texts, (QStringList{QStringLiteral("Pane 1 — %1").arg(first->url().fileName()), QStringLiteral("New pane")}));
}

void VideoWallTest::splitButtonFollowsSelectedFolders()
{
    auto browser = mWindow->findChild<BrowseMainPage *>();
    QToolButton *button = browser->splitFolderButton();
    QVERIFY(button);
    // A folder of folders has no videos of its own to split.
    browseTo(mFixtures.path() + QStringLiteral("/split"));
    QTRY_VERIFY(!button->isVisible());
    // Folders selected there are what Split divides.
    selectInBrowser({QStringLiteral("series"), QStringLiteral("three"), QStringLiteral("empty")});
    QTRY_VERIFY(button->isVisible());
    QCOMPARE(button->text(), QStringLiteral("Split 3 folders"));
    QMenu *menu = button->menu();
    Q_EMIT menu->aboutToShow();
    // The rows are there at once, so the menu opens at the size it keeps.
    const int rows = menu->actions().size();
    auto heading = menu->findChild<QAction *>(QStringLiteral("splitFoldersHeading"));
    QVERIFY(heading && !heading->isEnabled());
    QCOMPARE(menuText(heading), QStringLiteral("Counting the videos in 3 selected folders…"));
    QTRY_VERIFY_WITH_TIMEOUT(menu->findChild<QAction *>(QStringLiteral("splitPerFolder")), 10000);
    QCOMPARE(menu->actions().size(), rows);
    heading = menu->findChild<QAction *>(QStringLiteral("splitFoldersHeading"));
    QCOMPARE(menuText(heading), QStringLiteral("10 videos in the 3 selected folders"));
    QAction *perFolder = menu->findChild<QAction *>(QStringLiteral("splitPerFolder"));
    QCOMPARE(menuText(perFolder), QStringLiteral("One pane per folder · 2 panes"));
    QAction *three = menu->findChild<QAction *>(QStringLiteral("splitInto3"));
    QVERIFY(three && menuText(three).contains(QStringLiteral("3–4 videos each")));
    const QString screenshots = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (!screenshots.isEmpty()) {
        // As the button opens it: upwards, from the bar at the bottom.
        menu->popup(button->mapToGlobal(QPoint(0, 0)) - QPoint(0, menu->sizeHint().height()));
        QTRY_VERIFY_WITH_TIMEOUT(menu->findChild<QAction *>(QStringLiteral("splitPerFolder")), 10000);
        QTest::qWait(300);
        QVERIFY(QGuiApplication::primaryScreen()->grabWindow(0).save(screenshots + QStringLiteral("/split-folders-button-menu.png")));
        menu->hide();
        perFolder = menu->findChild<QAction *>(QStringLiteral("splitPerFolder"));
        QVERIFY(perFolder);
    }
    perFolder->trigger();
    QCOMPARE(mWall->paneCount(), 4);
    QCOMPARE(playlistNames(mWall->panes()[2]), splitSeries());

    // One folder, or files among the folders, leave Split with the browsed
    // folder, which here has nothing for it.
    selectInBrowser({QStringLiteral("series")});
    QTRY_VERIFY(!button->isVisible());
    // In a folder of videos it is the plain Split again.
    browseTo(splitFolder(QStringLiteral("series")));
    QTRY_VERIFY(button->isVisible());
    QCOMPARE(button->text(), QStringLiteral("Split"));
    Q_EMIT menu->aboutToShow();
    QVERIFY(!menu->findChild<QAction *>(QStringLiteral("splitFoldersHeading")));
    QVERIFY(menu->findChild<QAction *>(QStringLiteral("splitInto2")));
}

void VideoWallTest::unreadableFoldersAreNamedAsSuch()
{
    // A folder that cannot be listed is not an empty one: it may well hold
    // videos, on a share that has dropped out, say.
    QTemporaryDir place;
    QVERIFY(place.isValid());
    const QString locked = place.filePath(QStringLiteral("locked"));
    QVERIFY(QDir().mkpath(locked));
    QVERIFY(QFile::copy(mUrls[0].toLocalFile(), locked + QStringLiteral("/hidden.mp4")));
    QVERIFY(QFile::setPermissions(locked, QFileDevice::Permissions()));
    const auto unlock = qScopeGuard([&] {
        QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    });
    if (QDir(locked).isReadable())
        QSKIP("This user reads folders without permission to");
    const QUrl folder = QUrl::fromLocalFile(locked);
    FolderVideoCollector collector({folder, QUrl::fromLocalFile(splitFolder(QStringLiteral("empty")))}, 0, Qt::AscendingOrder, false);
    QSignalSpy listed(&collector, &FolderVideoCollector::finished);
    QTRY_COMPARE_WITH_TIMEOUT(listed.size(), 1, 10000);
    QCOMPARE(collector.unreadable(), QList<int>{0});
    QCOMPARE(collector.groups(), (QList<QList<QUrl>>{{}, {}}));
    mWall->addUrls({folder, QUrl::fromLocalFile(splitFolder(QStringLiteral("empty")))});
    QTRY_VERIFY2_WITH_TIMEOUT(wallStatus().contains(QStringLiteral("1 folder could not be read. 1 folder has no videos.")), qPrintable(wallStatus()), 10000);
    QCOMPARE(mWall->paneCount(), 2);

    // The Split menu for selected folders tells the two apart as well.
    const QString filled = place.filePath(QStringLiteral("filled"));
    QVERIFY(QDir().mkpath(filled));
    QVERIFY(QFile::copy(mUrls[0].toLocalFile(), filled + QStringLiteral("/one.mp4")));
    QVERIFY(QFile::copy(mUrls[1].toLocalFile(), filled + QStringLiteral("/two.mp4")));
    browseTo(place.path());
    selectInBrowser({QStringLiteral("locked"), QStringLiteral("filled")});
    QToolButton *button = mWindow->findChild<BrowseMainPage *>()->splitFolderButton();
    QTRY_VERIFY(button->isVisible());
    Q_EMIT button->menu()->aboutToShow();
    QTRY_VERIFY_WITH_TIMEOUT(button->menu()->findChild<QAction *>(QStringLiteral("splitPerFolder")), 10000);
    const QString tip = button->menu()->findChild<QAction *>(QStringLiteral("splitPerFolder"))->toolTip();
    QVERIFY2(tip.contains(QStringLiteral("1 folder could not be read.")), qPrintable(tip));
    QVERIFY2(!tip.contains(QStringLiteral("no videos")), qPrintable(tip));
    // Elsewhere again before the folder goes.
    browseTo(mFixtures.path());
}

void VideoWallTest::undoOfAReplacedWallGivesTheSoundBack()
{
    // A split that does not fit beside three panes takes the wall. Undo
    // brings the three back, and the sound to the one that had it, not to
    // whichever came back last.
    mWall->addUrls({mSilentUrl});
    QCOMPARE(mWall->paneCount(), 3);
    mWall->selectAudioNumber(2);
    mWall->splitIntoPanes({mUrls[0], mUrls[1], mSilentUrl, mUrls[1]}, 4);
    QCOMPARE(mWall->paneCount(), 4);
    mWall->undo();
    QCOMPARE(mWall->paneCount(), 3);
    QCOMPARE(mWall->panes().indexOf(mWall->audioPane()), 1);
}

void VideoWallTest::aVideoDraggedPastItsTwinKeepsTheRowNumbers()
{
    // A Wayland compositor starts a drag only for a press it delivered itself.
    if (QGuiApplication::platformName() != QLatin1String("xcb"))
        QSKIP("Drags driven by synthesized mouse events need X11");
    const QUrl a = mUrls[0], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    first->setPlaybackIntent(false);
    // The same video twice: one changing places with the other leaves the
    // playlist as it was, and the list must not keep the rows as dropped.
    first->setPlaylist({a, a, c}, 2);
    first->showPlaylist();
    auto panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    panel->move(mWindow->mapToGlobal(QPoint(10, 120)));
    panel->resize(420, 420);
    QTest::qWait(300);
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    const QPoint firstRow = list->visualItemRect(list->item(0)).center();
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, firstRow);
    dragWithMouse(list->viewport(), firstRow, list->viewport(), QPoint(firstRow.x(), list->visualItemRect(list->item(1)).bottom() - 1));
    QCOMPARE(first->playlist(), (QList<QUrl>{a, a, c}));
    QCOMPARE(first->currentIndex(), 2);
    QTRY_COMPARE(list->count(), 3);
    for (int row = 0; row < list->count(); ++row) {
        QCOMPARE(list->item(row)->data(Qt::UserRole).toInt(), row);
        QVERIFY2(list->item(row)->text().startsWith(QStringLiteral("%1. ").arg(row + 1)), qPrintable(list->item(row)->text()));
    }
}

void VideoWallTest::closingTheWindowWaitsForARowDrag()
{
    // A Wayland compositor starts a drag only for a press it delivered itself.
    if (QGuiApplication::platformName() != QLatin1String("xcb"))
        QSKIP("Drags driven by synthesized mouse events need X11");
    // The main window deletes itself when closed, the playlist windows with
    // it: under a drag out of one of them, the list would go while the drag
    // is still inside it. The window says no for now and closes afterwards.
    const bool quits = QApplication::quitOnLastWindowClosed();
    QApplication::setQuitOnLastWindowClosed(false);
    const auto restore = qScopeGuard([quits] {
        QApplication::setQuitOnLastWindowClosed(quits);
    });
    const QUrl a = mUrls[0], b = mUrls[1], c = mSilentUrl;
    VideoPane *first = mWall->panes()[0];
    VideoPane *second = mWall->panes()[1];
    first->setPlaybackIntent(false);
    first->setPlaylist({a, b, c}, 0);
    first->showPlaylist();
    auto panel = first->findChild<QDialog *>(QStringLiteral("panePlaylistPanel"));
    QVERIFY(panel && QTest::qWaitForWindowExposed(panel));
    panel->move(mWindow->mapToGlobal(QPoint(10, 120)));
    panel->resize(420, 420);
    QTest::qWait(300);
    auto list = panel->findChild<QListWidget *>(QStringLiteral("playlistTracks"));
    const QPoint firstRow = list->visualItemRect(list->item(0)).center();
    auto surface = second->findChild<QVideoWidget *>();
    QPointer<MainWindow> window = mWindow;
    bool dragging = false, closed = true, alive = false;
    QTest::mouseClick(list->viewport(), Qt::LeftButton, Qt::NoModifier, firstRow);
    dragWithMouse(list->viewport(), firstRow, surface, surface->rect().center(), [&] {
        dragging = first->dragsRows();
        closed = window->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        alive = window && window->isVisible();
    });
    QVERIFY(dragging);
    QVERIFY(!closed);
    QVERIFY(alive);
    // The drop went through first.
    if (window)
        QCOMPARE(second->playlist(), (QList<QUrl>{b, a}));
    QTRY_VERIFY(!window);
    mWindow = nullptr;
    mWall = nullptr;
}

QTEST_MAIN(VideoWallTest)
#include "videowalltest.moc"
