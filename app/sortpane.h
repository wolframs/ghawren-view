/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef SORTPANE_H
#define SORTPANE_H
#include <KFileItem>
#include <QElapsedTimer>
#include <QFrame>
#include <QList>
#include <QUrl>
class KDirModel;
class KUrlNavigator;
class QDropEvent;
class QLabel;
class QLineEdit;
class QModelIndex;
class QMouseEvent;
class QSplitter;
class QTimer;
class QToolButton;
class QTreeView;
namespace Gwenview
{
class SortOperations;
class SortPlayer;
class SortProxy;
// One column of Sort mode: a folder's files above, a player for the current
// one below. Clicking or stepping onto a file plays it.
class SortPane : public QFrame
{
    Q_OBJECT
public:
    SortPane(SortOperations *operations, QWidget *parent = nullptr);
    ~SortPane() override;
    void setNumber(int number);
    int number() const
    {
        return mNumber;
    }
    void setUrl(const QUrl &folder);
    QUrl url() const;
    QString folderName() const;
    KFileItem currentItem() const;
    // In the order the list shows them.
    KFileItemList selectedItems() const;
    QList<QUrl> selectedUrls() const;
    void setActive(bool active);
    bool isActive() const
    {
        return mActive;
    }
    void setVideosOnly(bool videosOnly);
    void setShowHidden(bool show);
    void focusList();
    void focusFilter();
    void editLocation();
    void goUp();
    void goBack();
    void goForward();
    // Enter: a folder opens, a video plays or pauses.
    void openCurrent();
    // Starts typing a new name for the current entry in place.
    void startRename();
    // Before urls leave this folder: the file after them becomes current
    // and plays.
    void stepPast(const QList<QUrl> &leaving);
    // Selects urls once they are listed; the first becomes current.
    void select(const QList<QUrl> &urls, bool play);
    // Repaints entries whose busy state changed.
    void updateBusy();
    void refreshFreeSpace();
    // The player alone fills the pane, or the list comes back.
    void toggleBigPlayer();
    bool isBigPlayer() const;
    // Selects the files, or everything when they are selected already;
    // returns the number of files, or -1 when everything was selected.
    int selectFilesOrAll();
    // Plays what is current now, without waiting for the pointer or keys
    // to settle.
    void previewCurrent();
    QTreeView *view() const
    {
        return mView;
    }
    SortPlayer *player() const
    {
        return mPlayer;
    }
    QLineEdit *filterField() const
    {
        return mFilter;
    }
    KUrlNavigator *navigator() const
    {
        return mNavigator;
    }
    QByteArray saveState() const;
    void restoreState(const QByteArray &state);
Q_SIGNALS:
    // Clicked, focused or played: this pane wants the keys and the sound.
    void activated();
    void urlChanged(const QUrl &url);
    void contextMenuRequested(const QPoint &globalPos);
    void dropped(QDropEvent *event, const QUrl &folder);
    // The name typed in place for url.
    void renameRequested(const QUrl &url, const QString &name);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QModelIndex indexForUrl(const QUrl &url) const;
    void openFolder(const QUrl &url);
    void applyPendingSelection();
    void scheduleStatus();
    void updateStatus();
    void updateHistoryButtons();
    void updateNumber();
    SortOperations *mOperations;
    KDirModel *mModel;
    SortProxy *mProxy;
    QTreeView *mView;
    SortPlayer *mPlayer;
    QSplitter *mSplitter;
    KUrlNavigator *mNavigator;
    QLineEdit *mFilter;
    QLabel *mNumberLabel;
    QLabel *mStatus;
    QToolButton *mBackButton;
    QToolButton *mForwardButton;
    QToolButton *mUpButton;
    QTimer *mPreviewTimer;
    QTimer *mStatusTimer;
    QList<QUrl> mPendingSelection;
    bool mPendingPlay = false;
    bool mPendingApplied = false;
    QElapsedTimer mPendingSince;
    // The folder just left by going up, to select when its parent lists.
    QUrl mCameFrom;
    QString mListingError;
    qint64 mFreeSpace = -1;
    int mNumber = 0;
    bool mActive = false;
    bool mQuietCurrent = false;
    bool mSettingUrl = false;
};
}
#endif
