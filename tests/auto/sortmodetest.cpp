/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include <config-gwenview.h>
#include <app/duplicatefinder.h>
#include <app/duplicatesview.h>
#include <app/mainwindow.h>
#include <app/sortoperations.h>
#include <app/sortpage.h>
#include <app/sortpane.h>
#include <app/sortplayer.h>
#include <app/videopane.h>
#include <app/videowallpage.h>
#include <lib/document/document.h>
#include <lib/document/documentfactory.h>
#include <lib/transformimageoperation.h>

#include <QAbstractItemModel>
#include <QVideoWidget>
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QAudioOutput>
#include <QClipboard>
#ifdef HAVE_QTDBUS
#include <QDBusConnection>
#endif
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QtEndian>
#include <QSlider>
#include <QToolButton>
#include <QRandomGenerator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QImage>
#include <QKeyEvent>
#include <QScreen>
#include <QTimer>
#include <QLineEdit>
#include <QMediaPlayer>
#include <QMimeData>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>
#include <QTreeWidget>
#include <QPainter>
#include <QWheelEvent>

#include <KAboutData>
#include <KActionCollection>
#include <KConfig>
#include <KConfigGroup>
#include <KIO/BatchRenameJob>
#include <KIO/CopyJob>
#include <KIO/Paste>
#include <KIO/SimpleJob>
#include <KIO/FileUndoManager>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KUrlMimeData>
#include <KUrlNavigator>

using namespace Gwenview;

class SortModeTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();
    void entersBesideTheBrowsedFolder();
    void browserFileCommandsAreOffInSortMode();
    void clickPlaysInThatPaneAndItTakesTheSound();
    void arrowKeysPlayTheFileTheyRestOn();
    void altDigitMovesSelectionAndNextFilePlays();
    void undoBringsMovedFileBackAndSelectsIt();
    void controlAltDigitCopies();
    void trashAndUndo();
    void trashingTheLastFilesNeverReachesAFolder();
    void heldKeysDoNotRepeatMovesOrTrash();
    void renameTakesTheSelectedEntry();
    void renameInPlaceKeepsPlayingPosition();
    void renameRefusesTakenNameAndEscapeStaysInSortMode();
    void folderCannotMoveIntoItself();
    void sameFolderIsNotAMove();
    void conflictAsksAndSkipKeepsBoth();
    void paneFollowsItsMovedFolder();
    void sameFolderInTwoPanesListsEachFileOnce();
    void wallFollowsMovedFile();
    void renamesByOtherProgramsAreFollowed();
    void shiftDropMovesWithoutAsking();
    void newFolderIsSelected();
    void listKeysBeatWindowShortcuts();
    void controlASelectsFilesFirst();
    void bigPlayerAndSpeedKeys();
    void keysStayAfterClickingThePathBar();
    void redoOfARenameSelectsItAgain();
    void escapeTwiceReturnsToBrowse();
    void leavingStopsPlayersAndSpaceResumes();
    void paneCountAndFoldersPersist();
    void sortShortcutsAreUnambiguous();
    void clickingAnotherPanesPlayerMovesFocus();
    void bigPlayerFocusAndPaneCountShrinking();
    void doubleClickInactivePlayerEnlargesPlaying();
    void returningToSortModeResumesClickedBackgroundPlayer();
    void externalRenameUpdatesPlayingSortPlayerAndWallNoReload();
    void undoRedoHaveNoRawMnemonicsAndF6IsLocked();
    void plainDropInSameFolderDoesNothing();
    void controlDropCopiesInSameFolder();
    void fileMovedKeepsUnsavedDocumentEdits();
    void overwriteResetsPlayerPositionButFolderMergeKeepsUnrelated();
    void partialCutPasteKeepsSkippedOnClipboard();
    void doubleClickManuallyPausedInactivePlayerKeepsPause();
    void wheelOnInactiveSeekSliderDoesNotStealFocus();
    void clickingBreadcrumbInInactivePaneActivatesIt();
    void duplicateRulesKeepTheRightFile();
    void duplicatesAreFoundTrashedAndUndone();
    void duplicatesLeaveChangedAndLastFilesAlone();
    void duplicateSearchStopsAndSeesEachFileOnce();
    void duplicatesOnADiskWithoutTrash();
    void renderedForReview();
    void slowMoveBetweenDisks();

private:
    QString path(const QString &relative) const;
    QUrl url(const QString &relative) const;
    SortPage *page() const;
    SortPane *pane(int number) const;
    QModelIndex indexOf(SortPane *pane, const QString &name) const;
    bool listed(SortPane *pane, const QString &name) const;
    void waitListed(SortPane *pane, const QString &name);
    void clickItem(SortPane *pane, const QString &name);
    void makeCurrent(SortPane *pane, const QString &name);
    void press(int key, Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    void openSort(const QList<QUrl> &folders);
    // Opens Duplicates and searches; false when czkawka_cli is not there.
    bool searchDuplicates();
    void makeDuplicates();
    QString mVideo;
    QString mOtherVideo;
    QTemporaryDir *mWork = nullptr;
    // Removed once no player holds a file in it.
    QTemporaryDir *mTrashless = nullptr;
    MainWindow *mWindow = nullptr;
};

static bool encode(const QString &ffmpeg, const QString &source, const QString &target)
{
    QProcess encoder;
    encoder.start(ffmpeg,
                  {QStringLiteral("-hide_banner"),
                   QStringLiteral("-loglevel"),
                   QStringLiteral("error"),
                   QStringLiteral("-f"),
                   QStringLiteral("lavfi"),
                   QStringLiteral("-i"),
                   source,
                   QStringLiteral("-f"),
                   QStringLiteral("lavfi"),
                   QStringLiteral("-i"),
                   QStringLiteral("sine=frequency=440:sample_rate=48000"),
                   QStringLiteral("-t"),
                   QStringLiteral("10"),
                   QStringLiteral("-c:v"),
                   QStringLiteral("mpeg4"),
                   QStringLiteral("-q:v"),
                   QStringLiteral("8"),
                   QStringLiteral("-pix_fmt"),
                   QStringLiteral("yuv420p"),
                   QStringLiteral("-c:a"),
                   QStringLiteral("aac"),
                   QStringLiteral("-y"),
                   target});
    return encoder.waitForFinished(20000) && encoder.exitCode() == 0;
}

void SortModeTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    static QTemporaryDir settings;
    QVERIFY(settings.isValid());
    KConfig::setMainConfigName(settings.filePath(QStringLiteral("sort-test-settingsrc")));
    KAboutData::setApplicationData(KAboutData(QStringLiteral("ghawren-view-tests"), QStringLiteral("Ghawren View tests"), QStringLiteral("0.1")));
    KLocalizedString::setApplicationDomain("gwenview");
    const QString ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    QVERIFY2(!ffmpeg.isEmpty(), "ffmpeg is required to generate the playback fixtures");
    mVideo = settings.filePath(QStringLiteral("clip.mp4"));
    mOtherVideo = settings.filePath(QStringLiteral("other.mp4"));
    QVERIFY(encode(ffmpeg, QStringLiteral("testsrc2=size=160x90:rate=15"), mVideo));
    QVERIFY(encode(ffmpeg, QStringLiteral("testsrc=size=160x90:rate=15"), mOtherVideo));
}

void SortModeTest::init()
{
    auto config = KSharedConfig::openConfig();
    KConfigGroup sort(config, QStringLiteral("Sort"));
    sort.deleteGroup();
    sort.writeEntry("Volume", 0);
    KConfigGroup(config, QStringLiteral("VideoWall")).deleteGroup();
    KConfigGroup(config, QStringLiteral("VideoWall")).writeEntry("Volume", 0);
    config->sync();

    mWork = new QTemporaryDir;
    QVERIFY(mWork->isValid());
    for (const QString &folder : {QStringLiteral("src/sub"), QStringLiteral("dst"), QStringLiteral("other")})
        QVERIFY(QDir().mkpath(path(folder)));
    for (const QString &name : {QStringLiteral("a.mp4"), QStringLiteral("c.mp4")})
        QVERIFY(QFile::copy(mVideo, path(QStringLiteral("src/") + name)));
    QVERIFY(QFile::copy(mOtherVideo, path(QStringLiteral("src/b.mp4"))));
    QFile notes(path(QStringLiteral("src/notes.txt")));
    QVERIFY(notes.open(QIODevice::WriteOnly));
    notes.write("not a video\n");
    notes.close();

    mWindow = new MainWindow;
    mWindow->resize(1500, 900);
    mWindow->setInitialUrl(url(QStringLiteral("src")));
    mWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(mWindow));
    mWindow->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(mWindow));
}

void SortModeTest::cleanup()
{
    delete mWindow;
    mWindow = nullptr;
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    delete mWork;
    mWork = nullptr;
    delete mTrashless;
    mTrashless = nullptr;
}

QString SortModeTest::path(const QString &relative) const
{
    return mWork->filePath(relative);
}

QUrl SortModeTest::url(const QString &relative) const
{
    return QUrl::fromLocalFile(path(relative));
}

SortPage *SortModeTest::page() const
{
    return mWindow->findChild<SortPage *>();
}

SortPane *SortModeTest::pane(int number) const
{
    return page()->panes().value(number - 1);
}

QModelIndex SortModeTest::indexOf(SortPane *pane, const QString &name) const
{
    QAbstractItemModel *model = pane->view()->model();
    for (int row = 0; row < model->rowCount(); ++row) {
        const QModelIndex index = model->index(row, 0);
        if (index.data(Qt::DisplayRole).toString() == name)
            return index;
    }
    return {};
}

bool SortModeTest::listed(SortPane *pane, const QString &name) const
{
    return indexOf(pane, name).isValid();
}

void SortModeTest::waitListed(SortPane *pane, const QString &name)
{
    QTRY_VERIFY2_WITH_TIMEOUT(listed(pane, name), qPrintable(name + QStringLiteral(" not listed in ") + pane->url().toLocalFile()), 10000);
}

void SortModeTest::clickItem(SortPane *pane, const QString &name)
{
    waitListed(pane, name);
    const QRect rect = pane->view()->visualRect(indexOf(pane, name));
    QTest::mouseClick(pane->view()->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());
}

void SortModeTest::makeCurrent(SortPane *pane, const QString &name)
{
    clickItem(pane, name);
    pane->view()->setFocus();
    QTRY_VERIFY(pane->view()->hasFocus());
    QTRY_COMPARE(pane->currentItem().name(), name);
}

void SortModeTest::press(int key, Qt::KeyboardModifiers modifiers)
{
    QWidget *target = QApplication::focusWidget();
    QVERIFY(target);
    QTest::keyClick(target, Qt::Key(key), modifiers);
}

void SortModeTest::openSort(const QList<QUrl> &folders)
{
    mWindow->showSortMode(folders);
    QVERIFY(page()->isVisible());
    for (int i = 0; i < folders.size(); ++i)
        QTRY_VERIFY(pane(i + 1)->url().matches(folders[i], QUrl::StripTrailingSlash));
}

void SortModeTest::entersBesideTheBrowsedFolder()
{
    // The browser is in src; Sort mode opens it with its parent beside it.
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    mWindow->actionCollection()->action(QStringLiteral("sorter"))->trigger();
    QVERIFY(page()->isVisible());
    QCOMPARE(page()->paneCount(), 2);
    QTRY_VERIFY(pane(1)->url().matches(url(QStringLiteral("src")), QUrl::StripTrailingSlash));
    QVERIFY(pane(2)->url().matches(QUrl::fromLocalFile(mWork->path()), QUrl::StripTrailingSlash));
    waitListed(pane(1), QStringLiteral("a.mp4"));
    waitListed(pane(1), QStringLiteral("sub"));
    waitListed(pane(2), QStringLiteral("dst"));
    // Folders come first, then files in name order.
    QCOMPARE(indexOf(pane(1), QStringLiteral("sub")).row(), 0);
    QVERIFY(indexOf(pane(1), QStringLiteral("a.mp4")).row() < indexOf(pane(1), QStringLiteral("b.mp4")).row());
    // The list has the keyboard, and nothing plays until a file is picked.
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    QVERIFY(pane(1)->player()->source().isEmpty());
    QVERIFY(pane(2)->player()->source().isEmpty());
}

void SortModeTest::browserFileCommandsAreOffInSortMode()
{
    auto action = [this](const char *name) {
        return mWindow->actionCollection()->action(QString::fromLatin1(name));
    };
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(action("file_create_folder")->isEnabled());
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    for (const char *name : {"file_create_folder", "file_trash", "file_rename", "file_move_to", "edit_paste", "go_first", "go_next", "rotate_left"})
        QVERIFY2(!action(name) || !action(name)->isEnabled(), name);
    // Back in Browse they are as their owners left them.
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(action("file_create_folder")->isEnabled());
    QVERIFY(!action("file_trash")->isEnabled());
}

void SortModeTest::clickPlaysInThatPaneAndItTakesTheSound()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("src"))});
    clickItem(pane(1), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->player()->position() > 200, 10000);
    QVERIFY(pane(2)->player()->source().isEmpty());
    QVERIFY(pane(1)->player()->isAudible());

    clickItem(pane(2), QStringLiteral("b.mp4"));
    QTRY_COMPARE(pane(2)->player()->source(), url(QStringLiteral("src/b.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(2)->player()->player()->position() > 200, 10000);
    // Only the pane worked in plays and is heard; the other waits.
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PausedState);
    QVERIFY(pane(2)->player()->isAudible());
    QVERIFY(!pane(1)->player()->isAudible());
    QVERIFY(pane(1)->player()->audioOutput()->isMuted());
    QVERIFY(!pane(2)->player()->audioOutput()->isMuted());

    // A pane left while its file is still opening waits too.
    clickItem(pane(2), QStringLiteral("c.mp4"));
    clickItem(pane(1), QStringLiteral("a.mp4"));
    QTest::qWait(1500);
    QCOMPARE(page()->activePane(), pane(1));
    QCOMPARE(pane(2)->player()->source(), url(QStringLiteral("src/c.mp4")));
    QCOMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PausedState);
    QCOMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PlayingState);
    clickItem(pane(2), QStringLiteral("b.mp4"));
    QTRY_COMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PlayingState);
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PausedState);
    // Clicking the waiting pane's video brings it forward, playing.
    QTest::mouseClick(pane(1)->player()->findChild<QVideoWidget *>(), Qt::LeftButton);
    QCOMPARE(page()->activePane(), pane(1));
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PlayingState);
    QTRY_COMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PausedState);
    // With All panes play, both go on.
    auto playAll = page()->findChild<QToolButton *>(QStringLiteral("sortPlayAll"));
    QVERIFY(playAll);
    playAll->click();
    QTRY_COMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PlayingState);
    QCOMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PlayingState);
    playAll->click();
    QTRY_COMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PausedState);

    // The speaker mutes the pane you hear, and brings another pane's sound.
    auto speaker = [this](int number) {
        return pane(number)->player()->findChild<QToolButton *>(QStringLiteral("sortPlayerSound"));
    };
    speaker(1)->click();
    QVERIFY(page()->isMuted());
    QVERIFY(!pane(1)->player()->isAudible());
    speaker(2)->click();
    QVERIFY(!page()->isMuted());
    QCOMPARE(page()->activePane(), pane(2));
    QVERIFY(pane(2)->player()->isAudible());

    // Clicking a folder shows it without playing anything there.
    clickItem(pane(1), QStringLiteral("sub"));
    QTRY_VERIFY(pane(1)->player()->source().isEmpty());
    QCOMPARE(pane(1)->player()->item().name(), QStringLiteral("sub"));
}

void SortModeTest::arrowKeysPlayTheFileTheyRestOn()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    QSignalSpy sources(pane(1)->player()->player(), &QMediaPlayer::sourceChanged);
    // b.mp4, c.mp4, then notes.txt, quickly: only the last one is shown.
    press(Qt::Key_Down);
    press(Qt::Key_Down);
    QTRY_COMPARE(pane(1)->player()->item().name(), QStringLiteral("c.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/c.mp4")));
    // b.mp4 was passed over without being opened.
    for (const auto &arguments : std::as_const(sources))
        QVERIFY(arguments.at(0).toUrl() != url(QStringLiteral("src/b.mp4")));
    press(Qt::Key_Down);
    QTRY_COMPARE(pane(1)->player()->item().name(), QStringLiteral("notes.txt"));
    QVERIFY(pane(1)->player()->source().isEmpty());
    // Space and the arrows drive the player of a video.
    press(Qt::Key_Up);
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/c.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);
    press(Qt::Key_Space);
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PausedState);
    const qint64 before = pane(1)->player()->player()->position();
    press(Qt::Key_Right);
    QTRY_VERIFY(pane(1)->player()->player()->position() >= before + 4000);
    press(Qt::Key_Space);
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PlayingState);
}

void SortModeTest::altDigitMovesSelectionAndNextFilePlays()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/a.mp4"))), 10000);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    // The next file is current and plays at once; the moved one is gone
    // from the list and shows up in pane 2.
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("b.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/b.mp4")));
    QTRY_VERIFY(!listed(pane(1), QStringLiteral("a.mp4")));
    waitListed(pane(2), QStringLiteral("a.mp4"));
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("Moved a.mp4 to dst")));
    // Several at once, keeping their order.
    pane(1)->view()->selectAll();
    pane(1)->view()->selectionModel()->select(indexOf(pane(1), QStringLiteral("sub")), QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/notes.txt"))), 10000);
    for (const QString &name : {QStringLiteral("b.mp4"), QStringLiteral("c.mp4")})
        QTRY_VERIFY(QFileInfo::exists(path(QStringLiteral("dst/") + name)));
    QVERIFY(QFileInfo(path(QStringLiteral("src/sub"))).isDir());
}

void SortModeTest::undoBringsMovedFileBackAndSelectsIt()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("b.mp4"));
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/b.mp4"))), 10000);
    QTRY_VERIFY(page()->operations()->canUndo());
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("c.mp4"));
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("src/b.mp4"))), 10000);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("dst/b.mp4"))));
    // Back in its list, selected and playing.
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("b.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/b.mp4")));
    // Redo moves it again.
    QTRY_VERIFY(page()->operations()->canRedo());
    press(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/b.mp4"))), 10000);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("src/b.mp4"))));
}

void SortModeTest::controlAltDigitCopies()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("c.mp4"));
    press(Qt::Key_2, Qt::ControlModifier | Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/c.mp4"))), 10000);
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/c.mp4"))));
    QCOMPARE(QFileInfo(path(QStringLiteral("dst/c.mp4"))).size(), QFileInfo(path(QStringLiteral("src/c.mp4"))).size());
    // A copy leaves the current file where it is.
    QCOMPARE(pane(1)->currentItem().name(), QStringLiteral("c.mp4"));
}

void SortModeTest::trashAndUndo()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    press(Qt::Key_Delete);
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(path(QStringLiteral("src/a.mp4"))), 10000);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("b.mp4"));
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("trash")));
    // The file is gone before KIO has recorded the step: until then Undo
    // still names whatever an earlier case left behind.
    QTRY_VERIFY(page()->operations()->canUndo());
    QTRY_VERIFY(page()->operations()->undoText().contains(QStringLiteral("Trash"), Qt::CaseInsensitive));
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))), 10000);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("a.mp4"));
}

void SortModeTest::trashingTheLastFilesNeverReachesAFolder()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("notes.txt"));
    // The last file goes; the one before it, not the folder at the top, is next.
    press(Qt::Key_Delete);
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(path(QStringLiteral("src/notes.txt"))), 10000);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("c.mp4"));
    // All files at once: afterwards nothing is selected, so another Delete
    // finds nothing to trash.
    pane(1)->view()->selectAll();
    pane(1)->view()->selectionModel()->select(indexOf(pane(1), QStringLiteral("sub")), QItemSelectionModel::Deselect | QItemSelectionModel::Rows);
    press(Qt::Key_Delete);
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(path(QStringLiteral("src/a.mp4"))), 10000);
    QTRY_VERIFY(pane(1)->selectedUrls().isEmpty());
    QTRY_COMPARE(page()->operations()->runningCount(), 0);
    press(Qt::Key_Delete);
    QTest::qWait(300);
    QVERIFY(QFileInfo(path(QStringLiteral("src/sub"))).isDir());
    QVERIFY(page()->statusText().contains(QStringLiteral("Select something")));
    // Space has nothing to reopen.
    press(Qt::Key_Space);
    QTest::qWait(200);
    QVERIFY(pane(1)->player()->source().isEmpty());
}

void SortModeTest::heldKeysDoNotRepeatMovesOrTrash()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QWidget *list = pane(1)->view();
    for (const auto &[key, modifiers] : QList<std::pair<int, Qt::KeyboardModifiers>>{{Qt::Key_Delete, Qt::NoModifier}, {Qt::Key_2, Qt::AltModifier}}) {
        QKeyEvent override(QEvent::ShortcutOverride, key, modifiers, QString(), true);
        QApplication::sendEvent(list, &override);
        QKeyEvent repeated(QEvent::KeyPress, key, modifiers, QString(), true);
        QApplication::sendEvent(list, &repeated);
    }
    QTest::qWait(500);
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("dst/a.mp4"))));
    QCOMPARE(page()->operations()->runningCount(), 0);
}

void SortModeTest::renameTakesTheSelectedEntry()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    // Ctrl+click b twice: a stays selected, b is current.
    for (int i = 0; i < 2; ++i) {
        const QRect rect = pane(1)->view()->visualRect(indexOf(pane(1), QStringLiteral("b.mp4")));
        QTest::mouseClick(pane(1)->view()->viewport(), Qt::LeftButton, Qt::ControlModifier, rect.center());
    }
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("b.mp4"));
    QCOMPARE(pane(1)->selectedUrls(), QList<QUrl>{url(QStringLiteral("src/a.mp4"))});
    press(Qt::Key_F2);
    QLineEdit *editor = nullptr;
    QTRY_VERIFY((editor = pane(1)->view()->viewport()->findChild<QLineEdit *>()) && editor->isVisible());
    QCOMPARE(editor->text(), QStringLiteral("a.mp4"));
    press(Qt::Key_Escape);
}

void SortModeTest::renameInPlaceKeepsPlayingPosition()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->player()->position() > 1500, 10000);
    press(Qt::Key_F2);
    QLineEdit *editor = nullptr;
    QTRY_VERIFY((editor = pane(1)->view()->viewport()->findChild<QLineEdit *>()) && editor->isVisible());
    // The name is selected without its extension.
    QTRY_COMPARE(editor->selectedText(), QStringLiteral("a"));
    QTest::keyClicks(editor, QStringLiteral("renamed"));
    QCOMPARE(editor->text(), QStringLiteral("renamed.mp4"));
    QTest::keyClick(editor, Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("src/renamed.mp4"))), 10000);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    // The renamed file is current and continues where it was.
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("renamed.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/renamed.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->player()->position() > 1300, 10000);
    // Undo gives the old name back.
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    QTRY_VERIFY2(page()->operations()->canUndo(), qPrintable(page()->operations()->undoText() + QLatin1Char('|') + page()->statusText()));
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))), 10000);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("src/renamed.mp4"))));
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("a.mp4"));
}

void SortModeTest::renameRefusesTakenNameAndEscapeStaysInSortMode()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    press(Qt::Key_F2);
    QLineEdit *editor = nullptr;
    QTRY_VERIFY((editor = pane(1)->view()->viewport()->findChild<QLineEdit *>()) && editor->isVisible());
    editor->setText(QStringLiteral("b.mp4"));
    QTest::keyClick(editor, Qt::Key_Return);
    QTest::qWait(200);
    // Still editing; nothing renamed or overwritten.
    QVERIFY(editor->isVisible());
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    QCOMPARE(QFileInfo(path(QStringLiteral("src/b.mp4"))).size(), QFileInfo(mOtherVideo).size());
    press(Qt::Key_Escape);
    QTRY_VERIFY(!pane(1)->view()->viewport()->findChild<QLineEdit *>() || !pane(1)->view()->viewport()->findChild<QLineEdit *>()->isVisible());
    QTest::qWait(100);
    QVERIFY(page()->isVisible());
    QVERIFY(mWindow->actionCollection()->action(QStringLiteral("sorter"))->isChecked());
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
}

void SortModeTest::folderCannotMoveIntoItself()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("src/sub"))});
    makeCurrent(pane(1), QStringLiteral("sub"));
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("inside itself")));
    QTest::qWait(200);
    QVERIFY(QFileInfo(path(QStringLiteral("src/sub"))).isDir());
    QVERIFY(!page()->operations()->runningCount());
}

void SortModeTest::sameFolderIsNotAMove()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("src"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("same folder")));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    // Neither is the pane that already holds the file.
    press(Qt::Key_1, Qt::AltModifier);
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("same folder")));
    QCOMPARE(pane(1)->currentItem().name(), QStringLiteral("a.mp4"));
}

void SortModeTest::conflictAsksAndSkipKeepsBoth()
{
    QFile taken(path(QStringLiteral("dst/a.mp4")));
    QVERIFY(taken.open(QIODevice::WriteOnly));
    taken.write("already here\n");
    taken.close();
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    pane(1)->view()->selectionModel()->select(indexOf(pane(1), QStringLiteral("b.mp4")), QItemSelectionModel::Select | QItemSelectionModel::Rows);
    press(Qt::Key_2, Qt::AltModifier);
    // KIO asks what to do with the name that is taken.
    QDialog *question = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        [&question] {
            for (QWidget *widget : QApplication::topLevelWidgets())
                if (auto dialog = qobject_cast<QDialog *>(widget); dialog && dialog->isVisible() && dialog->inherits("KIO::RenameDialog"))
                    question = dialog;
            return question != nullptr;
        }(),
        10000);
    QPushButton *skip = nullptr;
    for (QPushButton *button : question->findChildren<QPushButton *>())
        if (button->text().remove(QLatin1Char('&')) == QStringLiteral("Skip"))
            skip = button;
    QVERIFY(skip);
    skip->click();
    QTRY_COMPARE_WITH_TIMEOUT(page()->operations()->runningCount(), 0, 10000);
    // The other file moved; the one in the way stayed, and so did the one there.
    QVERIFY(QFileInfo::exists(path(QStringLiteral("dst/b.mp4"))));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    QCOMPARE(QFileInfo(path(QStringLiteral("dst/a.mp4"))).size(), qint64(13));
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("1 skipped")));
    QTRY_VERIFY(listed(pane(1), QStringLiteral("a.mp4")));
    // Not busy any more: it can be moved elsewhere.
    QVERIFY(!page()->operations()->isBusy(url(QStringLiteral("src/a.mp4"))));
}

void SortModeTest::paneFollowsItsMovedFolder()
{
    openSort({QUrl::fromLocalFile(mWork->path()), url(QStringLiteral("src/sub")), url(QStringLiteral("dst"))});
    QCOMPARE(page()->paneCount(), 3);
    makeCurrent(pane(1), QStringLiteral("src"));
    press(Qt::Key_3, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(path(QStringLiteral("dst/src/sub"))).isDir(), 10000);
    QTRY_VERIFY(pane(2)->url().matches(url(QStringLiteral("dst/src/sub")), QUrl::StripTrailingSlash));
}

void SortModeTest::sameFolderInTwoPanesListsEachFileOnce()
{
    // Two panes and the browser list src at the same moment.
    openSort({url(QStringLiteral("src")), url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    const auto names = [this](int number) {
        QStringList result;
        QAbstractItemModel *model = pane(number)->view()->model();
        for (int row = 0; row < model->rowCount(); ++row)
            result << model->index(row, 0).data(Qt::DisplayRole).toString();
        return result;
    };
    const QStringList expected{QStringLiteral("sub"), QStringLiteral("a.mp4"), QStringLiteral("b.mp4"), QStringLiteral("c.mp4"), QStringLiteral("notes.txt")};
    QTRY_COMPARE(names(1), expected);
    QTRY_COMPARE(names(2), expected);
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    press(Qt::Key_3, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/a.mp4"))), 10000);
    const QStringList left{QStringLiteral("sub"), QStringLiteral("b.mp4"), QStringLiteral("c.mp4"), QStringLiteral("notes.txt")};
    QTRY_COMPARE(names(1), left);
    QTRY_COMPARE(names(2), left);
    QTest::qWait(300);
    QCOMPARE(names(1), left);
}

void SortModeTest::wallFollowsMovedFile()
{
    mWindow->showVideoWall({url(QStringLiteral("src/a.mp4"))});
    auto wall = mWindow->findChild<VideoWallPage *>();
    QTRY_COMPARE(wall->paneCount(), 1);
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/a.mp4"))), 10000);
    QTRY_COMPARE(wall->panes().first()->url(), url(QStringLiteral("dst/a.mp4")));
    QCOMPARE(wall->panes().first()->playlist(), QList<QUrl>{url(QStringLiteral("dst/a.mp4"))});
    QTRY_VERIFY(page()->operations()->canUndo());
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))), 10000);
    QTRY_COMPARE(wall->panes().first()->url(), url(QStringLiteral("src/a.mp4")));
}

// KDE's batch rename, or Dolphin, rename through KIO, which announces each
// rename on the session bus.
void SortModeTest::renamesByOtherProgramsAreFollowed()
{
#ifndef HAVE_QTDBUS
    QSKIP("Built without QtDBus support");
#else
    if (!QDBusConnection::sessionBus().isConnected())
        QSKIP("No D-Bus session bus available");
#endif
    mWindow->showVideoWall({});
    auto wall = mWindow->findChild<VideoWallPage *>();
    wall->addPlaylist({url(QStringLiteral("src/a.mp4")), url(QStringLiteral("src/b.mp4")), url(QStringLiteral("src/sub/inside.mp4"))});
    QVERIFY(QFile::copy(mVideo, path(QStringLiteral("src/sub/inside.mp4"))));
    QTRY_COMPARE(wall->paneCount(), 1);
    openSort({url(QStringLiteral("src")), url(QStringLiteral("src/sub"))});
    // A batch rename of two files, as KDE's dialog runs it.
    auto batch = KIO::batchRenameWithFunction({url(QStringLiteral("src/a.mp4")), url(QStringLiteral("src/b.mp4"))}, [](QStringView name) {
        return QStringLiteral("kept-") + name.toString();
    });
    QVERIFY(batch->exec());
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/kept-a.mp4"))));
    QTRY_COMPARE(wall->panes().first()->playlist().mid(0, 2),
                 (QList<QUrl>{url(QStringLiteral("src/kept-a.mp4")), url(QStringLiteral("src/kept-b.mp4"))}));
    QCOMPARE(wall->panes().first()->url(), url(QStringLiteral("src/kept-a.mp4")));
    // A folder renamed elsewhere: the wall's entry inside it and the pane
    // showing it follow.
    auto rename = KIO::rename(url(QStringLiteral("src/sub")), url(QStringLiteral("src/archive")), KIO::HideProgressInfo);
    QVERIFY(rename->exec());
    QTRY_COMPARE(wall->panes().first()->playlist().value(2), url(QStringLiteral("src/archive/inside.mp4")));
    QTRY_VERIFY(pane(2)->url().matches(url(QStringLiteral("src/archive")), QUrl::StripTrailingSlash));
    // The trash is not a place to follow a file to.
    auto trash = KIO::trash({url(QStringLiteral("src/kept-b.mp4"))}, KIO::HideProgressInfo);
    QVERIFY(trash->exec());
    QTest::qWait(500);
    QCOMPARE(wall->panes().first()->playlist().value(1), url(QStringLiteral("src/kept-b.mp4")));
}

void SortModeTest::shiftDropMovesWithoutAsking()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    waitListed(pane(1), QStringLiteral("c.mp4"));
    QMimeData data;
    KUrlMimeData::setUrls({url(QStringLiteral("src/c.mp4"))}, {url(QStringLiteral("src/c.mp4"))}, &data);
    QWidget *target = pane(2)->view()->viewport();
    const QPointF point(target->width() / 2.0, target->height() - 10.0);
    QDragEnterEvent enter(point.toPoint(), Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::ShiftModifier);
    QApplication::sendEvent(target, &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(point, Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::ShiftModifier);
    drop.setDropAction(Qt::MoveAction);
    QApplication::sendEvent(target, &drop);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/c.mp4"))), 10000);
    QTRY_VERIFY(!QFileInfo::exists(path(QStringLiteral("src/c.mp4"))));
    // Dropped files are selected where they landed.
    QTRY_COMPARE(pane(2)->currentItem().name(), QStringLiteral("c.mp4"));
}

void SortModeTest::newFolderIsSelected()
{
    openSort({url(QStringLiteral("dst")), url(QStringLiteral("src"))});
    pane(1)->view()->setFocus();
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    press(Qt::Key_F10);
    QDialog *dialog = nullptr;
    QTRY_VERIFY_WITH_TIMEOUT(
        [&dialog] {
            for (QWidget *widget : QApplication::topLevelWidgets())
                if (auto candidate = qobject_cast<QDialog *>(widget); candidate && candidate->isVisible() && candidate->findChild<QLineEdit *>())
                    dialog = candidate;
            return dialog != nullptr;
        }(),
        10000);
    auto name = dialog->findChild<QLineEdit *>();
    name->setText(QStringLiteral("Keepers"));
    QTest::keyClick(name, Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(path(QStringLiteral("dst/Keepers"))).isDir(), 10000);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("Keepers"));
}

void SortModeTest::listKeysBeatWindowShortcuts()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("b.mp4"));
    // Home and End are the hidden browser's First and Last elsewhere.
    press(Qt::Key_End);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("notes.txt"));
    press(Qt::Key_Home);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("sub"));
    // Type-ahead finds a file by its name.
    QTest::keyClicks(pane(1)->view(), QStringLiteral("c"));
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("c.mp4"));
    // Tab and Ctrl+digit move between panes.
    press(Qt::Key_Tab);
    QTRY_VERIFY(pane(2)->view()->hasFocus());
    QCOMPARE(page()->activePane(), pane(2));
    press(Qt::Key_1, Qt::ControlModifier);
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    // Ctrl+F reaches this pane's filter; Escape there clears it and comes back.
    press(Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(pane(1)->filterField()->hasFocus());
    QTest::keyClicks(pane(1)->filterField(), QStringLiteral("b."));
    QTRY_VERIFY(!listed(pane(1), QStringLiteral("a.mp4")));
    QVERIFY(listed(pane(1), QStringLiteral("b.mp4")));
    QVERIFY(listed(pane(1), QStringLiteral("sub")));
    press(Qt::Key_Escape);
    QTRY_VERIFY(listed(pane(1), QStringLiteral("a.mp4")));
    press(Qt::Key_Escape);
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    QVERIFY(page()->isVisible());
}

void SortModeTest::controlASelectsFilesFirst()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    press(Qt::Key_A, Qt::ControlModifier);
    QTRY_COMPARE(pane(1)->selectedUrls().size(), 4);
    QVERIFY(!pane(1)->selectedUrls().contains(url(QStringLiteral("src/sub"))));
    QVERIFY(page()->statusText().contains(QStringLiteral("again adds the folders")));
    press(Qt::Key_A, Qt::ControlModifier);
    QTRY_COMPARE(pane(1)->selectedUrls().size(), 5);
}

void SortModeTest::bigPlayerAndSpeedKeys()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);
    press(Qt::Key_BracketRight);
    QCOMPARE(pane(1)->player()->speed(), 1.5);
    QTRY_COMPARE(pane(1)->player()->player()->playbackRate(), 1.5);
    press(Qt::Key_BracketLeft);
    press(Qt::Key_BracketLeft);
    QCOMPARE(pane(1)->player()->speed(), 0.5);
    // The next file keeps the speed.
    press(Qt::Key_Down);
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/b.mp4")));
    QTRY_COMPARE(pane(1)->player()->player()->playbackRate(), 0.5);
    // Shift+Enter: the player fills the pane, keys still work, Escape
    // brings the list back and does not leave Sort mode.
    const int small = pane(1)->player()->height();
    press(Qt::Key_Return, Qt::ShiftModifier);
    QTRY_VERIFY(pane(1)->isBigPlayer());
    QTRY_VERIFY(pane(1)->player()->height() > small);
    QVERIFY(QApplication::focusWidget() && pane(1)->isAncestorOf(QApplication::focusWidget()));
    press(Qt::Key_Space);
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PausedState);
    press(Qt::Key_Escape);
    QTRY_VERIFY(!pane(1)->isBigPlayer());
    QTest::qWait(100);
    QVERIFY(page()->isVisible());
    QVERIFY(!page()->statusText().contains(QStringLiteral("Esc again")));
}

void SortModeTest::keysStayAfterClickingThePathBar()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    // Anything in a pane that takes focus but is not for typing hands it
    // back to the list.
    QWidget *crumb = nullptr;
    for (QAbstractButton *button : pane(1)->navigator()->findChildren<QAbstractButton *>())
        if (button->isVisible() && button->focusPolicy() != Qt::NoFocus)
            crumb = button;
    QVERIFY(crumb);
    crumb->setFocus(Qt::MouseFocusReason);
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    press(Qt::Key_Down);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("b.mp4"));
}

void SortModeTest::redoOfARenameSelectsItAgain()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("c.mp4"));
    QVERIFY(page()->operations()->rename(url(QStringLiteral("src/c.mp4")), QStringLiteral("keep.mp4")));
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("keep.mp4"));
    QTRY_COMPARE(page()->operations()->runningCount(), 0);
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("c.mp4"));
    QTRY_COMPARE(page()->operations()->runningCount(), 0);
    press(Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("src/keep.mp4"))), 10000);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("keep.mp4"));
    // Space plays it under its new name.
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/keep.mp4")));
}

void SortModeTest::escapeTwiceReturnsToBrowse()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    press(Qt::Key_Escape);
    QTest::qWait(100);
    QVERIFY(page()->isVisible());
    QVERIFY(page()->statusText().contains(QStringLiteral("Esc again")));
    press(Qt::Key_Escape);
    QTRY_VERIFY(mWindow->actionCollection()->action(QStringLiteral("browse"))->isChecked());
    QTRY_VERIFY(!page()->isVisible());
}

void SortModeTest::leavingStopsPlayersAndSpaceResumes()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->player()->position() > 1000, 10000);
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(pane(1)->player()->source().isEmpty());
    mWindow->actionCollection()->action(QStringLiteral("sorter"))->trigger();
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    QCOMPARE(pane(1)->player()->item().name(), QStringLiteral("a.mp4"));
    QVERIFY(pane(1)->player()->source().isEmpty());
    press(Qt::Key_Space);
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->player()->position() > 900, 10000);
}

void SortModeTest::paneCountAndFoldersPersist()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst")), url(QStringLiteral("other"))});
    QCOMPARE(page()->paneCount(), 3);
    page()->setMuted(true);
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    delete mWindow;
    mWindow = new MainWindow;
    mWindow->resize(1500, 900);
    mWindow->setInitialUrl(url(QStringLiteral("src")));
    mWindow->show();
    QVERIFY(QTest::qWaitForWindowExposed(mWindow));
    mWindow->actionCollection()->action(QStringLiteral("sorter"))->trigger();
    QCOMPARE(page()->paneCount(), 3);
    QTRY_VERIFY(pane(2)->url().matches(url(QStringLiteral("dst")), QUrl::StripTrailingSlash));
    QVERIFY(pane(3)->url().matches(url(QStringLiteral("other")), QUrl::StripTrailingSlash));
    QVERIFY(page()->isMuted());
    // Fewer panes, then more: the third comes back where it was.
    page()->setPaneCount(2);
    QCOMPARE(page()->paneCount(), 2);
    page()->setPaneCount(3);
    QTRY_VERIFY(pane(3)->url().matches(url(QStringLiteral("other")), QUrl::StripTrailingSlash));
}

void SortModeTest::sortShortcutsAreUnambiguous()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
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
    // The mode's own key comes back to it from the wall.
    QAction *sorter = mWindow->actionCollection()->action(QStringLiteral("sorter"));
    QVERIFY(!sorter->shortcut().isEmpty());
    mWindow->actionCollection()->action(QStringLiteral("video_wall"))->trigger();
    QTRY_VERIFY(!page()->isVisible());
    const QKeyCombination combination = sorter->shortcut()[0];
    QTest::keyClick(mWindow, combination.key(), combination.keyboardModifiers());
    QTRY_VERIFY(page()->isVisible());
}

void SortModeTest::clickingAnotherPanesPlayerMovesFocus()
{
    QVERIFY(QFile::copy(mOtherVideo, path(QStringLiteral("dst/b.mp4"))));
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);

    makeCurrent(pane(2), QStringLiteral("b.mp4"));
    QTRY_COMPARE(pane(2)->player()->source(), url(QStringLiteral("dst/b.mp4")));
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->view()->hasFocus());
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PausedState);

    auto video1 = pane(1)->player()->findChild<QVideoWidget *>();
    QVERIFY(video1);
    QTest::mouseClick(video1, Qt::LeftButton);
    QTRY_COMPARE(page()->activePane(), pane(1));
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    QCOMPARE(pane(1)->selectedUrls(), QList<QUrl>{url(QStringLiteral("src/a.mp4"))});

    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/a.mp4"))), 10000);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("dst/b.mp4"))));
    QTRY_COMPARE(page()->operations()->runningCount(), 0);

    // Clicking the speaker button in another pane also moves keyboard focus there.
    makeCurrent(pane(1), QStringLiteral("c.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/c.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);
    makeCurrent(pane(2), QStringLiteral("b.mp4"));
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->view()->hasFocus());

    auto sound1 = pane(1)->player()->findChild<QToolButton *>(QStringLiteral("sortPlayerSound"));
    QVERIFY(sound1);
    QVERIFY(sound1->isVisible());
    QVERIFY(sound1->isEnabled());
    QTest::mouseClick(sound1, Qt::LeftButton);
    QTRY_COMPARE(page()->activePane(), pane(1));
    QTRY_VERIFY(pane(1)->view()->hasFocus());

    press(Qt::Key_Delete);
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(path(QStringLiteral("src/c.mp4"))), 10000);
    QVERIFY(QFileInfo::exists(path(QStringLiteral("dst/b.mp4"))));
    QTRY_COMPARE(page()->operations()->runningCount(), 0);
}

void SortModeTest::bigPlayerFocusAndPaneCountShrinking()
{
    QVERIFY(QFile::copy(mOtherVideo, path(QStringLiteral("dst/b.mp4"))));
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(2), QStringLiteral("b.mp4"));
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);

    press(Qt::Key_Return, Qt::ShiftModifier);
    QTRY_VERIFY(pane(1)->isBigPlayer());
    QTRY_VERIFY(QApplication::focusWidget() && pane(1)->isAncestorOf(QApplication::focusWidget()));

    // Tab to Pane 2 and back to Pane 1 keeps focus inside Pane 1's big player.
    press(Qt::Key_Tab);
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->view()->hasFocus());
    press(Qt::Key_Tab);
    QTRY_COMPARE(page()->activePane(), pane(1));
    QVERIFY(pane(1)->isBigPlayer());
    QTRY_VERIFY(QApplication::focusWidget() && pane(1)->isAncestorOf(QApplication::focusWidget()));

    // Ctrl+1 from Pane 2 also moves keyboard focus back into Pane 1.
    press(Qt::Key_Tab);
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->view()->hasFocus());
    press(Qt::Key_1, Qt::ControlModifier);
    QTRY_COMPARE(page()->activePane(), pane(1));
    QVERIFY(pane(1)->isBigPlayer());
    QTRY_VERIFY(QApplication::focusWidget() && pane(1)->isAncestorOf(QApplication::focusWidget()));

    // Alt+2 acts on Pane 1's selection rather than Pane 2's.
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/a.mp4"))), 10000);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("dst/b.mp4"))));
    QTRY_COMPARE(page()->operations()->runningCount(), 0);

    // Leaving Sort mode and returning keeps focus inside Pane 1 with Big Player active.
    QVERIFY(pane(1)->isBigPlayer());
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(!page()->isVisible());
    mWindow->actionCollection()->action(QStringLiteral("sorter"))->trigger();
    QTRY_VERIFY(page()->isVisible());
    QCOMPARE(page()->activePane(), pane(1));
    QVERIFY(pane(1)->isBigPlayer());
    QTRY_VERIFY(QApplication::focusWidget() && pane(1)->isAncestorOf(QApplication::focusWidget()));

    // Ctrl+F exits Big Player and focuses the filter field.
    press(Qt::Key_F, Qt::ControlModifier);
    QTRY_VERIFY(!pane(1)->isBigPlayer());
    QTRY_VERIFY(pane(1)->filterField()->hasFocus());

    // Shrinking pane count while Pane 3 has focus moves focus to Pane 2.
    page()->setPaneCount(3);
    QCOMPARE(page()->paneCount(), 3);
    pane(3)->setUrl(url(QStringLiteral("other")));
    QTRY_VERIFY(pane(3)->isVisible());
    pane(3)->focusList();
    QTRY_VERIFY(pane(3)->view()->hasFocus());
    QTRY_COMPARE(page()->activePane(), pane(3));
    page()->setPaneCount(2);
    QCOMPARE(page()->paneCount(), 2);
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->view()->hasFocus());
}

void SortModeTest::doubleClickInactivePlayerEnlargesPlaying()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("src"))});
    clickItem(pane(2), QStringLiteral("b.mp4"));
    QTRY_COMPARE(pane(2)->player()->source(), url(QStringLiteral("src/b.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(2)->player()->isPlaying(), 10000);

    clickItem(pane(1), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);
    QTRY_COMPARE(page()->activePane(), pane(1));
    QTRY_COMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PausedState);

    auto video2 = pane(2)->player()->findChild<QVideoWidget *>();
    QVERIFY(video2);
    QTest::mouseDClick(video2, Qt::LeftButton);
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->isBigPlayer());
    QTRY_COMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PlayingState);
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PausedState);
}

void SortModeTest::returningToSortModeResumesClickedBackgroundPlayer()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("src"))});
    clickItem(pane(1), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);

    clickItem(pane(2), QStringLiteral("b.mp4"));
    QTRY_COMPARE(pane(2)->player()->source(), url(QStringLiteral("src/b.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(2)->player()->isPlaying(), 10000);
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_COMPARE(pane(1)->player()->player()->playbackState(), QMediaPlayer::PausedState);

    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(!page()->isVisible());
    QTRY_VERIFY(pane(1)->player()->source().isEmpty());
    QTRY_VERIFY(pane(2)->player()->source().isEmpty());

    mWindow->actionCollection()->action(QStringLiteral("sorter"))->trigger();
    QTRY_VERIFY(page()->isVisible());
    QCOMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->view()->hasFocus());
    QVERIFY(pane(1)->player()->source().isEmpty());

    auto video1 = pane(1)->player()->findChild<QVideoWidget *>();
    QVERIFY(video1);
    QVERIFY(video1->isVisible());
    QTest::mouseClick(video1, Qt::LeftButton);
    QTRY_COMPARE(page()->activePane(), pane(1));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    QTRY_COMPARE_WITH_TIMEOUT(pane(1)->player()->player()->playbackState(), QMediaPlayer::PlayingState, 10000);
}

void SortModeTest::externalRenameUpdatesPlayingSortPlayerAndWallNoReload()
{
#ifndef HAVE_QTDBUS
    QSKIP("Built without QtDBus support");
#else
    if (!QDBusConnection::sessionBus().isConnected())
        QSKIP("No D-Bus session bus available");
#endif
    QVERIFY(QFile::copy(mVideo, path(QStringLiteral("src/sub/inside.mp4"))));
    mWindow->showVideoWall({url(QStringLiteral("src/sub/inside.mp4"))});
    auto wall = mWindow->findChild<VideoWallPage *>();
    QVERIFY(wall);
    QTRY_COMPARE(wall->paneCount(), 1);
    VideoPane *wallPane = wall->panes().first();
    QTRY_COMPARE(wallPane->url(), url(QStringLiteral("src/sub/inside.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(wallPane->player()->position() > 200, 10000);

    openSort({url(QStringLiteral("src")), url(QStringLiteral("src/sub"))});
    makeCurrent(pane(2), QStringLiteral("inside.mp4"));
    QTRY_COMPARE(pane(2)->player()->source(), url(QStringLiteral("src/sub/inside.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(2)->player()->isPlaying(), 10000);

    // Same-disk folder rename updates the wall without reloading and updates the playing Sort player.
    QSignalSpy trackChanges(wallPane, &VideoPane::currentTrackChanged);
    auto renameDir = KIO::rename(url(QStringLiteral("src/sub")), url(QStringLiteral("src/archive")), KIO::HideProgressInfo);
    QVERIFY(renameDir->exec());
    QTRY_COMPARE(wallPane->url(), url(QStringLiteral("src/archive/inside.mp4")));
    QCOMPARE(trackChanges.count(), 0);
    QTRY_VERIFY(pane(2)->url().matches(url(QStringLiteral("src/archive")), QUrl::StripTrailingSlash));
    QTRY_COMPARE(pane(2)->player()->item().url(), url(QStringLiteral("src/archive/inside.mp4")));
    QVERIFY(pane(2)->player()->item().size() > 0);

    // Suspending and pressing Space plays the file from its renamed folder.
    waitListed(pane(2), QStringLiteral("inside.mp4"));
    pane(2)->player()->suspend();
    QVERIFY(pane(2)->player()->source().isEmpty());
    pane(2)->focusList();
    QTRY_VERIFY(pane(2)->view()->hasFocus());
    QVERIFY(pane(2)->player()->source().isEmpty());
    press(Qt::Key_Space);
    QTRY_COMPARE(pane(2)->player()->source(), url(QStringLiteral("src/archive/inside.mp4")));
    QTRY_COMPARE_WITH_TIMEOUT(pane(2)->player()->player()->playbackState(), QMediaPlayer::PlayingState, 10000);

    // External rename of a file currently playing in Pane 1 updates item metadata too.
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), url(QStringLiteral("src/a.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);
    auto renameFile = KIO::rename(url(QStringLiteral("src/a.mp4")), url(QStringLiteral("src/ext.mp4")), KIO::HideProgressInfo);
    QVERIFY(renameFile->exec());
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/ext.mp4"))));
    QTRY_COMPARE(pane(1)->player()->item().url(), url(QStringLiteral("src/ext.mp4")));
    QVERIFY(pane(1)->player()->item().size() > 0);
}

void SortModeTest::undoRedoHaveNoRawMnemonicsAndF6IsLocked()
{
    QAction *editLocation = mWindow->actionCollection()->action(QStringLiteral("edit_location"));
    QVERIFY(editLocation);
    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(editLocation->isEnabled());

    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    QVERIFY(!editLocation->isEnabled());

    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/a.mp4"))), 10000);
    QTRY_COMPARE(page()->operations()->runningCount(), 0);
    QTRY_VERIFY(page()->operations()->canUndo());

    QToolButton *undoButton = nullptr;
    QTRY_VERIFY([&] {
        for (QToolButton *button : page()->findChildren<QToolButton *>())
            if (button->toolTip().contains(QStringLiteral("Ctrl+Z")) && !button->toolTip().contains(QStringLiteral("Shift")))
                undoButton = button;
        return undoButton != nullptr;
    }());
    QVERIFY2(!undoButton->text().contains(QLatin1Char('&')), qPrintable(undoButton->text()));
    QVERIFY2(!undoButton->toolTip().contains(QLatin1Char('&')), qPrintable(undoButton->toolTip()));

    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))), 10000);
    QTRY_VERIFY(page()->operations()->canRedo());

    QToolButton *redoButton = nullptr;
    QTRY_VERIFY([&] {
        for (QToolButton *button : page()->findChildren<QToolButton *>())
            if (button->toolTip().contains(QStringLiteral("Ctrl+Shift+Z")))
                redoButton = button;
        return redoButton != nullptr;
    }());
    QVERIFY2(!redoButton->text().contains(QLatin1Char('&')), qPrintable(redoButton->text()));
    QVERIFY2(!redoButton->toolTip().contains(QLatin1Char('&')), qPrintable(redoButton->toolTip()));
    QVERIFY2(!undoButton->text().contains(QLatin1Char('&')), qPrintable(undoButton->text()));
    QVERIFY2(!undoButton->toolTip().contains(QLatin1Char('&')), qPrintable(undoButton->toolTip()));

    mWindow->actionCollection()->action(QStringLiteral("browse"))->trigger();
    QTRY_VERIFY(editLocation->isEnabled());
}

void SortModeTest::plainDropInSameFolderDoesNothing()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    waitListed(pane(1), QStringLiteral("a.mp4"));
    const QStringList before = QDir(path(QStringLiteral("src"))).entryList(QDir::NoDotAndDotDot | QDir::AllEntries, QDir::Name);
    QMimeData data;
    KUrlMimeData::setUrls({url(QStringLiteral("src/a.mp4"))}, {url(QStringLiteral("src/a.mp4"))}, &data);
    QWidget *target = pane(1)->view()->viewport();
    const QPointF point(target->width() / 2.0, target->height() - 10.0);
    QVERIFY(!pane(1)->view()->indexAt(point.toPoint()).isValid());
    // Matches SortView::startDrag() default CopyAction with no Ctrl modifier.
    QDragEnterEvent enter(point.toPoint(), Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(target, &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(point, Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::NoModifier);
    drop.setDropAction(Qt::CopyAction);
    QApplication::sendEvent(target, &drop);

    QTest::qWait(400);
    QVERIFY(!QApplication::activePopupWidget());
    for (QWidget *widget : QApplication::topLevelWidgets())
        QVERIFY(!(qobject_cast<QDialog *>(widget) && widget->isVisible() && widget->inherits("KIO::RenameDialog")));
    QCOMPARE(page()->operations()->runningCount(), 0);
    QCOMPARE(QDir(path(QStringLiteral("src"))).entryList(QDir::NoDotAndDotDot | QDir::AllEntries, QDir::Name), before);
}

void SortModeTest::controlDropCopiesInSameFolder()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    waitListed(pane(1), QStringLiteral("a.mp4"));
    QMimeData data;
    KUrlMimeData::setUrls({url(QStringLiteral("src/a.mp4"))}, {url(QStringLiteral("src/a.mp4"))}, &data);
    QWidget *target = pane(1)->view()->viewport();
    const QPointF point(target->width() / 2.0, target->height() - 10.0);
    QVERIFY(!pane(1)->view()->indexAt(point.toPoint()).isValid());
    QDragEnterEvent enter(point.toPoint(), Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::ControlModifier);
    QApplication::sendEvent(target, &enter);
    QVERIFY(enter.isAccepted());
    QDropEvent drop(point, Qt::CopyAction | Qt::MoveAction, &data, Qt::LeftButton, Qt::ControlModifier);
    drop.setDropAction(Qt::CopyAction);
    QApplication::sendEvent(target, &drop);

    QPointer<QDialog> question;
    QTRY_VERIFY_WITH_TIMEOUT(
        [&question] {
            for (QWidget *widget : QApplication::topLevelWidgets())
                if (auto dialog = qobject_cast<QDialog *>(widget); dialog && dialog->isVisible() && dialog->inherits("KIO::RenameDialog"))
                    question = dialog;
            return !question.isNull();
        }(),
        10000);
    QPushButton *dismiss = nullptr;
    for (QPushButton *button : question->findChildren<QPushButton *>()) {
        if (!button->isVisible())
            continue;
        const QString label = button->text().remove(QLatin1Char('&'));
        if (label == QStringLiteral("Cancel") || label == QStringLiteral("Skip")) {
            dismiss = button;
            break;
        }
    }
    QVERIFY(dismiss);
    dismiss->click();
    QTRY_VERIFY_WITH_TIMEOUT(!question || !question->isVisible(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(page()->operations()->runningCount(), 0, 10000);
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
}

void SortModeTest::fileMovedKeepsUnsavedDocumentEdits()
{
#ifndef HAVE_QTDBUS
    QSKIP("Built without QtDBus support");
#else
    if (!QDBusConnection::sessionBus().isConnected())
        QSKIP("No D-Bus session bus available");
#endif
    QImage image(32, 24, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    const QUrl original = url(QStringLiteral("src/edit.png"));
    const QUrl renamed = url(QStringLiteral("src/edit-renamed.png"));
    QVERIFY(image.save(original.toLocalFile(), "png"));

    Document::Ptr doc = DocumentFactory::instance()->load(original);
    doc->waitUntilLoaded();
    auto op = new TransformImageOperation(ROT_90);
    op->applyToDocument(doc);
    QTRY_VERIFY(DocumentFactory::instance()->modifiedDocumentList().contains(original));

    // External/KIO rename announces FileMoved over D-Bus; unsaved edits must stay intact.
    auto rename = KIO::rename(original, renamed, KIO::HideProgressInfo);
    QVERIFY(rename->exec());
    QVERIFY(QFileInfo::exists(renamed.toLocalFile()));
    QTest::qWait(400);
    QVERIFY(DocumentFactory::instance()->modifiedDocumentList().contains(original));

    DocumentFactory::instance()->forget(original);
    QVERIFY(!DocumentFactory::instance()->modifiedDocumentList().contains(original));
}

void SortModeTest::overwriteResetsPlayerPositionButFolderMergeKeepsUnrelated()
{
    QVERIFY(QFile::copy(mOtherVideo, path(QStringLiteral("dst/a.mp4"))));
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(2), QStringLiteral("a.mp4"));
    QTRY_COMPARE(pane(2)->player()->source(), url(QStringLiteral("dst/a.mp4")));
    QTRY_VERIFY_WITH_TIMEOUT(pane(2)->player()->player()->position() > 1500, 10000);

    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    press(Qt::Key_2, Qt::AltModifier);
    QPointer<QDialog> question;
    QTRY_VERIFY_WITH_TIMEOUT(
        [&question] {
            for (QWidget *widget : QApplication::topLevelWidgets())
                if (auto dialog = qobject_cast<QDialog *>(widget); dialog && dialog->isVisible() && dialog->inherits("KIO::RenameDialog"))
                    question = dialog;
            return !question.isNull();
        }(),
        10000);
    QVERIFY(QMetaObject::invokeMethod(question, "overwritePressed"));
    QTRY_COMPARE_WITH_TIMEOUT(page()->operations()->runningCount(), 0, 10000);
    QTRY_VERIFY(!QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    QTRY_VERIFY(pane(2)->player()->source().isEmpty());

    QTRY_VERIFY(!question || !question->isVisible());
    mWindow->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(mWindow));
    // Pressing Space in Pane 2 starts the replacement video from the beginning, not >1.5s.
    pane(2)->focusList();
    QTRY_VERIFY(pane(2)->view()->hasFocus());
    press(Qt::Key_Space);
    QTRY_COMPARE(pane(2)->player()->source(), url(QStringLiteral("dst/a.mp4")));
    QTRY_COMPARE_WITH_TIMEOUT(pane(2)->player()->player()->playbackState(), QMediaPlayer::PlayingState, 10000);
    QVERIFY2(pane(2)->player()->player()->position() < 1000, qPrintable(QString::number(pane(2)->player()->player()->position())));

    // Merging a folder ("Write Into") calls release({dst/sub}, false) and must not touch unrelated files inside it.
    QVERIFY(QDir().mkpath(path(QStringLiteral("dst/sub"))));
    QVERIFY(QFile::copy(mVideo, path(QStringLiteral("dst/sub/inside.mp4"))));
    pane(2)->setUrl(url(QStringLiteral("dst/sub")));
    makeCurrent(pane(2), QStringLiteral("inside.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(2)->player()->player()->position() > 1200, 10000);
    QVERIFY(!pane(2)->player()->release({url(QStringLiteral("dst/sub"))}, false));
    QCOMPARE(pane(2)->player()->source(), url(QStringLiteral("dst/sub/inside.mp4")));
    QVERIFY(pane(2)->player()->isPlaying());
}

void SortModeTest::partialCutPasteKeepsSkippedOnClipboard()
{
    QVERIFY(QFile::copy(mOtherVideo, path(QStringLiteral("dst/keep.mp4"))));
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    page()->operations()->putOnClipboard({url(QStringLiteral("src/a.mp4")), url(QStringLiteral("dst/keep.mp4"))}, true);
    page()->operations()->paste(url(QStringLiteral("dst")));
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/a.mp4"))), 10000);
    QVERIFY(!QFileInfo::exists(path(QStringLiteral("src/a.mp4"))));
    QTRY_COMPARE(page()->operations()->runningCount(), 0);

    const QMimeData *clip = QApplication::clipboard()->mimeData();
    QVERIFY(clip);
    QVERIFY(KIO::isClipboardDataCut(clip));
    QCOMPARE(KUrlMimeData::urlsFromMimeData(clip), QList<QUrl>{url(QStringLiteral("dst/keep.mp4"))});
    QApplication::clipboard()->clear();
}

void SortModeTest::doubleClickManuallyPausedInactivePlayerKeepsPause()
{
    QVERIFY(QFile::copy(mOtherVideo, path(QStringLiteral("dst/b.mp4"))));
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(2), QStringLiteral("b.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(2)->player()->isPlaying(), 10000);
    // Manually pause Pane 2 while it is active.
    press(Qt::Key_Space);
    QTRY_COMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PausedState);

    // Switch to Pane 1, then double-click Pane 2's manually paused video:
    // the first click started it and the double-click takes that back, enlarging it paused.
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);
    auto video2 = pane(2)->player()->findChild<QVideoWidget *>();
    QVERIFY(video2);
    QTest::mouseDClick(video2, Qt::LeftButton);
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->isBigPlayer());
    QTest::qWait(200);
    QCOMPARE(pane(2)->player()->player()->playbackState(), QMediaPlayer::PausedState);
}

void SortModeTest::wheelOnInactiveSeekSliderDoesNotStealFocus()
{
    QVERIFY(QFile::copy(mOtherVideo, path(QStringLiteral("dst/b.mp4"))));
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);
    makeCurrent(pane(2), QStringLiteral("b.mp4"));
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->view()->hasFocus());

    auto seek1 = pane(1)->player()->findChild<QSlider *>();
    QVERIFY(seek1);
    const QPointF center(seek1->rect().center());
    QWheelEvent wheel(center, seek1->mapToGlobal(center), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QApplication::sendEvent(seek1, &wheel);
    QTest::qWait(150);
    QCOMPARE(page()->activePane(), pane(2));
    QVERIFY(pane(2)->view()->hasFocus());
}

void SortModeTest::clickingBreadcrumbInInactivePaneActivatesIt()
{
    QVERIFY(QFile::copy(mOtherVideo, path(QStringLiteral("dst/b.mp4"))));
    openSort({url(QStringLiteral("src/sub")), url(QStringLiteral("dst"))});
    makeCurrent(pane(2), QStringLiteral("b.mp4"));
    QTRY_COMPARE(page()->activePane(), pane(2));
    QTRY_VERIFY(pane(2)->view()->hasFocus());

    QAbstractButton *srcCrumb = nullptr;
    for (QAbstractButton *button : pane(1)->navigator()->findChildren<QAbstractButton *>()) {
        if (button->isVisible() && button->text().remove(QLatin1Char('&')) == QStringLiteral("src")) {
            srcCrumb = button;
            break;
        }
    }
    QVERIFY(srcCrumb);
    QTest::mouseClick(srcCrumb, Qt::LeftButton);
    QTRY_VERIFY(pane(1)->url().matches(url(QStringLiteral("src")), QUrl::StripTrailingSlash));
    QTRY_COMPARE(page()->activePane(), pane(1));
    QTRY_VERIFY(pane(1)->view()->hasFocus());
}

// A playable video made large: the padding sits in a 'free' box, which
// players skip, so the file still plays while it takes a while to copy.
static bool makeLargeVideo(const QString &video, const QString &target, qint64 megabytes)
{
    QFile in(video);
    QFile out(target);
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly))
        return false;
    if (out.write(in.readAll()) != in.size())
        return false;
    const qint64 padding = megabytes * 1024 * 1024;
    QByteArray header(16, '\0');
    const quint64 boxSize = quint64(padding) + 16;
    header[3] = 1; // 64-bit size follows the type
    header.replace(4, 4, "free");
    for (int i = 0; i < 8; ++i)
        header[8 + i] = char((boxSize >> (56 - 8 * i)) & 0xff);
    if (out.write(header) != header.size())
        return false;
    QByteArray block(16 * 1024 * 1024, Qt::Uninitialized);
    for (qsizetype i = 0; i + 4 <= block.size(); i += 4)
        qToUnaligned(QRandomGenerator::global()->generate(), block.data() + i);
    for (qint64 written = 0; written < padding; written += block.size())
        if (out.write(block.constData(), qMin<qint64>(block.size(), padding - written)) < 0)
            return false;
    return out.flush();
}

// A move that takes seconds, between two folders on different disks named by
// GHAWREN_SORT_SLOW_FROM and GHAWREN_SORT_SLOW_TO; scripts/test-sort-disks.sh
// runs it. Everything it writes goes into temporary folders it removes.
void SortModeTest::slowMoveBetweenDisks()
{
    const QString fromRoot = qEnvironmentVariable("GHAWREN_SORT_SLOW_FROM");
    const QString toRoot = qEnvironmentVariable("GHAWREN_SORT_SLOW_TO");
    if (fromRoot.isEmpty() || toRoot.isEmpty())
        QSKIP("GHAWREN_SORT_SLOW_FROM and GHAWREN_SORT_SLOW_TO name no folders on two disks");
    const qint64 megabytes = qEnvironmentVariableIntValue("GHAWREN_SORT_SLOW_MB") > 0 ? qEnvironmentVariableIntValue("GHAWREN_SORT_SLOW_MB") : 4096;
    QTemporaryDir fromDir(fromRoot + QStringLiteral("/ghawren-sort-check-XXXXXX"));
    QTemporaryDir toDir(toRoot + QStringLiteral("/ghawren-sort-check-XXXXXX"));
    QVERIFY2(fromDir.isValid() && toDir.isValid(), "cannot write to both folders");
    const QString src = fromDir.path();
    const QString dst = toDir.path();
    const QUrl big = QUrl::fromLocalFile(src + QStringLiteral("/big.mp4"));
    const QUrl moved = QUrl::fromLocalFile(dst + QStringLiteral("/big.mp4"));
    QElapsedTimer timer;
    timer.start();
    QVERIFY(makeLargeVideo(mVideo, big.toLocalFile(), megabytes));
    const qint64 bigSize = QFileInfo(big.toLocalFile()).size();
    qInfo("wrote %lld MB in %lld ms", bigSize / (1024 * 1024), timer.elapsed());
    QVERIFY(QFile::copy(mOtherVideo, src + QStringLiteral("/next.mp4")));
    QVERIFY(QFile::copy(mVideo, src + QStringLiteral("/other.mp4")));

    // The wall holds the big file open, as it would when it plays there.
    mWindow->showVideoWall({big});
    auto wall = mWindow->findChild<VideoWallPage *>();
    QTRY_COMPARE(wall->paneCount(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(wall->panes().first()->player()->position() > 300, 10000);
    openSort({QUrl::fromLocalFile(src), QUrl::fromLocalFile(dst)});
    makeCurrent(pane(1), QStringLiteral("big.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->player()->position() > 300, 10000);

    // Away it goes; the next file plays at once.
    timer.restart();
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_COMPARE(pane(1)->player()->source(), QUrl::fromLocalFile(src + QStringLiteral("/next.mp4")));
    QVERIFY2(page()->operations()->runningCount() == 1,
             qPrintable(QStringLiteral("the move ended within %1 ms; make GHAWREN_SORT_SLOW_MB larger").arg(timer.elapsed())));
    // Meanwhile the big file is greyed out and nothing can touch it.
    const QModelIndex row = indexOf(pane(1), QStringLiteral("big.mp4"));
    QVERIFY(row.isValid());
    QVERIFY(!(row.flags() & Qt::ItemIsSelectable));
    QVERIFY(row.data(Qt::FontRole).value<QFont>().italic());
    QVERIFY(page()->statusText().contains(QStringLiteral("Moving big.mp4")));
    clickItem(pane(1), QStringLiteral("big.mp4"));
    QTest::qWait(300);
    QCOMPARE(pane(1)->player()->source(), QUrl::fromLocalFile(src + QStringLiteral("/next.mp4")));
    QVERIFY(!pane(1)->selectedUrls().contains(big));
    SortOperations *operations = page()->operations();
    QVERIFY(!operations->move({big}, QUrl::fromLocalFile(src + QStringLiteral("/.."))));
    QVERIFY(!operations->trash({big}));
    QVERIFY(!operations->rename(big, QStringLiteral("renamed.mp4")));
    // The folder being written into stays put too.
    QVERIFY(!operations->trash({QUrl::fromLocalFile(dst)}));
    QVERIFY(!operations->move({QUrl::fromLocalFile(dst)}, QUrl::fromLocalFile(src)));
    // Undo would take back the step before; it waits.
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("Still working")));
    // Other files carry on as usual.
    makeCurrent(pane(1), QStringLiteral("other.mp4"));
    QTRY_COMPARE(pane(1)->player()->source(), QUrl::fromLocalFile(src + QStringLiteral("/other.mp4")));
    QVERIFY2(operations->runningCount() == 1, "the move ended before everything was checked; make GHAWREN_SORT_SLOW_MB larger");

    QTRY_COMPARE_WITH_TIMEOUT(operations->runningCount(), 0, 300000);
    qInfo("moved %lld MB across disks in %lld ms", bigSize / (1024 * 1024), timer.elapsed());
    QCOMPARE(QFileInfo(moved.toLocalFile()).size(), bigSize);
    QVERIFY(!QFileInfo::exists(big.toLocalFile()));
    QVERIFY(QDir(dst).entryList({QStringLiteral("*.part")}, QDir::Files | QDir::Hidden).isEmpty());
    QTRY_VERIFY(!listed(pane(1), QStringLiteral("big.mp4")));
    waitListed(pane(2), QStringLiteral("big.mp4"));
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("Moved big.mp4")));
    QTRY_VERIFY(!(indexOf(pane(2), QStringLiteral("big.mp4")).data(Qt::FontRole).value<QFont>().italic()));
    // The wall follows, and its video plays on from the new place.
    QCOMPARE(wall->panes().first()->url(), moved);
    mWindow->actionCollection()->action(QStringLiteral("video_wall"))->trigger();
    wall->togglePauseAll();
    QTRY_COMPARE_WITH_TIMEOUT(wall->panes().first()->player()->playbackState(), QMediaPlayer::PlayingState, 10000);
    const qint64 before = wall->panes().first()->player()->position();
    QTRY_VERIFY_WITH_TIMEOUT(wall->panes().first()->player()->position() > before + 300, 10000);
    wall->clear();

    // Undo brings it back across the disks.
    mWindow->actionCollection()->action(QStringLiteral("sorter"))->trigger();
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    timer.restart();
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(big.toLocalFile()).size() == bigSize && !QFileInfo::exists(moved.toLocalFile()), 300000);
    qInfo("undo moved it back in %lld ms", timer.elapsed());
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("big.mp4"));

    // Stopped halfway: the file stays whole where it was, and nothing half
    // copied is left at the other end.
    QTRY_COMPARE(operations->runningCount(), 0);
    makeCurrent(pane(1), QStringLiteral("big.mp4"));
    timer.restart();
    press(Qt::Key_2, Qt::AltModifier);
    QTRY_COMPARE(operations->runningCount(), 1);
    QTest::qWait(400);
    QToolButton *stop = nullptr;
    for (QToolButton *button : page()->findChildren<QToolButton *>())
        if (button->isVisible() && button->text() == QStringLiteral("Stop"))
            stop = button;
    QVERIFY2(stop && operations->runningCount() == 1, "the move ended before Stop could be pressed; make GHAWREN_SORT_SLOW_MB larger");
    stop->click();
    QTRY_COMPARE_WITH_TIMEOUT(operations->runningCount(), 0, 30000);
    qInfo("stopped after %lld ms", timer.elapsed());
    QCOMPARE(QFileInfo(big.toLocalFile()).size(), bigSize);
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(moved.toLocalFile()), 10000);
    QVERIFY(QDir(dst).entryList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot).isEmpty());
    QTRY_VERIFY(!(indexOf(pane(1), QStringLiteral("big.mp4")).data(Qt::FontRole).value<QFont>().italic()));
    QVERIFY(indexOf(pane(1), QStringLiteral("big.mp4")).flags() & Qt::ItemIsSelectable);

    // A copy leaves the original where it is, but out of reach until done.
    makeCurrent(pane(1), QStringLiteral("big.mp4"));
    press(Qt::Key_2, Qt::ControlModifier | Qt::AltModifier);
    QTRY_COMPARE(operations->runningCount(), 1);
    QVERIFY(!operations->trash({big}));
    QVERIFY(!operations->move({big}, QUrl::fromLocalFile(dst)));
    QVERIFY(operations->runningCount() == 1);
    QTRY_COMPARE_WITH_TIMEOUT(operations->runningCount(), 0, 300000);
    QCOMPARE(QFileInfo(moved.toLocalFile()).size(), bigSize);
    QCOMPARE(QFileInfo(big.toLocalFile()).size(), bigSize);
    QVERIFY(QFile::remove(moved.toLocalFile()));

    // The trash on this disk, and back.
    makeCurrent(pane(1), QStringLiteral("next.mp4"));
    press(Qt::Key_Delete);
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(src + QStringLiteral("/next.mp4")), 30000);
    QTRY_COMPARE(operations->runningCount(), 0);
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(src + QStringLiteral("/next.mp4")), 30000);
}

// Screenshots of a realistic sorting session, for looking at rather than
// checking: only when GHAWREN_TEST_SCREENSHOTS names a folder.
static DuplicateFile duplicate(const QString &path, qint64 size, qint64 modified, const QString &hash = {}, QSize dimensions = {}, qreal seconds = 0)
{
    return {QUrl::fromLocalFile(path), size, modified, hash, dimensions, seconds};
}

static bool savePicture(const QString &path, const QSize &size, int quality = -1)
{
    QImage image(800, 600, QImage::Format_RGB32);
    QLinearGradient sky(0, 0, 800, 600);
    sky.setColorAt(0, QColor(30, 60, 160));
    sky.setColorAt(1, QColor(240, 170, 90));
    QPainter painter(&image);
    painter.fillRect(image.rect(), sky);
    painter.setBrush(QColor(250, 240, 200));
    painter.drawEllipse(QPoint(560, 180), 90, 90);
    painter.setBrush(QColor(20, 50, 30));
    painter.drawPolygon(QPolygon({QPoint(0, 600), QPoint(180, 260), QPoint(330, 600)}));
    painter.drawPolygon(QPolygon({QPoint(260, 600), QPoint(470, 330), QPoint(720, 600)}));
    painter.end();
    return image.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).save(path, nullptr, quality);
}

void SortModeTest::makeDuplicates()
{
    // src holds a.mp4 and c.mp4 with the same bytes, and b.mp4 of its own.
    const QString ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    QProcess encoder;
    encoder.start(ffmpeg,
                  {QStringLiteral("-loglevel"),
                   QStringLiteral("error"),
                   QStringLiteral("-i"),
                   mOtherVideo,
                   QStringLiteral("-vf"),
                   QStringLiteral("scale=128:72"),
                   QStringLiteral("-c:v"),
                   QStringLiteral("mpeg4"),
                   QStringLiteral("-y"),
                   path(QStringLiteral("dst/b smaller.mp4"))});
    QVERIFY(encoder.waitForFinished(20000) && encoder.exitCode() == 0);
    QVERIFY(savePicture(path(QStringLiteral("src/hills.png")), QSize(800, 600)));
    QVERIFY(savePicture(path(QStringLiteral("src/sub/hills.jpg")), QSize(400, 300), 80));
}

bool SortModeTest::searchDuplicates()
{
    if (DuplicateFinder::program().isEmpty())
        return false;
    press(Qt::Key_D, Qt::ControlModifier);
    DuplicatesView *view = page()->duplicates();
    QSignalSpy finished(view, &DuplicatesView::searchFinished);
    [&] {
        QTRY_VERIFY(view->list()->hasFocus());
        press(Qt::Key_F5);
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 60000);
    }();
    return finished.size() == 1;
}

void SortModeTest::duplicateRulesKeepTheRightFile()
{
    using Keep = DuplicateFinder::Keep;
    const QString hash = QStringLiteral("h1");
    // Of identical files the plain name stays, then the older one.
    const DuplicateGroup identical{duplicate(QStringLiteral("/in/clip (1).mp4"), 10, 100, hash),
                                   duplicate(QStringLiteral("/in/clip.mp4"), 10, 200, hash),
                                   duplicate(QStringLiteral("/keep/clip.mp4"), 10, 150, hash)};
    QCOMPARE(DuplicateFinder::marks(identical, Keep::OneOfIdentical), (QList<bool>{true, true, false}));
    QVERIFY(DuplicateFinder::isIdentical(identical));
    // Similar files are left for the eye, and a cut is never a spare copy.
    const DuplicateGroup similar{duplicate(QStringLiteral("/in/big.mp4"), 900, 100, {}, QSize(1280, 720), 60),
                                 duplicate(QStringLiteral("/in/sharp.mp4"), 500, 200, {}, QSize(1920, 1080), 60.4),
                                 duplicate(QStringLiteral("/in/cut.mp4"), 300, 300, {}, QSize(1280, 720), 41)};
    QCOMPARE(DuplicateFinder::marks(similar, Keep::OneOfIdentical), (QList<bool>{false, false, false}));
    QVERIFY(!DuplicateFinder::isIdentical(similar));
    QCOMPARE(DuplicateFinder::marks(similar, Keep::BestQuality), (QList<bool>{true, false, false}));
    QCOMPARE(DuplicateFinder::marks(similar, Keep::Biggest), (QList<bool>{false, true, false}));
    QCOMPARE(DuplicateFinder::marks(similar, Keep::Oldest), (QList<bool>{false, true, false}));
    QCOMPARE(DuplicateFinder::marks(similar, Keep::Newest), (QList<bool>{false, false, false}));
    // Keeping a folder's own marks only what is elsewhere, and nothing when
    // the folder has no copy.
    const QString kept = QFileInfo(path(QStringLiteral("dst"))).canonicalFilePath();
    const DuplicateGroup across{duplicate(kept + QStringLiteral("/x.mp4"), 10, 100, hash), duplicate(QStringLiteral("/in/x.mp4"), 10, 50, hash)};
    QCOMPARE(DuplicateFinder::marks(across, Keep::InFolder, url(QStringLiteral("dst"))), (QList<bool>{false, true}));
    QCOMPARE(DuplicateFinder::marks(identical, Keep::InFolder, url(QStringLiteral("dst"))), (QList<bool>{false, false, false}));
    // Groups of different searches that share a file become one, with what
    // each of them knew.
    const QList<DuplicateGroup> merged = DuplicateFinder::merged(
        {{duplicate(QStringLiteral("/a"), 10, 1, hash), duplicate(QStringLiteral("/b"), 10, 2, hash)},
         {duplicate(QStringLiteral("/p"), 900, 1), duplicate(QStringLiteral("/q"), 800, 1)},
         {duplicate(QStringLiteral("/b"), 10, 2, {}, QSize(64, 48), 5), duplicate(QStringLiteral("/c"), 20, 3, {}, QSize(32, 24), 5)}});
    QCOMPARE(merged.size(), 2);
    QCOMPARE(merged[0].size(), 2);
    QCOMPARE(merged[1].size(), 3);
    QCOMPARE(merged[1][0].url.path(), QStringLiteral("/c"));
    QCOMPARE(merged[1][2].hash, hash);
    QCOMPARE(merged[1][2].dimensions, QSize(64, 48));
    // Both shapes czkawka writes.
    QCOMPARE(DuplicateFinder::parse(R"({"5":[[{"path":"/a","size":5,"modified_date":7,"hash":"z"},{"path":"/b","size":5,"modified_date":8,"hash":"z"}]]})").value(0).size(), 2);
    const auto video = DuplicateFinder::parse(R"([[{"path":"/a","size":5,"width":4,"height":3,"duration":1.5},{"path":"/b","size":6,"width":null}]])");
    QCOMPARE(video.value(0).value(0).seconds, 1.5);
    QCOMPARE(video.value(0).value(0).dimensions, QSize(4, 3));
    QVERIFY(DuplicateFinder::parse("[]").isEmpty());
    QVERIFY(DuplicateFinder::parse("{}").isEmpty());
}

void SortModeTest::duplicatesAreFoundTrashedAndUndone()
{
    makeDuplicates();
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("a.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->isPlaying(), 10000);
    if (!searchDuplicates())
        QSKIP("czkawka_cli is not installed: run scripts/fetch-czkawka.sh");
    DuplicatesView *view = page()->duplicates();
    QVERIFY(view->isVisible());
    QVERIFY(!pane(1)->isVisible());
    QVERIFY(!pane(1)->player()->isPlaying());
    // The same bytes, the smaller video in the other folder, and the
    // smaller picture in a subfolder.
    QCOMPARE(view->groupCount(), 3);
    // Only the identical copy comes ticked.
    const QList<QUrl> marked = view->markedUrls();
    QCOMPARE(marked.size(), 1);
    QVERIFY(marked.first() == url(QStringLiteral("src/a.mp4")) || marked.first() == url(QStringLiteral("src/c.mp4")));

    // The arrow keys go from file to file, past the groups' headings.
    press(Qt::Key_Home);
    QSet<QUrl> visited{view->currentUrl()};
    for (int i = 0; i < 5; ++i) {
        press(Qt::Key_Down);
        visited.insert(view->currentUrl());
    }
    QCOMPARE(visited.size(), 6);
    QVERIFY(!visited.contains(QUrl()));
    press(Qt::Key_P);
    press(Qt::Key_P);
    QCOMPARE(view->list()->indexOfTopLevelItem(view->list()->currentItem()->parent()), 0);
    press(Qt::Key_Up);
    QVERIFY(view->currentUrl().isValid());

    // The copies play side by side, only the current one heard.
    view->setCurrentUrl(url(QStringLiteral("src/b.mp4")));
    QCOMPARE(view->players().size(), 2);
    for (SortPlayer *player : view->players())
        QTRY_VERIFY_WITH_TIMEOUT(player->player()->position() > 200, 10000);
    const QList<SortPlayer *> shown = view->players();
    QCOMPARE(std::count_if(shown.cbegin(), shown.cend(), [](SortPlayer *player) {
                 return player->isAudible();
             }),
             1);
    press(Qt::Key_Space);
    for (SortPlayer *player : view->players())
        QTRY_COMPARE(player->player()->playbackState(), QMediaPlayer::PausedState);
    // K keeps this one: the other is ticked. X does not untick the last.
    press(Qt::Key_K);
    QVERIFY(view->markedUrls().contains(url(QStringLiteral("dst/b smaller.mp4"))));
    press(Qt::Key_X);
    QVERIFY(!view->markedUrls().contains(url(QStringLiteral("src/b.mp4"))));
    QVERIFY(page()->statusText().contains(QStringLiteral("One file of each group stays")));

    press(Qt::Key_Return, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(path(QStringLiteral("dst/b smaller.mp4"))), 10000);
    QTRY_VERIFY(!QFileInfo::exists(marked.first().toLocalFile()));
    QVERIFY(QFileInfo::exists(path(QStringLiteral("src/b.mp4"))));
    QCOMPARE(QFileInfo::exists(path(QStringLiteral("src/a.mp4"))) + QFileInfo::exists(path(QStringLiteral("src/c.mp4"))), 1);
    QTRY_COMPARE(view->groupCount(), 1);
    // Still in the list, on the group that is left.
    QTRY_VERIFY(view->list()->hasFocus());
    QTRY_VERIFY(view->currentUrl().fileName().startsWith(QStringLiteral("hills")));

    // Undo brings files and groups back.
    QTRY_VERIFY(page()->operations()->canUndo());
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("dst/b smaller.mp4"))), 10000);
    QTRY_COMPARE(view->groupCount(), 3);
    QVERIFY(QFileInfo::exists(marked.first().toLocalFile()));

    // Best quality ticks the smaller picture too.
    view->mark(DuplicateFinder::Keep::BestQuality);
    QVERIFY(view->markedUrls().contains(url(QStringLiteral("src/sub/hills.jpg"))));
    QVERIFY(view->markedUrls().contains(url(QStringLiteral("dst/b smaller.mp4"))));
    QCOMPARE(view->markedUrls().size(), 3);

    // Enter shows the file in its folder; Ctrl+D comes back to the results.
    view->setCurrentUrl(url(QStringLiteral("src/sub/hills.jpg")));
    press(Qt::Key_Return);
    QVERIFY(!page()->isDuplicatesVisible());
    QVERIFY(pane(1)->isVisible());
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("hills.jpg"));
    QTRY_VERIFY(pane(1)->view()->hasFocus());
    press(Qt::Key_D, Qt::ControlModifier);
    QVERIFY(page()->isDuplicatesVisible());
    QCOMPARE(view->groupCount(), 3);
    // One Escape leaves the duplicates, not Sort mode.
    press(Qt::Key_Escape);
    QTRY_VERIFY(!page()->isDuplicatesVisible());
    QVERIFY(page()->isVisible());
    for (SortPlayer *player : view->players())
        QVERIFY(!player->isPlaying());
}

void SortModeTest::duplicatesLeaveChangedAndLastFilesAlone()
{
    openSort({url(QStringLiteral("src")), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("b.mp4"));
    if (!searchDuplicates())
        QSKIP("czkawka_cli is not installed: run scripts/fetch-czkawka.sh");
    DuplicatesView *view = page()->duplicates();
    QCOMPARE(view->groupCount(), 1);
    const QUrl spare = view->markedUrls().value(0);
    const QUrl stays = spare == url(QStringLiteral("src/a.mp4")) ? url(QStringLiteral("src/c.mp4")) : url(QStringLiteral("src/a.mp4"));
    // While one copy is on its way to the trash, the other stays, however
    // fast the keys come.
    view->trashMarked();
    view->setCurrentUrl(spare);
    press(Qt::Key_K);
    press(Qt::Key_Return, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(spare.toLocalFile()), 10000);
    QTest::qWait(500);
    QVERIFY(QFileInfo::exists(stays.toLocalFile()));
    QTRY_VERIFY(page()->operations()->canUndo());
    press(Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(view->groupCount(), 1, 10000);
    view->mark(DuplicateFinder::Keep::OneOfIdentical);
    QCOMPARE(view->markedUrls(), QList<QUrl>{spare});
    // Del on the whole group leaves it alone.
    view->list()->selectAll();
    press(Qt::Key_Delete);
    QTRY_VERIFY(page()->statusText().contains(QStringLiteral("left alone")));
    // The one that would stay was replaced meanwhile: the other is no spare
    // copy any more.
    const QString kept = stays.toLocalFile();
    QVERIFY(QFile::remove(kept));
    QVERIFY(QFile::copy(mOtherVideo, kept));
    view->trashMarked();
    QTest::qWait(500);
    QVERIFY(QFileInfo::exists(spare.toLocalFile()));
    // It is back but the marked one changed.
    QVERIFY(QFile::remove(kept));
    QVERIFY(QFile::copy(mVideo, kept));
    QFile file(spare.toLocalFile());
    QVERIFY(file.open(QIODevice::Append));
    file.write("more");
    file.close();
    view->trashMarked();
    QTest::qWait(500);
    QVERIFY(QFileInfo::exists(spare.toLocalFile()));
    QVERIFY(QFileInfo::exists(kept));
    QCOMPARE(page()->operations()->runningCount(), 0);
}

void SortModeTest::duplicateSearchStopsAndSeesEachFileOnce()
{
    if (DuplicateFinder::program().isEmpty())
        QSKIP("czkawka_cli is not installed: run scripts/fetch-czkawka.sh");
    // One file reached by a linked folder, a linked file, a folder named
    // twice and one inside another is still one file.
    QVERIFY(QFile::remove(path(QStringLiteral("src/c.mp4"))));
    QVERIFY(QFile::copy(mVideo, path(QStringLiteral("src/sub/only.webm"))));
    QVERIFY(QFile::remove(path(QStringLiteral("src/a.mp4"))));
    QVERIFY(QFile::link(path(QStringLiteral("src")), path(QStringLiteral("linked"))));
    QVERIFY(QFile::link(path(QStringLiteral("src/b.mp4")), path(QStringLiteral("dst/b.mp4"))));
    DuplicateSearch search;
    search.folders = {url(QStringLiteral("src")), url(QStringLiteral("linked")), url(QStringLiteral("src/")), url(QStringLiteral("src/sub")), url(QStringLiteral("dst"))};
    DuplicateFinder finder;
    QSignalSpy finished(&finder, &DuplicateFinder::finished);
    QSignalSpy stopped(&finder, &DuplicateFinder::stopped);
    QSignalSpy failed(&finder, &DuplicateFinder::failed);
    QSignalSpy progress(&finder, &DuplicateFinder::progress);
    finder.start(search);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 60000);
    QVERIFY(finished.first().first().value<QList<DuplicateGroup>>().isEmpty());
    // Numbers came through the pseudo-terminal.
    QVERIFY(std::any_of(progress.cbegin(), progress.cend(), [](const QList<QVariant> &arguments) {
        return arguments.at(1).toInt() >= 0;
    }));
    // A stopped search reports no result, and the next one runs.
    for (int i = 0; i < 12; ++i)
        QVERIFY(encode(QStandardPaths::findExecutable(QStringLiteral("ffmpeg")),
                       QStringLiteral("gradients=size=640x360:rate=25:seed=%1").arg(i + 1),
                       path(QStringLiteral("other/%1.mp4").arg(i))));
    search.folders = {url(QStringLiteral("other"))};
    finder.start(search);
    finder.stop();
    QTRY_COMPARE_WITH_TIMEOUT(stopped.size(), 1, 10000);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finder.isRunning());
    finder.start(search);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 60000);
    // Nothing to search is said, not searched.
    search.folders = {url(QStringLiteral("nowhere"))};
    finder.start(search);
    QCOMPARE(failed.size(), 1);
    QVERIFY(!finder.isRunning());
}

void SortModeTest::duplicatesOnADiskWithoutTrash()
{
    QVERIFY(SortOperations::hasTrash(url(QStringLiteral("src/a.mp4"))));
    const QString disk = qEnvironmentVariable("GHAWREN_SORT_NO_TRASH");
    if (disk.isEmpty())
        QSKIP("GHAWREN_SORT_NO_TRASH names no folder on a disk without a trash");
    mTrashless = new QTemporaryDir(disk + QStringLiteral("/ghawren-no-trash-XXXXXX"));
    const QTemporaryDir &work = *mTrashless;
    QVERIFY(work.isValid());
    const QString first = work.filePath(QStringLiteral("clip.mp4"));
    const QString second = work.filePath(QStringLiteral("clip (1).mp4"));
    QVERIFY(QFile::copy(mVideo, first));
    QVERIFY(QFile::copy(mVideo, second));
    QVERIFY(!SortOperations::hasTrash(QUrl::fromLocalFile(first)));
    openSort({QUrl::fromLocalFile(work.path()), url(QStringLiteral("dst"))});
    makeCurrent(pane(1), QStringLiteral("clip.mp4"));
    QVERIFY(searchDuplicates());
    DuplicatesView *view = page()->duplicates();
    QCOMPARE(view->markedUrls(), QList<QUrl>{QUrl::fromLocalFile(second)});
    QVERIFY(view->findChild<QToolButton *>(QStringLiteral("duplicatesTrash"))->text().startsWith(QStringLiteral("Delete")));
    // Refused, nothing happens; agreed to, it is gone.
    const auto answer = [](bool agree) {
        auto dialog = QApplication::activeModalWidget();
        const auto buttons = dialog ? dialog->findChildren<QPushButton *>() : QList<QPushButton *>();
        for (QPushButton *button : buttons) {
            auto box = qobject_cast<QDialogButtonBox *>(button->parentWidget());
            const auto role = box ? box->buttonRole(button) : QDialogButtonBox::InvalidRole;
            const bool agrees = role == QDialogButtonBox::AcceptRole || role == QDialogButtonBox::YesRole;
            if (box && agrees == agree) {
                button->click();
                return true;
            }
        }
        return false;
    };
    press(Qt::Key_Return, Qt::ControlModifier);
    QTRY_VERIFY(QApplication::activeModalWidget());
    QVERIFY(answer(false));
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QTest::qWait(500);
    QVERIFY(QFileInfo::exists(second));
    QCOMPARE(view->groupCount(), 1);
    view->focusList();
    press(Qt::Key_Return, Qt::ControlModifier);
    QTRY_VERIFY(QApplication::activeModalWidget());
    QVERIFY(answer(true));
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(second), 10000);
    QVERIFY(QFileInfo::exists(first));
    QTRY_COMPARE(view->groupCount(), 0);
}

void SortModeTest::renderedForReview()
{
    const QString screenshots = qEnvironmentVariable("GHAWREN_TEST_SCREENSHOTS");
    if (screenshots.isEmpty())
        QSKIP("GHAWREN_TEST_SCREENSHOTS is not set");
    QVERIFY(QDir().mkpath(screenshots));
    const QString ffmpeg = QStandardPaths::findExecutable(QStringLiteral("ffmpeg"));
    for (const QString &folder : {QStringLiteral("Inbox"), QStringLiteral("Keep/Concerts"), QStringLiteral("Maybe")})
        QVERIFY(QDir().mkpath(path(folder)));
    const QList<std::pair<QString, QString>> clips{{QStringLiteral("Inbox/beach-sunset.mp4"), QStringLiteral("gradients=size=320x180:speed=0.05:rate=15")},
                                                   {QStringLiteral("Inbox/city-timelapse.mp4"), QStringLiteral("cellauto=size=320x180:rate=15")},
                                                   {QStringLiteral("Inbox/concert-2024-front-row.mp4"), QStringLiteral("mandelbrot=size=320x180:rate=15")},
                                                   {QStringLiteral("Inbox/drone-flight.mp4"), QStringLiteral("testsrc2=size=320x180:rate=15")},
                                                   {QStringLiteral("Inbox/screen-recording.mp4"), QStringLiteral("smptebars=size=320x180:rate=15")},
                                                   {QStringLiteral("Keep/birthday-candles.mp4"), QStringLiteral("life=size=320x180:rate=15:mold=10")}};
    for (const auto &[name, source] : clips)
        QVERIFY2(encode(ffmpeg, source, path(name)), qPrintable(name));
    QImage receipt(64, 48, QImage::Format_RGB32);
    receipt.fill(QColor(230, 225, 210));
    QVERIFY(receipt.save(path(QStringLiteral("Inbox/receipt.png"))));
    openSort({url(QStringLiteral("Inbox")), url(QStringLiteral("Keep")), url(QStringLiteral("Maybe"))});
    page()->setKeyHintsVisible(true);
    page()->findChild<QToolButton *>(QStringLiteral("sortPlayAll"))->click();
    clickItem(pane(2), QStringLiteral("birthday-candles.mp4"));
    makeCurrent(pane(1), QStringLiteral("concert-2024-front-row.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->player()->position() > 1500, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(pane(2)->player()->player()->position() > 1500, 10000);
    // One move done, so the header shows what Undo would take back.
    makeCurrent(pane(1), QStringLiteral("beach-sunset.mp4"));
    press(Qt::Key_3, Qt::AltModifier);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(path(QStringLiteral("Maybe/beach-sunset.mp4"))), 10000);
    QTRY_COMPARE(pane(1)->currentItem().name(), QStringLiteral("city-timelapse.mp4"));
    makeCurrent(pane(1), QStringLiteral("concert-2024-front-row.mp4"));
    QTRY_VERIFY_WITH_TIMEOUT(pane(1)->player()->player()->position() > 1500, 10000);
    QTest::qWait(1500);
    QVERIFY(mWindow->screen()->grabWindow(mWindow->winId()).save(screenshots + QStringLiteral("/sort-mode.png")));

    // The menu of a file, over the playing panes.
    const QRect row = pane(1)->view()->visualRect(indexOf(pane(1), QStringLiteral("concert-2024-front-row.mp4")));
    const QString menuShot = screenshots + QStringLiteral("/sort-mode-menu.png");
    QFile::remove(menuShot);
    QVERIFY(!QFileInfo::exists(menuShot));
    QTimer::singleShot(800, this, [this, menuShot] {
        QVERIFY(mWindow->screen()->grabWindow(0).save(menuShot));
        if (QWidget *menu = QApplication::activePopupWidget())
            menu->close();
    });
    QMetaObject::invokeMethod(
        pane(1),
        [this, row] {
            Q_EMIT pane(1)->contextMenuRequested(pane(1)->view()->viewport()->mapToGlobal(row.center()));
        },
        Qt::QueuedConnection);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(menuShot), 10000);

    // The duplicates of these folders.
    if (DuplicateFinder::program().isEmpty())
        return;
    QVERIFY(QFile::copy(path(QStringLiteral("Inbox/drone-flight.mp4")), path(QStringLiteral("Keep/Concerts/drone-flight (1).mp4"))));
    QProcess smaller;
    smaller.start(ffmpeg,
                  {QStringLiteral("-i"),
                   path(QStringLiteral("Inbox/concert-2024-front-row.mp4")),
                   QStringLiteral("-vf"),
                   QStringLiteral("scale=160:90"),
                   QStringLiteral("-y"),
                   path(QStringLiteral("Keep/Concerts/front-row.mp4"))});
    QVERIFY(smaller.waitForFinished(20000) && smaller.exitCode() == 0);
    QVERIFY(savePicture(path(QStringLiteral("Inbox/hills.png")), QSize(800, 600)));
    QVERIFY(savePicture(path(QStringLiteral("Maybe/hills-web.jpg")), QSize(400, 300), 80));
    page()->setPaneCount(3);
    makeCurrent(pane(1), QStringLiteral("concert-2024-front-row.mp4"));
    QVERIFY(searchDuplicates());
    DuplicatesView *view = page()->duplicates();
    view->setCurrentUrl(url(QStringLiteral("Inbox/concert-2024-front-row.mp4")));
    for (SortPlayer *player : view->players())
        QTRY_VERIFY_WITH_TIMEOUT(player->player()->position() > 1500, 10000);
    QTest::qWait(500);
    QVERIFY(mWindow->screen()->grabWindow(mWindow->winId()).save(screenshots + QStringLiteral("/duplicates.png")));
}

QTEST_MAIN(SortModeTest)

#include "sortmodetest.moc"
