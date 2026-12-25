/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Brings Sort mode into a state worth a screenshot and saves one: folders
// side by side, a file playing in each, one move done. Run by
// scripts/capture-sort.sh, which lays out the folders.
#include <app/mainwindow.h>
#include <app/sortpage.h>
#include <app/sortpane.h>
#include <app/sortplayer.h>

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QPixmap>
#include <QScreen>
#include <QTest>
#include <QToolButton>
#include <QTreeView>
#include <QUrl>

#include <KAboutData>
#include <KConfigGroup>
#include <KFileItem>
#include <KIconTheme>
#include <KLocalizedString>
#include <KSharedConfig>

#if __has_include(<KStyleManager>)
#include <KStyleManager>
#define HAVE_KSTYLEMANAGER 1
#else
#define HAVE_KSTYLEMANAGER 0
#endif

using namespace Gwenview;

class SortModeCapture : public QObject
{
    Q_OBJECT
public:
    QString output;
    QSize windowSize;
    qint64 seek = 0;
    // The file that is moved to the last pane before the shot; none if empty.
    QString moved;
    // A folder per pane, and the file that plays there.
    QList<std::pair<QString, QString>> panes;

private Q_SLOTS:
    void capture();

private:
    QModelIndex indexOf(SortPane *pane, const QString &name) const
    {
        QAbstractItemModel *model = pane->view()->model();
        for (int row = 0; row < model->rowCount(); ++row) {
            const QModelIndex index = model->index(row, 0);
            if (index.data(Qt::DisplayRole).toString() == name)
                return index;
        }
        return {};
    }
    void makeCurrent(SortPane *pane, const QString &name)
    {
        QTRY_VERIFY2_WITH_TIMEOUT(indexOf(pane, name).isValid(), qPrintable(name), 15000);
        QTest::mouseClick(pane->view()->viewport(), Qt::LeftButton, Qt::NoModifier, pane->view()->visualRect(indexOf(pane, name)).center());
        pane->view()->setFocus();
        QTRY_COMPARE(pane->currentItem().name(), name);
    }
};

void SortModeCapture::capture()
{
    auto config = KSharedConfig::openConfig();
    // Silent, without the menu bar, and with the keys along the bottom.
    KConfigGroup sort(config, QStringLiteral("Sort"));
    sort.writeEntry("Volume", 0);
    sort.writeEntry("KeyHints", true);
    KConfigGroup(config, QStringLiteral("VideoWall")).writeEntry("Volume", 0);
    KConfigGroup(config, QStringLiteral("MainWindow")).writeEntry("MenuBar", "Disabled");
    config->sync();

    MainWindow window;
    window.resize(windowSize);
    QList<QUrl> folders;
    for (const auto &[folder, file] : std::as_const(panes))
        folders.append(QUrl::fromLocalFile(folder));
    window.setInitialUrl(folders.first());
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    window.showSortMode(folders);
    auto page = window.findChild<SortPage *>();
    QVERIFY(page && page->isVisible());
    QTRY_COMPARE(page->paneCount(), int(panes.size()));
    const QList<SortPane *> shown = page->panes();
    for (int i = 0; i < shown.size(); ++i)
        QTRY_VERIFY(shown[i]->url().matches(folders[i], QUrl::StripTrailingSlash));
    page->setKeyHintsVisible(true);
    if (auto playAll = page->findChild<QToolButton *>(QStringLiteral("sortPlayAll")); playAll && !playAll->isChecked())
        playAll->click();

    // One move by key, so the header says what Undo would take back.
    if (!moved.isEmpty()) {
        makeCurrent(shown.first(), moved);
        QTest::keyClick(shown.first()->view(), Qt::Key(Qt::Key_0 + shown.size()), Qt::AltModifier);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(panes.last().first + QLatin1Char('/') + moved), 20000);
    }
    // Last to first: the first pane ends up the one worked in.
    for (int i = shown.size() - 1; i >= 0; --i) {
        if (panes[i].second.isEmpty())
            continue;
        makeCurrent(shown[i], panes[i].second);
        QMediaPlayer *player = shown[i]->player()->player();
        QTRY_VERIFY_WITH_TIMEOUT(player->position() > 300, 20000);
        if (seek > 0 && player->duration() > seek + 3000) {
            player->setPosition(seek);
            QTRY_VERIFY_WITH_TIMEOUT(player->position() >= seek, 20000);
        }
    }
    QTest::qWait(2500);
    QVERIFY(QDir().mkpath(QFileInfo(output).absolutePath()));
    QVERIFY(window.screen()->grabWindow(window.winId()).save(output));
}

int main(int argc, char **argv)
{
    KIconTheme::initTheme();
    QApplication app(argc, argv);
#if HAVE_KSTYLEMANAGER
    KStyleManager::initStyle();
#endif
    KAboutData::setApplicationData(KAboutData(QStringLiteral("ghawren-view"), QStringLiteral("Ghawren View"), QStringLiteral("0.1")));
    KLocalizedString::setApplicationDomain("gwenview");

    QCommandLineParser parser;
    parser.addOption({QStringLiteral("output"), QStringLiteral("The screenshot to write."), QStringLiteral("file")});
    parser.addOption({QStringLiteral("window"), QStringLiteral("Window size."), QStringLiteral("WxH"), QStringLiteral("1500x900")});
    parser.addOption({QStringLiteral("seek"), QStringLiteral("Seconds into each video."), QStringLiteral("seconds"), QStringLiteral("0")});
    parser.addOption({QStringLiteral("move"), QStringLiteral("A file of the first folder to move to the last one."), QStringLiteral("name")});
    parser.addPositionalArgument(QStringLiteral("panes"), QStringLiteral("Two to four folders, each as FOLDER or FOLDER=FILE-TO-PLAY."));
    parser.process(app);
    const QStringList size = parser.value(QStringLiteral("window")).split(QLatin1Char('x'));
    const QStringList arguments = parser.positionalArguments();
    if (!parser.isSet(QStringLiteral("output")) || size.size() != 2 || arguments.size() < 2 || arguments.size() > 4) {
        qCritical("Usage: sortmodecapture --output FILE [--window WxH] [--seek SECONDS] [--move NAME] FOLDER[=FILE] FOLDER[=FILE] ...");
        return 2;
    }
    SortModeCapture capture;
    capture.output = QFileInfo(parser.value(QStringLiteral("output"))).absoluteFilePath();
    capture.windowSize = QSize(size[0].toInt(), size[1].toInt());
    capture.seek = parser.value(QStringLiteral("seek")).toLongLong() * 1000;
    capture.moved = parser.value(QStringLiteral("move"));
    for (const QString &argument : arguments) {
        const int split = argument.indexOf(QLatin1Char('='));
        capture.panes.append({QFileInfo(split < 0 ? argument : argument.left(split)).absoluteFilePath(), split < 0 ? QString() : argument.mid(split + 1)});
    }
    // qExec gets only its executable argument; the rest was parsed above
    // and must not be taken for Qt Test options.
    char *testArgv[] = {argv[0], nullptr};
    return QTest::qExec(&capture, 1, testArgv);
}

#include "sortmodecapture.moc"
