/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "foldersplit.h"
#include "videopane.h"
#include "videowallpage.h"

#include <KDirLister>
#include <KDirModel>
#include <KDirSortFilterProxyModel>
#include <KLocalizedString>
#include <QAction>
#include <QFileInfo>
#include <QMenu>
#include <QTimer>
#include <lib/mimetypeutils.h>

namespace Gwenview
{
FolderVideoLister::FolderVideoLister(const QUrl &folder, int sortColumn, Qt::SortOrder order, bool showHiddenFiles, QObject *parent)
    : QObject(parent)
    , mModel(new KDirModel(this))
    , mProxy(new KDirSortFilterProxyModel(this))
{
    // The browser's own sort, minus its EXIF and rating refinements, which only
    // apply to images.
    mProxy->setSourceModel(mModel);
    mProxy->sort(sortColumn, order);
    auto lister = mModel->dirLister();
    lister->setAutoErrorHandlingEnabled(false);
    lister->setShowHiddenFiles(showHiddenFiles);
    connect(lister, &KCoreDirLister::completed, this, &FolderVideoLister::collect);
    connect(lister, &KCoreDirLister::canceled, this, &FolderVideoLister::collect);
    connect(lister, &KCoreDirLister::jobError, this, [this] {
        mFailed = mFailed || !mFinished;
        collect();
    });
    // Asked up front as well: a folder that failed to list once is handed
    // out as an empty one afterwards, without an error.
    mFailed = folder.isLocalFile() && !QFileInfo(folder.toLocalFile()).isReadable();
    mModel->openUrl(folder);
}
void FolderVideoLister::collect()
{
    if (mFinished)
        return;
    mFinished = true;
    for (int row = 0; row < mProxy->rowCount(); ++row) {
        const KFileItem item = mModel->itemForIndex(mProxy->mapToSource(mProxy->index(row, 0)));
        if (!item.isDir() && MimeTypeUtils::fileItemKind(item) == MimeTypeUtils::KIND_VIDEO)
            mVideos.append(item.url());
    }
    Q_EMIT finished();
}

FolderVideoCollector::FolderVideoCollector(const QList<QUrl> &urls, int sortColumn, Qt::SortOrder order, bool showHiddenFiles, QObject *parent)
    : QObject(parent)
{
    for (int i = 0; i < urls.size(); ++i) {
        if (WallDrag::isVideo(urls[i])) {
            mGroups.append({urls[i]});
            continue;
        }
        mGroups.append(QList<QUrl>());
        // Neither a video nor a folder on this computer: nothing to play.
        if (!WallDrag::isFolder(urls[i]))
            continue;
        ++mPending;
        auto lister = new FolderVideoLister(urls[i], sortColumn, order, showHiddenFiles, this);
        if (lister->isFinished()) {
            mGroups[i] = lister->videos();
            if (lister->failed())
                mUnreadable.append(i);
            --mPending;
            continue;
        }
        connect(lister, &FolderVideoLister::finished, this, [this, lister, i] {
            mGroups[i] = lister->videos();
            if (lister->failed())
                mUnreadable.append(i);
            if (--mPending == 0)
                Q_EMIT finished();
        });
    }
    // Always after the constructor has returned.
    if (mPending == 0)
        QTimer::singleShot(0, this, &FolderVideoCollector::finished);
}

QString splitMenuTitle(int videoCount, bool currentFolder)
{
    if (videoCount == 0)
        return i18n("Split videos across panes — no videos here");
    if (videoCount == 1)
        return i18n("Split videos across panes — only 1 video here");
    return currentFolder ? i18np("Split this folder's %1 video across panes", "Split this folder's %1 videos across panes", videoCount)
                         : i18np("Split %1 video across panes", "Split %1 videos across panes", videoCount);
}

void fillSplitMenu(QMenu *menu, int videoCount, int openPanes, const std::function<void(int)> &split)
{
    menu->setToolTipsVisible(true);
    if (videoCount < 2) {
        auto reason = menu->addAction(videoCount == 0 ? i18n("No videos in this folder") : i18n("Only 1 video in this folder; splitting needs 2"));
        reason->setEnabled(false);
        return;
    }
    for (int count = 2; count <= VideoWallPage::MaxPaneCount; ++count) {
        QString text = i18np("%1 pane", "%1 panes", count);
        QString tip;
        const bool possible = count <= videoCount;
        if (possible) {
            const int base = videoCount / count;
            text += QStringLiteral(" · ")
                + (videoCount % count == 0 ? i18np("%1 video each", "%1 videos each", base) : i18n("%1–%2 videos each", base, base + 1));
            tip = i18n("Consecutive videos in browser order; each pane repeats its playlist.");
        } else {
            tip = i18np("Needs at least %1 video.", "Needs at least %1 videos.", count);
        }
        const bool replaces = openPanes > 0 && openPanes + count > VideoWallPage::MaxPaneCount;
        if (possible && replaces) {
            text += QStringLiteral(" — ") + i18n("replaces wall");
            tip += QLatin1Char(' ') + i18np("Closes the open pane; Undo brings it back.", "Closes the %1 open panes; Undo brings them back.", openPanes);
        }
        auto action = menu->addAction(text);
        action->setObjectName(QStringLiteral("splitInto%1").arg(count));
        action->setData(count);
        action->setToolTip(tip);
        action->setEnabled(possible);
        QObject::connect(action, &QAction::triggered, menu, [split, count] {
            split(count);
        });
    }
}
}

#include "moc_foldersplit.cpp"
