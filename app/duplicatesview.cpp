/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "duplicatesview.h"
#include "sortplayer.h"
#include "videopane.h"
#include <KConfigGroup>
#include <KIO/Global>
#include <KLocalizedString>
#include <KSharedConfig>
#include <KSqueezedTextLabel>
#include <QActionGroup>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMediaPlayer>
#include <QMenu>
#include <QMouseEvent>
#include <QProgressBar>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedLayout>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
namespace Gwenview
{
namespace
{
constexpr int SeekStep = 5000;
constexpr int LongSeekStep = 30000;
constexpr int GroupRole = Qt::UserRole;
constexpr int FileRole = Qt::UserRole + 1;
enum ListColumn {
    NameColumn,
    FolderColumn,
    SizeColumn,
    DimensionsColumn,
    LengthColumn,
    ModifiedColumn,
    ColumnCount,
};
KConfigGroup sortConfig()
{
    return KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("Sort"));
}
QToolButton *barButton(QWidget *parent, const char *icon, const QString &text, const QString &tip)
{
    auto button = new QToolButton(parent);
    button->setAutoRaise(true);
    if (icon)
        button->setIcon(wallIcon({icon}));
    button->setText(text);
    button->setToolTip(tip);
    button->setToolButtonStyle(icon ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonTextOnly);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}
bool sameUrl(const QUrl &a, const QUrl &b)
{
    return a.matches(b, QUrl::StripTrailingSlash);
}
bool covers(const QUrl &outer, const QUrl &url)
{
    return sameUrl(outer, url) || outer.isParentOf(url);
}
QString folderPath(const QUrl &folder)
{
    const QString path = folder.adjusted(QUrl::StripTrailingSlash).toLocalFile();
    const QString home = QDir::homePath();
    if (path == home || path.startsWith(home + QLatin1Char('/')))
        return QLatin1Char('~') + path.mid(home.size());
    return path;
}
QString folderName(const QUrl &folder)
{
    const QString name = folder.adjusted(QUrl::StripTrailingSlash).fileName();
    return name.isEmpty() ? folderPath(folder) : name;
}
QUrl folderOf(const QUrl &url)
{
    return url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
}
QString lengthText(qreal seconds)
{
    if (seconds <= 0)
        return {};
    // Tenths tell a cut from the whole where whole seconds would not.
    const int tenths = qRound(seconds * 10);
    const int whole = tenths / 10;
    const QString rest = QStringLiteral("%1.%2").arg(whole % 60, 2, 10, QLatin1Char('0')).arg(tenths % 10);
    return whole >= 3600 ? QStringLiteral("%1:%2:%3").arg(whole / 3600).arg((whole / 60) % 60, 2, 10, QLatin1Char('0')).arg(rest)
                         : QStringLiteral("%1:%2").arg(whole / 60).arg(rest);
}
// Home and / are where a pane starts when it knows no folder: searching
// them takes ages and is seldom meant.
bool isBroad(const QUrl &folder)
{
    const QString path = QDir::cleanPath(folder.toLocalFile());
    return path == QDir::homePath() || path == QLatin1String("/");
}
// Groups are headings: the keys and the mouse only reach the files in them.
class DuplicatesList : public QTreeWidget
{
public:
    using QTreeWidget::QTreeWidget;

protected:
    QModelIndex moveCursor(CursorAction action, Qt::KeyboardModifiers modifiers) override
    {
        const QModelIndex target = QTreeWidget::moveCursor(action, modifiers);
        if (!target.isValid() || target.parent().isValid())
            return target;
        const bool up = action == MoveUp || action == MovePrevious || action == MovePageUp;
        const QModelIndex above = up ? indexAbove(target) : QModelIndex();
        return above.isValid() ? above : indexBelow(target);
    }
    void mousePressEvent(QMouseEvent *event) override
    {
        const QModelIndex index = indexAt(event->position().toPoint());
        if (index.isValid() && !index.parent().isValid())
            setFocus(Qt::MouseFocusReason);
        else
            QTreeWidget::mousePressEvent(event);
    }
};
QString menuText(QString text)
{
    return text.replace(QLatin1Char('&'), QStringLiteral("&&"));
}
}
QList<SortPage::KeyHint> DuplicatesView::keyHints()
{
    return {
        {i18n("↑ ↓"), i18n("next file")},
        {i18n("N P"), i18n("next, previous group")},
        {i18n("K"), i18n("keep only this one")},
        {i18n("X"), i18n("tick or untick")},
        {i18n("Ctrl+Enter"), i18n("trash all ticked")},
        {i18n("Del"), i18n("trash the selected now")},
        {i18n("Ctrl+Z"), i18n("undo")},
        {i18n("Space"), i18n("play or pause")},
        {i18n("← →"), i18n("seek all (Shift: further)")},
        {i18n("[ ]"), i18n("slower, faster")},
        {i18n("Enter"), i18n("show in its folder")},
        {i18n("F5"), i18n("search again")},
        {i18n("Esc, Ctrl+D"), i18n("back to the folders")},
        {i18n("?"), i18n("hide these hints")},
    };
}
DuplicatesView::DuplicatesView(SortOperations *operations, QWidget *parent)
    : QWidget(parent)
    , mOperations(operations)
{
    mFinder = new DuplicateFinder(this);

    auto bar = new QWidget(this);
    auto barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(4, 2, 4, 2);
    barLayout->setSpacing(2);
    mSearchButton = barButton(bar, "edit-find", i18n("Search"), QString());
    mSearchButton->setObjectName(QStringLiteral("duplicatesSearch"));
    mFoldersButton = barButton(bar, "folder", QString(), i18n("The folders to search"));
    mFoldersButton->setObjectName(QStringLiteral("duplicatesFolders"));
    mFoldersButton->setPopupMode(QToolButton::InstantPopup);
    mFoldersButton->setMenu(new QMenu(mFoldersButton));
    mSubfoldersButton = barButton(bar, nullptr, i18n("Subfolders"), i18n("Search the folders inside them too"));
    mVideosButton = barButton(bar, nullptr, i18n("Similar videos"),
                              i18n("Also find the same video in another size, quality or format. The first search looks into every video and takes a while; "
                                   "later ones only into new files."));
    mPicturesButton = barButton(bar, nullptr, i18n("Similar pictures"), i18n("Also find the same picture in another size, quality or format"));
    for (auto button : {mSubfoldersButton, mVideosButton, mPicturesButton})
        button->setCheckable(true);
    mClosenessButton = barButton(bar, nullptr, QString(), i18n("How alike similar files must look"));
    mClosenessButton->setPopupMode(QToolButton::InstantPopup);
    auto closeness = new QMenu(mClosenessButton);
    auto closenessGroup = new QActionGroup(closeness);
    for (const auto &[value, text] : {std::pair{DuplicateSearch::Strict, i18n("Strict: nearly the same")},
                                      std::pair{DuplicateSearch::Normal, i18n("Normal")},
                                      std::pair{DuplicateSearch::Loose, i18n("Loose: finds more, also some that differ")}}) {
        QAction *action = closeness->addAction(text);
        action->setCheckable(true);
        action->setData(int(value));
        closenessGroup->addAction(action);
    }
    mClosenessButton->setMenu(closeness);
    mProgress = new QProgressBar(bar);
    mProgress->setMaximumWidth(140);
    mProgress->setTextVisible(false);
    mProgress->hide();
    mStatus = new KSqueezedTextLabel(bar);
    mStatus->setTextElideMode(Qt::ElideRight);
    mStatus->setMinimumWidth(80);
    mMarkButton = barButton(bar, "dialog-ok-apply", i18n("Tick"), i18n("Tick files in every group by a rule"));
    mMarkButton->setPopupMode(QToolButton::InstantPopup);
    mMarkButton->setMenu(new QMenu(mMarkButton));
    mTrashButton = barButton(bar, "user-trash", QString(), i18n("Move the ticked files to the trash (Ctrl+Enter)"));
    mTrashButton->setObjectName(QStringLiteral("duplicatesTrash"));
    auto closeButton = barButton(bar, "window-close", QString(), i18n("Back to the folders (Esc)"));
    closeButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    for (QWidget *widget : std::initializer_list<QWidget *>{mSearchButton, mFoldersButton, mSubfoldersButton, mVideosButton, mPicturesButton, mClosenessButton})
        barLayout->addWidget(widget);
    barLayout->addSpacing(8);
    barLayout->addWidget(mProgress);
    barLayout->addWidget(mStatus, 1);
    for (QWidget *widget : std::initializer_list<QWidget *>{mMarkButton, mTrashButton, closeButton})
        barLayout->addWidget(widget);

    mList = new DuplicatesList(this);
    mList->setObjectName(QStringLiteral("duplicatesList"));
    mList->setColumnCount(ColumnCount);
    mList->setHeaderLabels({i18n("Ticked files go to the trash"), i18n("Folder"), i18n("Size"), i18n("Resolution"), i18n("Length"), i18n("Modified")});
    mList->setRootIsDecorated(false);
    mList->setItemsExpandable(false);
    mList->setUniformRowHeights(true);
    mList->setAllColumnsShowFocus(true);
    mList->setIndentation(16);
    mList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    mList->setContextMenuPolicy(Qt::CustomContextMenu);
    mList->header()->setStretchLastSection(false);
    mList->header()->setSectionResizeMode(NameColumn, QHeaderView::Stretch);
    mList->header()->setSectionResizeMode(FolderColumn, QHeaderView::Stretch);
    for (int column = SizeColumn; column < ColumnCount; ++column)
        mList->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    mEmpty = new QLabel(this);
    mEmpty->setAlignment(Qt::AlignCenter);
    mEmpty->setWordWrap(true);
    mEmpty->setForegroundRole(QPalette::PlaceholderText);
    // Over the empty list, which keeps the keyboard.
    mEmpty->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto listArea = new QWidget(this);
    auto listLayout = new QStackedLayout(listArea);
    listLayout->setStackingMode(QStackedLayout::StackAll);
    listLayout->addWidget(mList);
    listLayout->addWidget(mEmpty);
    listLayout->setCurrentWidget(mEmpty);

    mCompare = new QWidget(this);
    auto compareLayout = new QHBoxLayout(mCompare);
    compareLayout->setContentsMargins(0, 0, 0, 0);
    compareLayout->setSpacing(4);
    for (int i = 0; i < MaxPlayers; ++i) {
        Column column;
        column.widget = new QWidget(mCompare);
        column.place = new KSqueezedTextLabel(column.widget);
        column.place->setTextElideMode(Qt::ElideMiddle);
        column.place->setContentsMargins(6, 2, 6, 2);
        column.place->setAutoFillBackground(true);
        column.keep = barButton(column.widget, "dialog-ok-apply", i18n("Keep only this"), i18n("Tick the other files of this group (K)"));
        column.player = new SortPlayer(column.widget);
        auto top = new QHBoxLayout;
        top->setSpacing(2);
        top->addWidget(column.place, 1);
        top->addWidget(column.keep);
        auto layout = new QVBoxLayout(column.widget);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(2);
        layout->addLayout(top);
        layout->addWidget(column.player, 1);
        compareLayout->addWidget(column.widget, 1);
        column.widget->hide();
        column.place->installEventFilter(this);
        const auto pick = [this, i] {
            if (i < mShown.size())
                setCurrentUrl(entry(mShown[i]).file.url);
        };
        connect(column.keep, &QToolButton::clicked, this, [this, i, pick] {
            pick();
            if (i < mShown.size())
                keepOnly(mShown[i]);
        });
        connect(column.player, &SortPlayer::activated, this, pick);
        connect(column.player, &SortPlayer::soundRequested, this, [this, i, pick] {
            const bool heard = mColumns[i].player->isAudible();
            pick();
            Q_EMIT muteRequested(heard);
        });
        mColumns.append(column);
    }
    auto splitter = new QSplitter(Qt::Vertical, this);
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(listArea);
    splitter->addWidget(mCompare);
    splitter->setSizes({450, 550});
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(bar);
    layout->addWidget(splitter, 1);
    setFocusProxy(mList);

    mCompareTimer = new QTimer(this);
    mCompareTimer->setSingleShot(true);
    // As in the panes: a held arrow key passes groups without opening them.
    mCompareTimer->setInterval(180);
    connect(mCompareTimer, &QTimer::timeout, this, &DuplicatesView::updateCompare);

    connect(mSearchButton, &QToolButton::clicked, this, [this] {
        isSearching() ? stopSearch() : search();
    });
    connect(mFoldersButton->menu(), &QMenu::aboutToShow, this, &DuplicatesView::fillFolderMenu);
    connect(mMarkButton->menu(), &QMenu::aboutToShow, this, &DuplicatesView::fillMarkMenu);
    const auto changed = [this] {
        mSearch.subfolders = mSubfoldersButton->isChecked();
        mSearch.similarVideos = mVideosButton->isChecked();
        mSearch.similarPictures = mPicturesButton->isChecked();
        saveConfig();
        updateControls();
    };
    for (auto button : {mSubfoldersButton, mVideosButton, mPicturesButton})
        connect(button, &QToolButton::clicked, this, changed);
    connect(closenessGroup, &QActionGroup::triggered, this, [this](QAction *action) {
        mSearch.closeness = DuplicateSearch::Closeness(action->data().toInt());
        saveConfig();
        updateControls();
    });
    connect(mTrashButton, &QToolButton::clicked, this, &DuplicatesView::trashMarked);
    connect(closeButton, &QToolButton::clicked, this, &DuplicatesView::closeRequested);
    connect(mFinder, &DuplicateFinder::progress, this, [this](const QString &text, int percent) {
        mStatus->setText(text);
        mProgress->setRange(0, percent < 0 ? 0 : 100);
        mProgress->setValue(qMax(0, percent));
    });
    connect(mFinder, &DuplicateFinder::finished, this, &DuplicatesView::showResults);
    connect(mFinder, &DuplicateFinder::stopped, this, [this] {
        updateControls();
        mStatus->setText(i18n("Search stopped; the next one goes on from here"));
    });
    connect(mFinder, &DuplicateFinder::failed, this, [this](const QString &reason) {
        updateControls();
        mStatus->setText(reason);
        Q_EMIT notice(reason);
    });
    connect(mList, &QTreeWidget::currentItemChanged, this, [this] {
        if (!mFilling)
            mCompareTimer->start();
    });
    connect(mList, &QTreeWidget::itemClicked, this, [this] {
        updateCompare();
    });
    connect(mList, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int column) {
        const Place place = placeOf(item);
        if (!mFilling && column == NameColumn && place.isValid())
            setMarked(place, item->checkState(NameColumn) == Qt::Checked);
    });
    connect(mList, &QWidget::customContextMenuRequested, this, [this](const QPoint &position) {
        if (placeOf(mList->itemAt(position)).isValid())
            showContextMenu(mList->viewport()->mapToGlobal(position));
    });
    // A trash job that stopped halfway reports no files; look which went.
    connect(mOperations, &SortOperations::busyChanged, this, [this] {
        if (mTrashing.isEmpty() || mOperations->runningCount() > 0)
            return;
        QList<QUrl> went;
        for (const QUrl &url : std::exchange(mTrashing, {}))
            if (!QFileInfo::exists(url.toLocalFile()))
                went.append(url);
        filesRemoved(went);
    });
    loadConfig();
    updateControls();
    updateSummary();
}
void DuplicatesView::loadConfig()
{
    const KConfigGroup group = sortConfig();
    mSearch.subfolders = group.readEntry("DuplicatesSubfolders", true);
    mSearch.similarVideos = group.readEntry("DuplicatesSimilarVideos", true);
    mSearch.similarPictures = group.readEntry("DuplicatesSimilarPictures", true);
    mSearch.closeness =
        DuplicateSearch::Closeness(qBound(int(DuplicateSearch::Strict), group.readEntry("DuplicatesCloseness", int(DuplicateSearch::Normal)), int(DuplicateSearch::Loose)));
}
void DuplicatesView::saveConfig() const
{
    KConfigGroup group = sortConfig();
    group.writeEntry("DuplicatesSubfolders", mSearch.subfolders);
    group.writeEntry("DuplicatesSimilarVideos", mSearch.similarVideos);
    group.writeEntry("DuplicatesSimilarPictures", mSearch.similarPictures);
    group.writeEntry("DuplicatesCloseness", int(mSearch.closeness));
    group.sync();
}
void DuplicatesView::setFolders(const QList<QUrl> &folders)
{
    const auto listed = [](const QList<QUrl> &urls, const QUrl &url) {
        return std::any_of(urls.cbegin(), urls.cend(), [&url](const QUrl &other) {
            return sameUrl(other, url);
        });
    };
    const QList<QUrl> before = mPaneFolders;
    mPaneFolders.clear();
    for (const QUrl &folder : folders)
        if (folder.isLocalFile() && !listed(mPaneFolders, folder))
            mPaneFolders.append(folder.adjusted(QUrl::StripTrailingSlash));
    const bool narrow = std::any_of(mPaneFolders.cbegin(), mPaneFolders.cend(), [](const QUrl &folder) {
        return !isBroad(folder);
    });
    for (const QUrl &folder : std::as_const(mPaneFolders))
        if (narrow && isBroad(folder) && !listed(before, folder))
            mSkippedFolders.insert(folder);
    updateControls();
}
void DuplicatesView::fillFolderMenu()
{
    QMenu *menu = mFoldersButton->menu();
    menu->clear();
    for (const QUrl &folder : mPaneFolders + mExtraFolders) {
        QAction *action = menu->addAction(menuText(folderPath(folder)));
        action->setCheckable(true);
        action->setChecked(!mSkippedFolders.contains(folder));
        connect(action, &QAction::toggled, this, [this, folder](bool on) {
            if (on)
                mSkippedFolders.remove(folder);
            else
                mSkippedFolders.insert(folder);
            updateControls();
        });
    }
    menu->addSeparator();
    connect(menu->addAction(wallIcon({"folder-open"}), i18n("Add folder…")), &QAction::triggered, this, [this] {
        const QUrl start = mPaneFolders.isEmpty() ? QUrl::fromLocalFile(QDir::homePath()) : mPaneFolders.first();
        const QUrl folder = QFileDialog::getExistingDirectoryUrl(window(), i18n("Also search"), start, QFileDialog::ShowDirsOnly, {QStringLiteral("file")})
                                .adjusted(QUrl::StripTrailingSlash);
        if (!folder.isLocalFile())
            return;
        mSkippedFolders.remove(folder);
        if (!mPaneFolders.contains(folder) && !mExtraFolders.contains(folder))
            mExtraFolders.append(folder);
        updateControls();
    });
}
void DuplicatesView::updateControls()
{
    mSearch.folders.clear();
    for (const QUrl &folder : mPaneFolders + mExtraFolders)
        if (!mSkippedFolders.contains(folder))
            mSearch.folders.append(folder);
    QStringList names;
    for (const QUrl &folder : std::as_const(mSearch.folders))
        names << folderName(folder);
    mFoldersButton->setText(menuText(names.isEmpty()   ? i18n("No folder")
                                     : names.size() > 2 ? i18np("%1 folder", "%1 folders", names.size())
                                                        : names.join(QStringLiteral(", "))));
    mSubfoldersButton->setChecked(mSearch.subfolders);
    mVideosButton->setChecked(mSearch.similarVideos);
    mPicturesButton->setChecked(mSearch.similarPictures);
    mClosenessButton->setText(mSearch.closeness == DuplicateSearch::Strict      ? i18n("Likeness: strict")
                                  : mSearch.closeness == DuplicateSearch::Loose ? i18n("Likeness: loose")
                                                                                : i18n("Likeness: normal"));
    const auto choices = mClosenessButton->menu()->actions();
    for (QAction *action : choices)
        action->setChecked(action->data().toInt() == int(mSearch.closeness));
    const bool searching = isSearching();
    mClosenessButton->setEnabled(!searching && (mSearch.similarVideos || mSearch.similarPictures));
    for (auto button : {mFoldersButton, mSubfoldersButton, mVideosButton, mPicturesButton})
        button->setEnabled(!searching);
    mSearchButton->setText(searching ? i18n("Stop") : i18n("Search"));
    mSearchButton->setIcon(wallIcon({searching ? "process-stop" : "edit-find"}));
    mSearchButton->setToolTip(searching ? i18n("Stop the search; what it has looked at is remembered") : i18n("Look for copies in these folders (F5)"));
    mSearchButton->setEnabled(searching || !mSearch.folders.isEmpty());
    mProgress->setVisible(searching);
    if (!searching)
        updateSummary();
}
void DuplicatesView::search()
{
    if (isSearching())
        return;
    if (mOperations->runningCount() > 0) {
        Q_EMIT notice(i18n("Wait until the files are moved"));
        return;
    }
    mFinder->start(mSearch);
    updateControls();
}
void DuplicatesView::stopSearch()
{
    mFinder->stop();
}
void DuplicatesView::showResults(const QList<DuplicateGroup> &groups)
{
    mSearched = true;
    mGroups.clear();
    mCanTrash.clear();
    for (const DuplicateGroup &found : groups) {
        // Identical copies come ticked; whether a similar one is spare is
        // for the eye to say.
        const QList<bool> marks = DuplicateFinder::marks(found, DuplicateFinder::Keep::OneOfIdentical);
        Group group;
        for (int i = 0; i < found.size(); ++i)
            // Trashed while the search ran, perhaps.
            group.append({found[i], marks[i], !QFileInfo::exists(found[i].url.toLocalFile())});
        mGroups.append(group);
    }
    rebuild();
    updateControls();
    Q_EMIT searchFinished(groupCount());
}
DuplicatesView::Place DuplicatesView::placeOf(const QTreeWidgetItem *item)
{
    if (!item || !item->parent())
        return {};
    return {item->data(0, GroupRole).toInt(), item->data(0, FileRole).toInt()};
}
int DuplicatesView::presentCount(const Group &group)
{
    return std::count_if(group.cbegin(), group.cend(), [](const Entry &entry) {
        return !entry.gone;
    });
}
int DuplicatesView::groupCount() const
{
    return std::count_if(mGroups.cbegin(), mGroups.cend(), [](const Group &group) {
        return presentCount(group) > 1;
    });
}
void DuplicatesView::rebuild()
{
    const QUrl current = currentUrl();
    const Place before = placeOf(mList->currentItem());
    mFilling = true;
    mList->clear();
    QTreeWidgetItem *target = nullptr;
    QTreeWidgetItem *next = nullptr;
    QTreeWidgetItem *last = nullptr;
    QList<QTreeWidgetItem *> tops;
    for (int g = 0; g < mGroups.size(); ++g) {
        const Group &group = mGroups[g];
        if (presentCount(group) < 2)
            continue;
        auto top = new QTreeWidgetItem;
        top->setFlags(Qt::ItemIsEnabled);
        for (int f = 0; f < group.size(); ++f) {
            if (group[f].gone)
                continue;
            auto item = new QTreeWidgetItem(top);
            item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable | Qt::ItemNeverHasChildren);
            item->setData(0, GroupRole, g);
            item->setData(0, FileRole, f);
            const DuplicateFile &file = group[f].file;
            item->setText(NameColumn, file.url.fileName());
            item->setToolTip(NameColumn, file.url.toLocalFile());
            item->setText(FolderColumn, folderPath(folderOf(file.url)));
            item->setToolTip(FolderColumn, item->text(FolderColumn));
            item->setText(SizeColumn, KIO::convertSize(KIO::filesize_t(file.size)));
            if (!file.dimensions.isEmpty())
                item->setText(DimensionsColumn, QStringLiteral("%1×%2").arg(file.dimensions.width()).arg(file.dimensions.height()));
            item->setText(LengthColumn, lengthText(file.seconds));
            item->setText(ModifiedColumn, QLocale().toString(QDateTime::fromSecsSinceEpoch(file.modified), QLocale::ShortFormat));
            for (int column : {int(SizeColumn), int(DimensionsColumn), int(LengthColumn)})
                item->setTextAlignment(column, Qt::AlignRight | Qt::AlignVCenter);
            if (file.url == current)
                target = item;
            // The file after the one that went.
            if (!next && before.isValid() && (g > before.group || (g == before.group && f >= before.file)))
                next = item;
            last = item;
        }
        tops.append(top);
    }
    mList->addTopLevelItems(tops);
    for (QTreeWidgetItem *top : std::as_const(tops))
        top->setFirstColumnSpanned(true);
    mList->expandAll();
    if (!target)
        target = next ? next : before.isValid() ? last : tops.isEmpty() ? nullptr : tops.first()->child(0);
    if (target) {
        mList->setCurrentItem(target);
        mList->scrollToItem(target);
        // With its group's line in sight.
        if (target->parent()->indexOfChild(target) == 0)
            mList->scrollToItem(target->parent());
    }
    mFilling = false;
    updateRows();
    mEmpty->setVisible(tops.isEmpty());
    updateCompare();
}
void DuplicatesView::updateRow(QTreeWidgetItem *item)
{
    const Place place = placeOf(item);
    if (!place.isValid())
        return;
    const bool marked = entry(place).marked;
    item->setCheckState(NameColumn, marked ? Qt::Checked : Qt::Unchecked);
    QFont font = mList->font();
    font.setStrikeOut(marked);
    for (int column : {int(NameColumn), int(FolderColumn)}) {
        item->setFont(column, font);
        item->setForeground(column, marked ? QBrush(palette().color(QPalette::Disabled, QPalette::Text)) : QBrush());
    }
}
void DuplicatesView::updateRows()
{
    mFilling = true;
    QFont bold = mList->font();
    bold.setBold(true);
    for (int i = 0; i < mList->topLevelItemCount(); ++i) {
        QTreeWidgetItem *top = mList->topLevelItem(i);
        DuplicateGroup files;
        qint64 ticked = 0;
        for (int child = 0; child < top->childCount(); ++child) {
            updateRow(top->child(child));
            const Entry &each = entry(placeOf(top->child(child)));
            files.append(each.file);
            if (each.marked)
                ticked += each.file.size;
        }
        QStringList parts{i18np("%1 file", "%1 files", files.size()), DuplicateFinder::isIdentical(files) ? i18n("identical") : i18n("similar")};
        if (ticked > 0)
            parts << i18n("frees %1", KIO::convertSize(KIO::filesize_t(ticked)));
        top->setText(0, parts.join(QStringLiteral(" · ")));
        top->setFont(0, bold);
    }
    mFilling = false;
    updateSummary();
    updateColumns();
}
void DuplicatesView::updateSummary()
{
    int files = 0, ticked = 0, deleted = 0, trashless = 0;
    qint64 size = 0;
    for (const Group &group : std::as_const(mGroups)) {
        if (presentCount(group) < 2)
            continue;
        for (const Entry &each : group) {
            if (each.gone)
                continue;
            ++files;
            const bool deletes = !canTrash(each.file.url);
            trashless += deletes;
            if (each.marked) {
                ++ticked;
                deleted += deletes;
                size += each.file.size;
            }
        }
    }
    const int groups = groupCount();
    const QString sizeText = KIO::convertSize(KIO::filesize_t(size));
    mTrashButton->setText(ticked == 0         ? (trashless > 0 && trashless == files ? i18n("Delete ticked…") : i18n("Trash ticked"))
                              : deleted == ticked ? i18np("Delete %1 file… (%2)", "Delete %1 files… (%2)", ticked, sizeText)
                                                  : i18np("Trash %1 file (%2)", "Trash %1 files (%2)", ticked, sizeText));
    mTrashButton->setToolTip(deleted > 0 ? i18np("%1 ticked file is on a disk without a trash: it is deleted for good, after asking (Ctrl+Enter)",
                                                 "%1 ticked files are on a disk without a trash: they are deleted for good, after asking (Ctrl+Enter)",
                                                 deleted)
                                         : i18n("Move the ticked files to the trash (Ctrl+Enter)"));
    mList->headerItem()->setText(NameColumn, trashless == 0 ? i18n("Ticked files go to the trash")
                                     : trashless == files   ? i18n("Ticked files are deleted, after asking: this disk has no trash")
                                                            : i18n("Ticked files go to the trash, or are deleted after asking where a disk has none"));
    mTrashButton->setEnabled(ticked > 0);
    mMarkButton->setEnabled(groups > 0);
    if (!isSearching())
        mStatus->setText(groups > 0 ? i18np("%1 group", "%1 groups", groups) + QStringLiteral(" · ") + i18np("%1 file", "%1 files", files) : QString());
    mEmpty->setText(!mSearched        ? i18n("Finds pictures and videos you have more than once in the folders above.\nPress Enter to search. Nothing is trashed until you say so.")
                        : mGroups.isEmpty() ? i18n("No duplicates found")
                                            : i18n("No duplicates left"));
}
bool DuplicatesView::canTrash(const QUrl &url)
{
    const QUrl folder = folderOf(url);
    auto known = mCanTrash.constFind(folder);
    if (known == mCanTrash.constEnd())
        known = mCanTrash.insert(folder, SortOperations::hasTrash(url));
    return *known;
}
QUrl DuplicatesView::currentUrl() const
{
    const Place place = placeOf(mList->currentItem());
    return place.isValid() ? mGroups[place.group][place.file].file.url : QUrl();
}
void DuplicatesView::setCurrentUrl(const QUrl &url)
{
    for (int i = 0; i < mList->topLevelItemCount(); ++i)
        for (int child = 0; child < mList->topLevelItem(i)->childCount(); ++child) {
            QTreeWidgetItem *item = mList->topLevelItem(i)->child(child);
            if (entry(placeOf(item)).file.url == url) {
                mList->setCurrentItem(item);
                updateCompare();
                return;
            }
        }
}
QList<SortPlayer *> DuplicatesView::players() const
{
    QList<SortPlayer *> result;
    for (int i = 0; i < mShown.size(); ++i)
        result.append(mColumns[i].player);
    return result;
}
void DuplicatesView::updateCompare()
{
    mCompareTimer->stop();
    QList<Place> shown;
    QTreeWidgetItem *item = mList->currentItem();
    if (placeOf(item).isValid()) {
        // Large groups show the four files around the current one.
        QTreeWidgetItem *top = item->parent();
        const int first = top->indexOfChild(item) / MaxPlayers * MaxPlayers;
        for (int i = first; i < qMin(first + MaxPlayers, top->childCount()); ++i)
            shown.append(placeOf(top->child(i)));
    }
    mShown = shown;
    for (int i = 0; i < mColumns.size(); ++i) {
        const Column &column = mColumns[i];
        column.widget->setVisible(i < shown.size());
        column.player->setBackground(!mActive);
        if (i >= shown.size()) {
            column.player->clear();
            continue;
        }
        const QUrl url = entry(shown[i]).file.url;
        if (column.player->item().url() != url || column.player->source().isEmpty())
            column.player->showItem(KFileItem(url));
    }
    mCompare->setVisible(!shown.isEmpty());
    updateColumns();
}
void DuplicatesView::updateColumns()
{
    const QUrl current = currentUrl();
    for (int i = 0; i < mShown.size() && i < mColumns.size(); ++i) {
        const Column &column = mColumns[i];
        const Entry &each = entry(mShown[i]);
        const bool isCurrent = each.file.url == current;
        column.place->setText((!each.marked                ? i18n("Stays")
                               : canTrash(each.file.url) ? i18n("To the trash")
                                                         : i18n("To be deleted")) + QStringLiteral(" · ") + folderPath(folderOf(each.file.url)));
        QPalette colors = palette();
        colors.setColor(QPalette::Window, colors.color(QPalette::Active, isCurrent ? QPalette::Highlight : QPalette::AlternateBase));
        colors.setColor(QPalette::WindowText, colors.color(QPalette::Active, isCurrent ? QPalette::HighlightedText : QPalette::WindowText));
        column.place->setPalette(colors);
        column.player->setAudible(isCurrent);
    }
}
void DuplicatesView::setSound(bool muted, qreal volume)
{
    for (const Column &column : std::as_const(mColumns)) {
        column.player->setMuted(muted);
        column.player->setVolume(volume);
    }
}
void DuplicatesView::setActive(bool active)
{
    if (mActive == active)
        return;
    mActive = active;
    if (active) {
        updateCompare();
        return;
    }
    mCompareTimer->stop();
    for (const Column &column : std::as_const(mColumns))
        column.player->suspend();
}
void DuplicatesView::focusList()
{
    mList->setFocus(Qt::OtherFocusReason);
}
void DuplicatesView::setMarked(Place place, bool marked)
{
    Group &group = mGroups[place.group];
    if (marked && std::none_of(group.cbegin(), group.cend(), [&](const Entry &each) {
            return !each.gone && !each.marked && &each != &group[place.file];
        })) {
        Q_EMIT notice(i18n("One file of each group stays; untick another one first"));
        marked = false;
    }
    group[place.file].marked = marked;
    updateRows();
}
void DuplicatesView::keepOnly(Place place)
{
    Group &group = mGroups[place.group];
    for (int f = 0; f < group.size(); ++f)
        group[f].marked = f != place.file && !group[f].gone;
    updateRows();
}
void DuplicatesView::toggleSelected()
{
    QList<QTreeWidgetItem *> items = mList->selectedItems();
    if (items.isEmpty() && mList->currentItem())
        items = {mList->currentItem()};
    if (items.isEmpty())
        return;
    const bool mark = std::any_of(items.cbegin(), items.cend(), [this](QTreeWidgetItem *item) {
        return placeOf(item).isValid() && !entry(placeOf(item)).marked;
    });
    for (QTreeWidgetItem *item : std::as_const(items))
        if (const Place place = placeOf(item); place.isValid())
            setMarked(place, mark);
}
void DuplicatesView::mark(DuplicateFinder::Keep keep, const QUrl &folder)
{
    for (Group &group : mGroups) {
        QList<int> present;
        DuplicateGroup files;
        for (int f = 0; f < group.size(); ++f)
            if (!group[f].gone) {
                present.append(f);
                files.append(group[f].file);
            }
        const QList<bool> marks = DuplicateFinder::marks(files, keep, folder);
        for (int i = 0; i < present.size(); ++i)
            group[present[i]].marked = marks[i];
    }
    updateRows();
}
void DuplicatesView::fillMarkMenu()
{
    using Keep = DuplicateFinder::Keep;
    QMenu *menu = mMarkButton->menu();
    menu->clear();
    const auto add = [this, menu](const QString &text, Keep keep, const QUrl &folder = {}) {
        connect(menu->addAction(text), &QAction::triggered, this, [this, keep, folder] {
            mark(keep, folder);
        });
    };
    add(i18n("Identical copies, keeping one"), Keep::OneOfIdentical);
    menu->addSeparator();
    add(i18n("All but the best quality"), Keep::BestQuality);
    add(i18n("All but the biggest file"), Keep::Biggest);
    add(i18n("All but the newest"), Keep::Newest);
    add(i18n("All but the oldest"), Keep::Oldest);
    menu->addSeparator();
    for (const QUrl &folder : std::as_const(mSearch.folders))
        add(i18n("What %1 has too, elsewhere", menuText(folderPath(folder))), Keep::InFolder, folder);
    menu->addSeparator();
    connect(menu->addAction(i18n("Untick all")), &QAction::triggered, this, [this] {
        for (Group &group : mGroups)
            for (Entry &each : group)
                each.marked = false;
        updateRows();
    });
    menu->setToolTipsVisible(true);
}
QList<QUrl> DuplicatesView::markedUrls() const
{
    QList<QUrl> urls;
    for (const Group &group : mGroups)
        if (presentCount(group) > 1)
            for (const Entry &each : group)
                if (each.marked && !each.gone)
                    urls.append(each.file.url);
    return urls;
}
void DuplicatesView::trashMarked()
{
    QList<Place> places;
    for (int g = 0; g < mGroups.size(); ++g)
        if (presentCount(mGroups[g]) > 1)
            for (int f = 0; f < mGroups[g].size(); ++f)
                if (mGroups[g][f].marked && !mGroups[g][f].gone)
                    places.append({g, f});
    if (places.isEmpty())
        Q_EMIT notice(i18n("Tick files first: X ticks the current one, K all others of its group"));
    else
        trash(places);
}
void DuplicatesView::trashSelected()
{
    QList<Place> places;
    const auto items = mList->selectedItems();
    for (QTreeWidgetItem *item : items)
        if (const Place place = placeOf(item); place.isValid())
            places.append(place);
    if (places.isEmpty())
        Q_EMIT notice(i18n("Select something first"));
    else
        trash(places);
}
void DuplicatesView::trash(const QList<Place> &places)
{
    // Minutes or days may lie between the search and this: a file goes only
    // if it is still the one that was compared, and only if one that stays
    // is, too. A copy still on its way to the trash does not stay.
    const auto stayingPut = [this](const Entry &each) {
        return !each.gone && !mTrashing.contains(each.file.url) && !mOperations->touchesRunningWork(each.file.url) && each.file.isUnchanged();
    };
    QHash<int, QSet<int>> leaving;
    for (const Place &place : places)
        leaving[place.group].insert(place.file);
    QHash<int, bool> safe;
    QList<QUrl> urls;
    int changed = 0, last = 0;
    for (const Place &place : places) {
        const Group &group = mGroups[place.group];
        if (!safe.contains(place.group)) {
            bool stays = false;
            for (int f = 0; f < group.size() && !stays; ++f)
                stays = !leaving[place.group].contains(f) && stayingPut(group[f]);
            safe.insert(place.group, stays);
        }
        if (!safe.value(place.group))
            ++last;
        else if (!stayingPut(group[place.file]))
            ++changed;
        else
            urls.append(group[place.file].file.url);
    }
    // Where trashing can only fail, deleting is offered; KDE asks first.
    QList<QUrl> trashed, deleted;
    for (const QUrl &url : std::as_const(urls))
        (canTrash(url) ? trashed : deleted).append(url);
    mTrashing += urls;
    if (!trashed.isEmpty())
        mOperations->trash(trashed);
    if (!deleted.isEmpty())
        mOperations->deletePermanently(deleted);
    QStringList reasons;
    if (last > 0)
        reasons << i18np("%1 file left alone: no unchanged copy of it would stay", "%1 files left alone: no unchanged copy of them would stay", last);
    if (changed > 0)
        reasons << i18np("%1 file left alone: it changed since the search or is on its way", "%1 files left alone: they changed since the search or are on their way", changed);
    if (!reasons.isEmpty())
        Q_EMIT notice(reasons.join(QStringLiteral("; ")));
}
void DuplicatesView::release(const QList<QUrl> &urls, bool keepPosition)
{
    for (const Column &column : std::as_const(mColumns))
        column.player->release(urls, keepPosition);
}
bool DuplicatesView::changeFiles(const std::function<bool(Entry &)> &change)
{
    bool changed = false;
    for (Group &group : mGroups)
        for (Entry &each : group)
            changed = change(each) || changed;
    if (changed)
        rebuild();
    return changed;
}
void DuplicatesView::filesMoved(const UrlMoves &moves)
{
    for (const Column &column : std::as_const(mColumns))
        column.player->follow(moves);
    changeFiles([&moves](Entry &each) {
        const QUrl moved = SortOperations::relocated(each.file.url, moves);
        if (sameUrl(moved, each.file.url))
            return false;
        each.file.url = moved;
        return true;
    });
}
void DuplicatesView::filesRemoved(const QList<QUrl> &urls)
{
    if (urls.isEmpty())
        return;
    changeFiles([&urls](Entry &each) {
        if (each.gone || std::none_of(urls.cbegin(), urls.cend(), [&each](const QUrl &url) {
                return covers(url, each.file.url);
            }))
            return false;
        each.gone = true;
        return true;
    });
}
void DuplicatesView::filesReturned(const QList<QUrl> &urls)
{
    changeFiles([&urls](Entry &each) {
        if (!each.gone || !QFileInfo::exists(each.file.url.toLocalFile()) || std::none_of(urls.cbegin(), urls.cend(), [&each](const QUrl &url) {
                return covers(url, each.file.url);
            }))
            return false;
        each.gone = false;
        return true;
    });
}
void DuplicatesView::stepGroup(int step)
{
    QTreeWidgetItem *item = mList->currentItem();
    if (!item || !item->parent())
        return;
    const int target = mList->indexOfTopLevelItem(item->parent()) + step;
    if (target < 0 || target >= mList->topLevelItemCount())
        return;
    QTreeWidgetItem *top = mList->topLevelItem(target);
    mList->setCurrentItem(top->child(0));
    mList->scrollToItem(top->child(top->childCount() - 1));
    mList->scrollToItem(top);
}
void DuplicatesView::togglePlayback()
{
    // Together, so the copies stay comparable.
    const QList<SortPlayer *> shown = players();
    const bool playing = std::any_of(shown.cbegin(), shown.cend(), [](const SortPlayer *player) {
        return player->isPlaying();
    });
    for (SortPlayer *player : shown)
        if (player->isPlaying() == playing)
            player->togglePlayback();
}
void DuplicatesView::showContextMenu(const QPoint &globalPos)
{
    const Place place = placeOf(mList->currentItem());
    if (!place.isValid())
        return;
    QMenu menu(this);
    const auto add = [&menu](const char *icon, const QString &text, const QKeySequence &keys, const std::function<void()> &run) {
        QAction *action = menu.addAction(wallIcon({icon}), text);
        action->setShortcut(keys);
        action->setShortcutContext(Qt::WidgetShortcut);
        QObject::connect(action, &QAction::triggered, &menu, run);
    };
    add("dialog-ok-apply", i18n("Keep Only This One"), QKeySequence(Qt::Key_K), [this, place] {
        keepOnly(place);
    });
    add("edit-select", entry(place).marked ? i18n("Untick") : i18n("Tick"), QKeySequence(Qt::Key_X), [this] {
        toggleSelected();
    });
    const bool trashes = canTrash(entry(place).file.url);
    add(trashes ? "user-trash" : "edit-delete", trashes ? i18n("Move to Trash Now") : i18n("Delete Now…"), QKeySequence(Qt::Key_Delete), [this] {
        trashSelected();
    });
    menu.addSeparator();
    add("folder-open", i18n("Show in Its Folder"), QKeySequence(Qt::Key_Return), [this] {
        Q_EMIT showInFolderRequested(currentUrl());
    });
    menu.exec(globalPos);
}
std::function<void()> DuplicatesView::actionFor(const QKeyEvent *event)
{
    const int key = event->key();
    const Qt::KeyboardModifiers modifiers = event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    const bool plain = modifiers == Qt::NoModifier;
    const bool shift = modifiers == Qt::ShiftModifier;
    const bool control = modifiers == Qt::ControlModifier;
    // Keys that remove files act once per press, never by holding.
    const auto once = [event](std::function<void()> run) -> std::function<void()> {
        if (!event->isAutoRepeat())
            return run;
        return [] { };
    };
    const auto run = [](auto function) {
        return std::function<void()>(function);
    };
    switch (key) {
    case Qt::Key_Space:
        if (plain)
            return run([this] {
                togglePlayback();
            });
        break;
    case Qt::Key_Left:
    case Qt::Key_Right:
        if (plain || shift) {
            const int step = (shift ? LongSeekStep : SeekStep) * (key == Qt::Key_Left ? -1 : 1);
            return run([this, step] {
                for (SortPlayer *player : players())
                    player->seekBy(step);
            });
        }
        break;
    case Qt::Key_BracketLeft:
    case Qt::Key_BracketRight:
        if (!(modifiers & (Qt::ControlModifier | Qt::MetaModifier)))
            return run([this, key] {
                for (SortPlayer *player : players())
                    player->stepSpeed(key == Qt::Key_BracketLeft ? -1 : 1);
            });
        break;
    case Qt::Key_N:
    case Qt::Key_P:
        if (plain)
            return run([this, key] {
                stepGroup(key == Qt::Key_N ? 1 : -1);
            });
        break;
    case Qt::Key_K:
        if (plain)
            return run([this] {
                if (const Place place = placeOf(mList->currentItem()); place.isValid())
                    keepOnly(place);
            });
        break;
    case Qt::Key_X:
        if (plain)
            return once([this] {
                toggleSelected();
            });
        break;
    case Qt::Key_Delete:
        // Shift+Del would delete for good; here everything can be undone.
        if (plain || shift)
            return once([this] {
                trashSelected();
            });
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (control)
            return once([this] {
                trashMarked();
            });
        if (plain)
            return once([this] {
                if (mList->currentItem())
                    Q_EMIT showInFolderRequested(currentUrl());
                else
                    search();
            });
        break;
    case Qt::Key_F5:
        if (plain)
            return once([this] {
                search();
            });
        break;
    case Qt::Key_Z:
        if (control || modifiers == (Qt::ControlModifier | Qt::ShiftModifier))
            return once([this, control] {
                control ? mOperations->undo() : mOperations->redo();
            });
        break;
    case Qt::Key_Y:
        if (control)
            return once([this] {
                mOperations->redo();
            });
        break;
    default:
        break;
    }
    return {};
}
bool DuplicatesView::eventFilter(QObject *watched, QEvent *event)
{
    // A click on a column's top line picks its file.
    if (event->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
        for (int i = 0; i < mShown.size() && i < mColumns.size(); ++i)
            if (watched == mColumns[i].place) {
                setCurrentUrl(entry(mShown[i]).file.url);
                return true;
            }
    return QWidget::eventFilter(watched, event);
}
}
#include "moc_duplicatesview.cpp"
