/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef DUPLICATESVIEW_H
#define DUPLICATESVIEW_H
#include "duplicatefinder.h"
#include "sortoperations.h"
#include "sortpage.h"
#include <QHash>
#include <QList>
#include <QSet>
#include <QUrl>
#include <QWidget>
#include <functional>
class KSqueezedTextLabel;
class QKeyEvent;
class QLabel;
class QMenu;
class QProgressBar;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
namespace Gwenview
{
class SortPlayer;
// Sort mode's duplicates: the copies found in its folders as a list of
// groups, the files of the current group playing side by side below. Ticked
// files go to the trash together, or are deleted after asking where a disk
// has no trash. One file of every group always stays.
class DuplicatesView : public QWidget
{
    Q_OBJECT
public:
    explicit DuplicatesView(SortOperations *operations, QWidget *parent = nullptr);
    // The panes' folders, offered as places to search.
    void setFolders(const QList<QUrl> &folders);
    void focusList();
    void search();
    void stopSearch();
    bool isSearching() const
    {
        return mFinder->isRunning();
    }
    // What a key does here, or nothing.
    std::function<void()> actionFor(const QKeyEvent *event);
    static QList<SortPage::KeyHint> keyHints();
    void setSound(bool muted, qreal volume);
    // Shown again or hidden: players wait while hidden.
    void setActive(bool active);
    void release(const QList<QUrl> &urls, bool keepPosition);
    void filesMoved(const UrlMoves &moves);
    void filesRemoved(const QList<QUrl> &urls);
    void filesReturned(const QList<QUrl> &urls);
    // Groups with at least two files still there.
    int groupCount() const;
    QList<QUrl> markedUrls() const;
    void mark(DuplicateFinder::Keep keep, const QUrl &folder = {});
    void trashMarked();
    QUrl currentUrl() const;
    void setCurrentUrl(const QUrl &url);
    QTreeWidget *list() const
    {
        return mList;
    }
    // Those showing a file now, in the order of the group.
    QList<SortPlayer *> players() const;
Q_SIGNALS:
    void closeRequested();
    void notice(const QString &text);
    void showInFolderRequested(const QUrl &url);
    void muteRequested(bool muted);
    void searchFinished(int groups);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    static constexpr int MaxPlayers = 4;
    struct Entry {
        DuplicateFile file;
        bool marked = false;
        // In the trash or deleted; Undo brings it back.
        bool gone = false;
    };
    using Group = QList<Entry>;
    struct Column {
        QWidget *widget;
        KSqueezedTextLabel *place;
        QToolButton *keep;
        SortPlayer *player;
    };
    struct Place {
        int group = -1;
        int file = -1;
        bool isValid() const
        {
            return group >= 0;
        }
    };
    static Place placeOf(const QTreeWidgetItem *item);
    static int presentCount(const Group &group);
    Entry &entry(Place place)
    {
        return mGroups[place.group][place.file];
    }
    void showResults(const QList<DuplicateGroup> &groups);
    // Lists the groups anew, staying at the current file or its neighbour.
    void rebuild();
    void updateRow(QTreeWidgetItem *item);
    void updateRows();
    void updateSummary();
    void updateControls();
    void updateCompare();
    void updateColumns();
    void fillFolderMenu();
    void fillMarkMenu();
    void showContextMenu(const QPoint &globalPos);
    void setMarked(Place place, bool marked);
    void keepOnly(Place place);
    void toggleSelected();
    void trashSelected();
    void trash(const QList<Place> &places);
    void stepGroup(int step);
    void togglePlayback();
    bool canTrash(const QUrl &url);
    bool changeFiles(const std::function<bool(Entry &)> &change);
    void loadConfig();
    void saveConfig() const;
    SortOperations *mOperations;
    DuplicateFinder *mFinder;
    DuplicateSearch mSearch;
    QList<QUrl> mPaneFolders;
    // Added by hand, and pane folders switched off.
    QList<QUrl> mExtraFolders;
    QSet<QUrl> mSkippedFolders;
    QList<Group> mGroups;
    QList<Column> mColumns;
    // The files the columns show.
    QList<Place> mShown;
    QTreeWidget *mList;
    QLabel *mEmpty;
    QWidget *mCompare;
    QToolButton *mSearchButton;
    QToolButton *mFoldersButton;
    QToolButton *mSubfoldersButton;
    QToolButton *mVideosButton;
    QToolButton *mPicturesButton;
    QToolButton *mClosenessButton;
    QToolButton *mMarkButton;
    QToolButton *mTrashButton;
    QProgressBar *mProgress;
    KSqueezedTextLabel *mStatus;
    QTimer *mCompareTimer;
    QList<QUrl> mTrashing;
    // By folder, as the last search found it.
    QHash<QUrl, bool> mCanTrash;
    bool mSearched = false;
    bool mFilling = false;
    bool mActive = false;
};
}
#endif
