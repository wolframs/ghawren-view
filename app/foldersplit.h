/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef FOLDERSPLIT_H
#define FOLDERSPLIT_H
#include <QList>
#include <QObject>
#include <QUrl>
#include <functional>
class KDirModel;
class KDirSortFilterProxyModel;
class QMenu;
namespace Gwenview
{
// Lists the videos directly inside one folder without blocking, in the order
// the browser shows them under the given sort.
class FolderVideoLister : public QObject
{
    Q_OBJECT
public:
    FolderVideoLister(const QUrl &folder, int sortColumn, Qt::SortOrder order, bool showHiddenFiles, QObject *parent = nullptr);
    bool isFinished() const
    {
        return mFinished;
    }
    QList<QUrl> videos() const
    {
        return mVideos;
    }
    // The folder could not be read; it may well hold videos.
    bool failed() const
    {
        return mFailed;
    }
Q_SIGNALS:
    void finished();

private:
    void collect();
    KDirModel *mModel;
    KDirSortFilterProxyModel *mProxy;
    QList<QUrl> mVideos;
    bool mFinished = false;
    bool mFailed = false;
};

// Resolves the folders among urls to the videos directly inside them, all
// listed side by side without blocking. A video stands for itself; what is
// neither, a folder reached over the network included, for nothing.
class FolderVideoCollector : public QObject
{
    Q_OBJECT
public:
    FolderVideoCollector(const QList<QUrl> &urls, int sortColumn, Qt::SortOrder order, bool showHiddenFiles, QObject *parent = nullptr);
    // One list per url, in their order.
    QList<QList<QUrl>> groups() const
    {
        return mGroups;
    }
    // Which of the urls are folders that could not be read.
    QList<int> unreadable() const
    {
        return mUnreadable;
    }
Q_SIGNALS:
    void finished();

private:
    QList<QList<QUrl>> mGroups;
    QList<int> mUnreadable;
    int mPending = 0;
};

// "Split 17 videos across panes", or why a folder cannot be split. The
// browser's own folder is named as such, so a selected file does not read as
// the thing being split.
QString splitMenuTitle(int videoCount, bool currentFolder);
// One entry per pane count, 2 up to the wall's maximum. Counts that need more
// videos than there are stay disabled; counts that do not fit beside the
// openPanes say that they replace the wall. split(n) performs the choice.
void fillSplitMenu(QMenu *menu, int videoCount, int openPanes, const std::function<void(int)> &split);
}
#endif
