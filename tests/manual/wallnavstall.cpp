/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
// Walks the wall's browser through a list of folders and lets the stall
// monitor report where the main thread stops processing events.
// Usage: GHAWREN_STALL_LOG=80 wallnavstall DWELL-SECONDS FOLDER...
#include <app/browsemainpage.h>
#include <app/mainwindow.h>
#include <app/stallmonitor.h>

#include <QApplication>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QTimer>
#include <QUrl>

#include <KAboutData>
#include <KIconTheme>
#include <KLocalizedString>
#include <KUrlNavigator>

#include <cstdio>

using namespace Gwenview;

int main(int argc, char **argv)
{
    if (argc < 3) {
        std::fprintf(stderr, "Usage: wallnavstall DWELL-SECONDS FOLDER...\n");
        return 2;
    }
    KIconTheme::initTheme();
    QApplication app(argc, argv);
    KAboutData::setApplicationData(KAboutData(QStringLiteral("ghawren-view"), QStringLiteral("Ghawren View"), QStringLiteral("0.1")));
    KLocalizedString::setApplicationDomain("gwenview");
    startStallMonitor();
    QElapsedTimer clock;
    clock.start();

    const int dwell = qMax(1, QByteArray(argv[1]).toInt()) * 1000;
    QList<QUrl> folders;
    for (int index = 2; index < argc; ++index)
        folders.append(QUrl::fromLocalFile(QFileInfo(QString::fromLocal8Bit(argv[index])).absoluteFilePath()));

    // The window deletes itself when the application closes it.
    auto window = new MainWindow;
    window->resize(1500, 900);
    window->setInitialUrl(folders.first());
    window->showVideoWall({});
    window->show();
    std::fprintf(stderr, "[nav] t=%lld ms start in folder 1\n", static_cast<long long>(clock.elapsed()));
    auto browser = window->findChild<BrowseMainPage *>();
    for (int index = 1; index < folders.size(); ++index) {
        QTimer::singleShot(dwell * index, &app, [&, index] {
            std::fprintf(stderr, "[nav] t=%lld ms enter folder %d\n", static_cast<long long>(clock.elapsed()), index + 1);
            browser->urlNavigator()->setLocationUrl(folders.at(index));
        });
    }
    QTimer::singleShot(dwell * folders.size(), &app, [&] {
        std::fprintf(stderr, "[nav] t=%lld ms done\n", static_cast<long long>(clock.elapsed()));
        app.quit();
    });
    return app.exec();
}
