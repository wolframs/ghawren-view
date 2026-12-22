/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "sortpane.h"
#include "sortoperations.h"
#include "sortplayer.h"
#include "videopane.h"
#include <KDirLister>
#include <KDirModel>
#include <KDirSortFilterProxyModel>
#include <KFilePlacesModel>
#include <KFilePreviewGenerator>
#include <KIO/FileSystemFreeSpaceJob>
#include <KIO/Global>
#include <KIO/Job>
#include <KLocalizedString>
#include <KSqueezedTextLabel>
#include <KUrlComboBox>
#include <KUrlNavigator>
#include <QApplication>
#include <QDataStream>
#include <QDir>
#include <QDrag>
#include <QDragEnterEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QTreeView>
#include <QVBoxLayout>
#include <functional>
#include <lib/mimetypeutils.h>
namespace Gwenview
{
// How long a selection waits for its entries to be listed.
constexpr int PendingSelectionWait = 5000;
// The band over the active pane.
constexpr int ActiveBarHeight = 4;
class SortProxy : public KDirSortFilterProxyModel
{
public:
    SortProxy(SortOperations *operations, QObject *parent)
        : KDirSortFilterProxyModel(parent)
        , mOperations(operations)
    {
        setSortFoldersFirst(true);
        setSortCaseSensitivity(Qt::CaseInsensitive);
    }
    KFileItem item(const QModelIndex &index) const
    {
        auto model = static_cast<KDirModel *>(sourceModel());
        return model ? model->itemForIndex(mapToSource(index)) : KFileItem();
    }
    void setNameFilter(const QString &text)
    {
        if (text == mName)
            return;
        mName = text;
        invalidateRowsFilter();
    }
    void setVideosOnly(bool videosOnly)
    {
        if (videosOnly == mVideosOnly)
            return;
        mVideosOnly = videosOnly;
        invalidateRowsFilter();
    }
    // KIO lists a folder twice into a model when another lister in this
    // process lists it at the same moment (seen with KIO 6.24), and a file
    // moved away afterwards can leave its stale twin behind. Only the entry
    // the model finds by its url is shown.
    void hideStaleTwins()
    {
        auto model = static_cast<KDirModel *>(sourceModel());
        int stale = 0;
        for (int row = 0; row < model->rowCount(); ++row) {
            const KFileItem entry = model->itemForIndex(model->index(row, 0));
            if (!entry.isNull() && model->indexForUrl(entry.url()).row() != row)
                ++stale;
        }
        if (stale > 0 || mStale > 0) {
            mStale = stale;
            invalidateRowsFilter();
        }
    }
    void refreshBusy()
    {
        if (rowCount() > 0)
            Q_EMIT dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1), {Qt::FontRole, Qt::ForegroundRole, Qt::ToolTipRole});
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        // A folder's own size on disk says nothing about what is in it.
        if (role == Qt::DisplayRole && index.column() == KDirModel::Size && item(index).isDir())
            return QVariant();
        if (role == Qt::FontRole || role == Qt::ForegroundRole || role == Qt::ToolTipRole) {
            const KFileItem entry = item(index);
            if (!entry.isNull() && mOperations->isBusy(entry.url())) {
                if (role == Qt::FontRole) {
                    QFont font = QApplication::font("QAbstractItemView");
                    font.setItalic(true);
                    return font;
                }
                if (role == Qt::ForegroundRole)
                    return QApplication::palette().brush(QPalette::Disabled, QPalette::Text);
                return i18n("%1 is being moved…", entry.name());
            }
        }
        return KDirSortFilterProxyModel::data(index, role);
    }
    Qt::ItemFlags flags(const QModelIndex &index) const override
    {
        Qt::ItemFlags result = KDirSortFilterProxyModel::flags(index);
        if (index.column() == KDirModel::Name)
            result |= Qt::ItemIsEditable;
        const KFileItem entry = item(index);
        if (!entry.isNull() && mOperations->isBusy(entry.url()))
            result &= ~(Qt::ItemIsSelectable | Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled | Qt::ItemIsEditable);
        // Copied from or written into: it stays selectable, but is not
        // dragged or renamed until the job ends.
        else if (!entry.isNull() && mOperations->touchesRunningWork(entry.url()))
            result &= ~(Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled | Qt::ItemIsEditable);
        return result;
    }
    Qt::DropActions supportedDragActions() const override
    {
        return Qt::CopyAction | Qt::MoveAction | Qt::LinkAction;
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        if (!KDirSortFilterProxyModel::filterAcceptsRow(row, parent))
            return false;
        auto model = static_cast<KDirModel *>(sourceModel());
        const KFileItem entry = model->itemForIndex(model->index(row, 0, parent));
        if (entry.isNull())
            return true;
        if (mStale > 0 && model->indexForUrl(entry.url()) != model->index(row, 0, parent))
            return false;
        // Folders stay, so the way around and the places to drop on stay too.
        if (entry.isDir())
            return true;
        if (!mName.isEmpty() && !entry.text().contains(mName, Qt::CaseInsensitive))
            return false;
        return !mVideosOnly || MimeTypeUtils::fileItemKind(entry) == MimeTypeUtils::KIND_VIDEO;
    }

private:
    SortOperations *mOperations;
    QString mName;
    bool mVideosOnly = false;
    int mStale = 0;
};
namespace
{
class SortView : public QTreeView
{
public:
    // The folder an entry stands for, or an empty url.
    std::function<QUrl(const QModelIndex &)> folderAt;
    std::function<QUrl()> folder;
    std::function<void(QDropEvent *, const QUrl &)> dropped;
    explicit SortView(QWidget *parent)
        : QTreeView(parent)
    {
    }

protected:
    void startDrag(Qt::DropActions) override
    {
        // Never QAbstractItemView's own: after a move it would try to
        // remove the rows itself.
        QModelIndexList indexes;
        const auto selected = selectionModel()->selectedRows();
        for (const QModelIndex &index : selected)
            if (index.flags() & Qt::ItemIsDragEnabled)
                indexes.append(index);
        if (indexes.isEmpty())
            return;
        auto drag = new QDrag(this);
        drag->setMimeData(model()->mimeData(indexes));
        const QIcon icon = indexes.first().data(Qt::DecorationRole).value<QIcon>();
        if (!icon.isNull())
            drag->setPixmap(icon.pixmap(iconSize()));
        drag->exec(Qt::CopyAction | Qt::MoveAction | Qt::LinkAction, Qt::CopyAction);
    }
    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (event->mimeData()->hasUrls())
            event->acceptProposedAction();
        else
            event->ignore();
    }
    void dragMoveEvent(QDragMoveEvent *event) override
    {
        // The base class scrolls near the edges.
        QTreeView::dragMoveEvent(event);
        if (!event->mimeData()->hasUrls()) {
            event->ignore();
            return;
        }
        const QModelIndex index = indexAt(event->position().toPoint());
        const QPersistentModelIndex target = folderAt(index).isValid() ? QPersistentModelIndex(index.siblingAtColumn(0)) : QPersistentModelIndex();
        if (target != mDropTarget) {
            mDropTarget = target;
            viewport()->update();
        }
        event->acceptProposedAction();
    }
    void dragLeaveEvent(QDragLeaveEvent *event) override
    {
        QTreeView::dragLeaveEvent(event);
        mDropTarget = QPersistentModelIndex();
        viewport()->update();
    }
    void dropEvent(QDropEvent *event) override
    {
        const QUrl target = folderAt(indexAt(event->position().toPoint()));
        mDropTarget = QPersistentModelIndex();
        viewport()->update();
        if (!event->mimeData()->hasUrls())
            return;
        event->acceptProposedAction();
        dropped(event, target.isValid() ? target : folder());
    }
    void paintEvent(QPaintEvent *event) override
    {
        QTreeView::paintEvent(event);
        if (!mDropTarget.isValid())
            return;
        // The folder a drop goes into, outlined over the whole row.
        const QRect cell = visualRect(mDropTarget);
        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(palette().color(QPalette::Highlight), 2));
        painter.drawRoundedRect(QRectF(1, cell.top() + 1, viewport()->width() - 2, cell.height() - 2), 3, 3);
    }

private:
    QPersistentModelIndex mDropTarget;
};
// Typing a new name in place: the extension stays out of the selection, and
// Enter keeps the editor open while the name cannot be used.
class RenameDelegate : public QStyledItemDelegate
{
public:
    std::function<QString(const QModelIndex &, const QString &)> problem;
    std::function<void(const QModelIndex &, const QString &)> commit;
    explicit RenameDelegate(QObject *parent)
        : QStyledItemDelegate(parent)
    {
    }
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &, const QModelIndex &index) const override
    {
        auto editor = new QLineEdit(parent);
        editor->setProperty("renaming", QVariant::fromValue(QPersistentModelIndex(index)));
        return editor;
    }
    void setEditorData(QWidget *widget, const QModelIndex &index) const override
    {
        auto editor = static_cast<QLineEdit *>(widget);
        const QString name = index.data(Qt::EditRole).toString();
        editor->setText(name);
        const int dot = name.lastIndexOf(QLatin1Char('.'));
        const bool folder = index.data(KDirModel::FileItemRole).value<KFileItem>().isDir();
        const int length = !folder && dot > 0 ? dot : name.size();
        editor->setSelection(0, length);
        // The view selects all of it once the editor is shown.
        QTimer::singleShot(0, editor, [editor, length] {
            editor->setSelection(0, length);
        });
    }
    void setModelData(QWidget *widget, QAbstractItemModel *, const QModelIndex &index) const override
    {
        const QString name = static_cast<QLineEdit *>(widget)->text();
        if (name != index.data(Qt::EditRole).toString())
            commit(index, name);
    }
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QStyleOptionViewItem item = option;
        initStyleOption(&item, index);
        const QStyle *style = item.widget ? item.widget->style() : QApplication::style();
        QRect text = style->subElementRect(QStyle::SE_ItemViewItemText, &item, item.widget);
        text.setRight(option.rect.right());
        editor->setGeometry(text);
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        auto editor = qobject_cast<QLineEdit *>(watched);
        if (editor && event->type() == QEvent::KeyPress) {
            const int key = static_cast<QKeyEvent *>(event)->key();
            if (key == Qt::Key_Return || key == Qt::Key_Enter) {
                const auto index = editor->property("renaming").value<QPersistentModelIndex>();
                const QString reason = problem(index, editor->text());
                if (!reason.isEmpty()) {
                    QToolTip::showText(editor->mapToGlobal(QPoint(0, editor->height())), reason, editor);
                    return true;
                }
            }
        }
        return QStyledItemDelegate::eventFilter(watched, event);
    }
};
QToolButton *navigationButton(QWidget *parent, const char *icon, const QString &tip)
{
    auto button = new QToolButton(parent);
    button->setAutoRaise(true);
    button->setIcon(wallIcon({icon}));
    button->setToolTip(tip);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}
}
SortPane::SortPane(SortOperations *operations, QWidget *parent)
    : QFrame(parent)
    , mOperations(operations)
{
    setFrameShape(QFrame::NoFrame);
    // Room for the outline of the active pane.
    setContentsMargins(2, ActiveBarHeight, 2, 2);
    mModel = new KDirModel(this);
    mModel->dirLister()->setAutoErrorHandlingEnabled(false);
    mModel->dirLister()->setAutoUpdate(true);
    mProxy = new SortProxy(operations, this);
    mProxy->setSourceModel(mModel);
    auto staleTwins = new QTimer(this);
    staleTwins->setSingleShot(true);
    staleTwins->setInterval(0);
    connect(staleTwins, &QTimer::timeout, mProxy, &SortProxy::hideStaleTwins);
    for (auto change : {&QAbstractItemModel::rowsInserted, &QAbstractItemModel::rowsRemoved})
        connect(mModel, change, staleTwins, qOverload<>(&QTimer::start));
    connect(mModel, &QAbstractItemModel::modelReset, staleTwins, qOverload<>(&QTimer::start));

    mNumberLabel = new QLabel(this);
    mNumberLabel->setAlignment(Qt::AlignCenter);
    mNumberLabel->setAutoFillBackground(true);
    QFont numberFont = mNumberLabel->font();
    numberFont.setBold(true);
    mNumberLabel->setFont(numberFont);
    mNumberLabel->setMinimumWidth(mNumberLabel->fontMetrics().horizontalAdvance(QStringLiteral("00")) + 8);
    mBackButton = navigationButton(this, "go-previous", i18n("Back (Alt+Left)"));
    mForwardButton = navigationButton(this, "go-next", i18n("Forward (Alt+Right)"));
    mUpButton = navigationButton(this, "go-up", i18n("Parent folder (Backspace)"));
    mNavigator = new KUrlNavigator(new KFilePlacesModel(this), QUrl(), this);
    // Places put the other disks one click away, and the path starts there.
    mNavigator->setPlacesSelectorVisible(true);
    mNavigator->setActive(false);
    auto top = new QHBoxLayout;
    top->setContentsMargins(0, 0, 0, 0);
    top->setSpacing(2);
    top->addWidget(mNumberLabel);
    top->addWidget(mBackButton);
    top->addWidget(mForwardButton);
    top->addWidget(mUpButton);
    top->addWidget(mNavigator, 1);

    mFilter = new QLineEdit(this);
    mFilter->setClearButtonEnabled(true);
    mFilter->setPlaceholderText(i18n("Filter names (Ctrl+F)"));

    auto view = new SortView(this);
    mView = view;
    mView->setModel(mProxy);
    mView->setRootIsDecorated(false);
    mView->setItemsExpandable(false);
    mView->setUniformRowHeights(true);
    mView->setAllColumnsShowFocus(true);
    mView->setSortingEnabled(true);
    mView->sortByColumn(KDirModel::Name, Qt::AscendingOrder);
    mView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    mView->setSelectionBehavior(QAbstractItemView::SelectRows);
    mView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    mView->setDragEnabled(true);
    mView->setAcceptDrops(true);
    mView->setDropIndicatorShown(false);
    mView->setDragDropMode(QAbstractItemView::DragDrop);
    mView->setContextMenuPolicy(Qt::CustomContextMenu);
    mView->setIconSize(QSize(32, 32));
    for (int column = KDirModel::ModifiedTime + 1; column < KDirModel::ColumnCount; ++column)
        mView->setColumnHidden(column, true);
    mView->header()->setStretchLastSection(false);
    mView->header()->setSectionResizeMode(KDirModel::Name, QHeaderView::Stretch);
    mView->header()->setSectionResizeMode(KDirModel::Size, QHeaderView::ResizeToContents);
    mView->header()->setSectionResizeMode(KDirModel::ModifiedTime, QHeaderView::ResizeToContents);
    auto previews = new KFilePreviewGenerator(mView);
    previews->setPreviewShown(true);
    auto delegate = new RenameDelegate(mView);
    mView->setItemDelegateForColumn(KDirModel::Name, delegate);
    delegate->problem = [this](const QModelIndex &index, const QString &name) {
        if (const QString problem = SortOperations::nameProblem(name); !problem.isEmpty())
            return problem;
        const KFileItem entry = mProxy->item(index);
        if (entry.isNull() || name == entry.name() || name.compare(entry.name(), Qt::CaseInsensitive) == 0 || !entry.isLocalFile())
            return QString();
        if (QFileInfo::exists(QFileInfo(entry.localPath()).dir().filePath(name)))
            return i18n("\"%1\" already exists here", name);
        return QString();
    };
    delegate->commit = [this](const QModelIndex &index, const QString &name) {
        const KFileItem entry = mProxy->item(index);
        if (!entry.isNull())
            Q_EMIT renameRequested(entry.url(), name);
    };
    view->folderAt = [this](const QModelIndex &index) {
        const KFileItem entry = mProxy->item(index);
        return !entry.isNull() && entry.isDir() && !mOperations->isBusy(entry.url()) ? entry.url() : QUrl();
    };
    view->folder = [this] {
        return url();
    };
    view->dropped = [this](QDropEvent *event, const QUrl &folder) {
        Q_EMIT activated();
        Q_EMIT dropped(event, folder);
    };

    mPlayer = new SortPlayer(this);
    mStatus = new QLabel(this);
    mStatus->setForegroundRole(QPalette::PlaceholderText);
    mStatus->setContentsMargins(4, 0, 4, 0);
    mStatus->setMinimumWidth(1);
    auto browser = new QWidget(this);
    auto browserLayout = new QVBoxLayout(browser);
    browserLayout->setContentsMargins(0, 0, 0, 0);
    browserLayout->setSpacing(2);
    browserLayout->addLayout(top);
    browserLayout->addWidget(mFilter);
    browserLayout->addWidget(mView, 1);
    browserLayout->addWidget(mStatus);
    mSplitter = new QSplitter(Qt::Vertical, this);
    mSplitter->setChildrenCollapsible(false);
    mSplitter->addWidget(browser);
    mSplitter->addWidget(mPlayer);
    mSplitter->setStretchFactor(0, 3);
    mSplitter->setStretchFactor(1, 2);
    // The player gets a good part of the height from the start.
    mSplitter->setSizes({550, 450});
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(mSplitter);

    mPreviewTimer = new QTimer(this);
    mPreviewTimer->setSingleShot(true);
    // Holding an arrow key walks the list without starting every file on
    // the way; the file it rests on plays.
    mPreviewTimer->setInterval(180);
    connect(mPreviewTimer, &QTimer::timeout, this, &SortPane::previewCurrent);
    mStatusTimer = new QTimer(this);
    mStatusTimer->setSingleShot(true);
    mStatusTimer->setInterval(30);
    connect(mStatusTimer, &QTimer::timeout, this, &SortPane::updateStatus);

    connect(mView->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] {
        if (mQuietCurrent)
            return;
        // Picking something by hand wins over a selection still waiting
        // for its files to be listed.
        mPendingSelection.clear();
        mPreviewTimer->start();
    });
    connect(mView->selectionModel(), &QItemSelectionModel::selectionChanged, this, &SortPane::scheduleStatus);
    connect(mView, &QAbstractItemView::clicked, this, [this](const QModelIndex &index) {
        // A click plays at once.
        if (index.isValid() && QApplication::keyboardModifiers() == Qt::NoModifier) {
            mPreviewTimer->stop();
            previewCurrent();
        }
    });
    connect(mView, &QAbstractItemView::doubleClicked, this, [this](const QModelIndex &index) {
        if (index.isValid())
            openCurrent();
    });
    connect(mView, &QWidget::customContextMenuRequested, this, [this](const QPoint &position) {
        Q_EMIT activated();
        Q_EMIT contextMenuRequested(mView->viewport()->mapToGlobal(position));
    });
    connect(mFilter, &QLineEdit::textChanged, this, [this](const QString &text) {
        mProxy->setNameFilter(text);
        scheduleStatus();
    });
    connect(mNavigator, &KUrlNavigator::activated, this, [this] {
        if (!mSettingUrl)
            Q_EMIT activated();
    });
    connect(mNavigator, &KUrlNavigator::urlChanged, this, &SortPane::openFolder);
    connect(mNavigator, &KUrlNavigator::historyChanged, this, &SortPane::updateHistoryButtons);
    connect(mNavigator, &KUrlNavigator::urlsDropped, this, [this](const QUrl &destination, QDropEvent *event) {
        Q_EMIT activated();
        Q_EMIT dropped(event, destination);
    });
    connect(mNavigator, &KUrlNavigator::returnPressed, this, [this] {
        mNavigator->setUrlEditable(false);
        focusList();
    });
    connect(mNavigator, &KUrlNavigator::editableStateChanged, this, [this](bool editable) {
        if (!editable && mActive && !QApplication::activePopupWidget()) {
            QWidget *focus = QApplication::focusWidget();
            if (!focus || (isAncestorOf(focus) && focus != mFilter && !mFilter->isAncestorOf(focus)))
                focusList();
        }
    });
    connect(mBackButton, &QToolButton::clicked, this, [this] {
        Q_EMIT activated();
        goBack();
    });
    connect(mForwardButton, &QToolButton::clicked, this, [this] {
        Q_EMIT activated();
        goForward();
    });
    connect(mUpButton, &QToolButton::clicked, this, [this] {
        Q_EMIT activated();
        goUp();
    });
    connect(mPlayer, &SortPlayer::activated, this, &SortPane::activated);
    if (auto seek = mPlayer->findChild<QSlider *>())
        seek->installEventFilter(this);
    KDirLister *lister = mModel->dirLister();
    connect(lister, &KCoreDirLister::completed, this, [this] {
        applyPendingSelection();
        scheduleStatus();
    });
    connect(lister, &KCoreDirLister::jobError, this, [this](KIO::Job *job) {
        mListingError = job->errorString();
        scheduleStatus();
    });
    connect(lister, &KCoreDirLister::itemsDeleted, this, [this](const KFileItemList &items) {
        // The folder itself went away: show the nearest one still there.
        const QUrl gone = url();
        for (const KFileItem &item : items) {
            if (item.url().matches(gone, QUrl::StripTrailingSlash)) {
                QUrl parent = gone;
                while (parent.isLocalFile() && !QFileInfo(parent.toLocalFile()).isDir() && parent.path() != QLatin1String("/")) {
                    const QUrl up = KIO::upUrl(parent);
                    if (up.matches(parent, QUrl::StripTrailingSlash))
                        break;
                    parent = up;
                }
                QTimer::singleShot(0, this, [this, gone, parent] {
                    if (url().matches(gone, QUrl::StripTrailingSlash))
                        setUrl(parent);
                });
                return;
            }
        }
    });
    connect(mProxy, &QAbstractItemModel::rowsInserted, this, [this] {
        applyPendingSelection();
        scheduleStatus();
    });
    connect(mProxy, &QAbstractItemModel::rowsRemoved, this, &SortPane::scheduleStatus);
    // A rename in the same folder changes a row instead of adding one.
    connect(mProxy, &QAbstractItemModel::dataChanged, this, &SortPane::applyPendingSelection);
    connect(mProxy, &QAbstractItemModel::modelReset, this, &SortPane::scheduleStatus);
    connect(mProxy, &QAbstractItemModel::layoutChanged, this, &SortPane::scheduleStatus);

    for (QWidget *watched : {static_cast<QWidget *>(mView),
                             mView->viewport(),
                             static_cast<QWidget *>(mView->header()),
                             static_cast<QWidget *>(mView->verticalScrollBar()),
                             static_cast<QWidget *>(mView->horizontalScrollBar()),
                             static_cast<QWidget *>(mFilter),
                             static_cast<QWidget *>(mPlayer)})
        watched->installEventFilter(this);
    if (QWidget *handle = mSplitter->handle(1))
        handle->installEventFilter(this);
    if (auto info = mPlayer->findChild<KSqueezedTextLabel *>())
        info->installEventFilter(this);
    mNavigator->installEventFilter(this);
    setFocusProxy(mView);
    updateNumber();
    updateHistoryButtons();
}
SortPane::~SortPane() = default;
void SortPane::setNumber(int number)
{
    mNumber = number;
    updateNumber();
}
void SortPane::updateNumber()
{
    mNumberLabel->setText(QString::number(mNumber));
    // The active group's colours, whatever group a copied palette is in.
    QPalette palette = this->palette();
    if (mActive) {
        palette.setColor(QPalette::Window, palette.color(QPalette::Active, QPalette::Highlight));
        palette.setColor(QPalette::WindowText, palette.color(QPalette::Active, QPalette::HighlightedText));
    } else {
        palette.setColor(QPalette::Window, palette.color(QPalette::Active, QPalette::AlternateBase));
        palette.setColor(QPalette::WindowText, palette.color(QPalette::Active, QPalette::WindowText));
    }
    mNumberLabel->setPalette(palette);
    mNumberLabel->setToolTip(i18n("Pane %1. Alt+%1 moves the selected files here; Ctrl+%1 comes here.", mNumber));
}
void SortPane::setActive(bool active)
{
    if (mActive == active)
        return;
    mActive = active;
    {
        const QSignalBlocker blocker(mNavigator);
        mNavigator->setActive(active);
    }
    if (isBigPlayer())
        mPlayer->setFocusPolicy(active ? Qt::StrongFocus : Qt::TabFocus);
    updateNumber();
    update();
}
void SortPane::paintEvent(QPaintEvent *event)
{
    QFrame::paintEvent(event);
    if (!mActive)
        return;
    // A filled band on top and a thin frame: visible whatever the theme
    // does with thin lines.
    const QColor accent = palette().color(QPalette::Active, QPalette::Highlight);
    QPainter painter(this);
    painter.fillRect(QRect(0, 0, width(), ActiveBarHeight), accent);
    painter.setPen(QPen(accent, 2));
    painter.drawRect(QRectF(rect()).adjusted(1, 1, -1, -1));
}
void SortPane::mousePressEvent(QMouseEvent *event)
{
    Q_EMIT activated();
    if (event->button() == Qt::BackButton || event->button() == Qt::ForwardButton) {
        event->button() == Qt::BackButton ? goBack() : goForward();
        event->accept();
        return;
    }
    QFrame::mousePressEvent(event);
}
void SortPane::setUrl(const QUrl &folder)
{
    if (!folder.isValid())
        return;
    if (mNavigator->locationUrl().matches(folder, QUrl::StripTrailingSlash) && mModel->dirLister()->url().isValid())
        return;
    mSettingUrl = true;
    mNavigator->setLocationUrl(folder);
    {
        const QSignalBlocker blocker(mNavigator);
        mNavigator->setActive(mActive);
    }
    mSettingUrl = false;
    // The navigator reports a change only when the url differs from its own.
    if (!mModel->dirLister()->url().matches(folder, QUrl::StripTrailingSlash))
        openFolder(folder);
}
void SortPane::openFolder(const QUrl &folder)
{
    if (mModel->dirLister()->url().matches(folder, QUrl::StripTrailingSlash))
        return;
    mListingError.clear();
    mFreeSpace = -1;
    mPendingSelection.clear();
    if (mCameFrom.isValid() && KIO::upUrl(mCameFrom).matches(folder, QUrl::StripTrailingSlash)) {
        mPendingSelection = {mCameFrom};
        mPendingPlay = false;
    }
    mCameFrom = QUrl();
    // The filter belongs to the folder it was typed in.
    mFilter->clear();
    mModel->openUrl(folder);
    refreshFreeSpace();
    scheduleStatus();
    Q_EMIT urlChanged(folder);
}
QUrl SortPane::url() const
{
    return mNavigator->locationUrl();
}
QString SortPane::folderName() const
{
    const QUrl folder = url().adjusted(QUrl::StripTrailingSlash);
    return folder.fileName().isEmpty() ? folder.toDisplayString(QUrl::PreferLocalFile) : folder.fileName();
}
KFileItem SortPane::currentItem() const
{
    return mProxy->item(mView->currentIndex());
}
KFileItemList SortPane::selectedItems() const
{
    QModelIndexList rows = mView->selectionModel()->selectedRows();
    std::sort(rows.begin(), rows.end(), [](const QModelIndex &a, const QModelIndex &b) {
        return a.row() < b.row();
    });
    KFileItemList items;
    for (const QModelIndex &row : std::as_const(rows)) {
        const KFileItem entry = mProxy->item(row);
        if (!entry.isNull())
            items.append(entry);
    }
    return items;
}
QList<QUrl> SortPane::selectedUrls() const
{
    return selectedItems().urlList();
}
void SortPane::setVideosOnly(bool videosOnly)
{
    mProxy->setVideosOnly(videosOnly);
    scheduleStatus();
}
void SortPane::setShowHidden(bool show)
{
    if (mModel->dirLister()->showHiddenFiles() == show)
        return;
    mModel->dirLister()->setShowHiddenFiles(show);
    mModel->dirLister()->emitChanges();
}
void SortPane::focusList()
{
    if (isBigPlayer()) {
        mPlayer->setFocusPolicy(Qt::StrongFocus);
        mPlayer->setFocus(Qt::OtherFocusReason);
        return;
    }
    mView->setFocus(Qt::OtherFocusReason);
    if (!mView->currentIndex().isValid() && mProxy->rowCount() > 0) {
        mQuietCurrent = true;
        mView->selectionModel()->setCurrentIndex(mProxy->index(0, 0), QItemSelectionModel::NoUpdate);
        mQuietCurrent = false;
    }
}
void SortPane::focusFilter()
{
    if (isBigPlayer())
        toggleBigPlayer();
    mFilter->setFocus(Qt::ShortcutFocusReason);
    mFilter->selectAll();
}
void SortPane::editLocation()
{
    if (isBigPlayer())
        toggleBigPlayer();
    mNavigator->setUrlEditable(true);
    mNavigator->setFocus();
    if (auto editor = mNavigator->editor(); editor && editor->lineEdit())
        editor->lineEdit()->selectAll();
}
void SortPane::goUp()
{
    const QUrl folder = url();
    const QUrl parent = KIO::upUrl(folder);
    if (parent.matches(folder, QUrl::StripTrailingSlash))
        return;
    mCameFrom = folder.adjusted(QUrl::StripTrailingSlash);
    mNavigator->setLocationUrl(parent);
}
void SortPane::goBack()
{
    mNavigator->goBack();
}
void SortPane::goForward()
{
    mNavigator->goForward();
}
void SortPane::updateHistoryButtons()
{
    mBackButton->setEnabled(mNavigator->historyIndex() + 1 < mNavigator->historySize());
    mForwardButton->setEnabled(mNavigator->historyIndex() > 0);
    mUpButton->setEnabled(!KIO::upUrl(url()).matches(url(), QUrl::StripTrailingSlash));
}
void SortPane::openCurrent()
{
    const KFileItem entry = currentItem();
    if (entry.isNull())
        return;
    if (entry.isDir()) {
        mNavigator->setLocationUrl(entry.url());
        return;
    }
    // A file plays; one already playing goes on (Space pauses).
    if (mPlayer->item().url() != entry.url())
        previewCurrent();
    else if (!mPlayer->isPlaying())
        mPlayer->togglePlayback();
    Q_EMIT activated();
}
void SortPane::startRename()
{
    // The one selected entry, which need not be the current one.
    const QModelIndexList selected = mView->selectionModel()->selectedRows();
    QModelIndex index = (selected.size() == 1 ? selected.first() : mView->currentIndex()).siblingAtColumn(KDirModel::Name);
    if (selected.size() == 1 && index != mView->currentIndex().siblingAtColumn(KDirModel::Name)) {
        mQuietCurrent = true;
        mView->selectionModel()->setCurrentIndex(index, QItemSelectionModel::NoUpdate);
        mQuietCurrent = false;
    }
    if (!index.isValid() || !(index.flags() & Qt::ItemIsEditable))
        return;
    if (isBigPlayer())
        toggleBigPlayer();
    mView->scrollTo(index);
    mView->edit(index);
}
void SortPane::previewCurrent()
{
    mPreviewTimer->stop();
    const KFileItem entry = currentItem();
    if (entry.isNull() || mOperations->isBusy(entry.url()))
        return;
    mPlayer->showItem(entry);
}
QModelIndex SortPane::indexForUrl(const QUrl &url) const
{
    const QModelIndex source = mModel->indexForUrl(url);
    return source.isValid() ? mProxy->mapFromSource(source) : QModelIndex();
}
void SortPane::stepPast(const QList<QUrl> &leaving)
{
    const auto isLeaving = [&leaving](const QUrl &url) {
        return std::any_of(leaving.cbegin(), leaving.cend(), [&url](const QUrl &gone) {
            return gone.matches(url, QUrl::StripTrailingSlash) || gone.isParentOf(url);
        });
    };
    const KFileItem current = currentItem();
    if (!current.isNull() && !isLeaving(current.url()))
        return;
    const int rows = mProxy->rowCount();
    int last = -1, first = -1;
    for (int row = 0; row < rows; ++row) {
        if (isLeaving(mProxy->item(mProxy->index(row, 0)).url())) {
            last = row;
            if (first < 0)
                first = row;
        }
    }
    if (last < 0)
        return;
    // Only files: a key held down for files must never reach a folder.
    const auto usable = [&](int row) {
        const KFileItem entry = mProxy->item(mProxy->index(row, 0));
        return !entry.isNull() && !entry.isDir() && !isLeaving(entry.url()) && !mOperations->isBusy(entry.url());
    };
    int next = -1;
    for (int row = last + 1; row < rows && next < 0; ++row)
        if (usable(row))
            next = row;
    for (int row = first - 1; row >= 0 && next < 0; --row)
        if (usable(row))
            next = row;
    if (next < 0) {
        // No file left: nothing selected, nothing for Space to reopen.
        mQuietCurrent = true;
        mView->selectionModel()->clearSelection();
        mView->selectionModel()->setCurrentIndex(QModelIndex(), QItemSelectionModel::NoUpdate);
        mQuietCurrent = false;
        mPlayer->clear();
        return;
    }
    const QModelIndex index = mProxy->index(next, 0);
    mQuietCurrent = true;
    mView->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    mQuietCurrent = false;
    mView->scrollTo(index);
    previewCurrent();
}
void SortPane::select(const QList<QUrl> &urls, bool play)
{
    mPendingSelection = urls;
    mPendingPlay = play;
    mPendingApplied = false;
    mPendingSince.start();
    applyPendingSelection();
}
void SortPane::applyPendingSelection()
{
    if (mPendingSelection.isEmpty())
        return;
    // Entries that never show up (filtered out, or gone again) stop waiting.
    if (mPendingSince.isValid() && mPendingSince.elapsed() > PendingSelectionWait) {
        mPendingSelection.clear();
        return;
    }
    QItemSelection selection;
    QModelIndex first;
    QList<QUrl> missing;
    for (const QUrl &url : std::as_const(mPendingSelection)) {
        const QModelIndex index = indexForUrl(url);
        if (!index.isValid()) {
            missing.append(url);
            continue;
        }
        if (!first.isValid())
            first = index;
        selection.select(index, index.siblingAtColumn(mProxy->columnCount() - 1));
    }
    if (!first.isValid())
        return;
    mPendingSelection = missing;
    // Entries listed in a later batch join those selected already.
    const bool joining = mPendingApplied;
    mPendingApplied = true;
    mQuietCurrent = true;
    if (!joining)
        mView->selectionModel()->setCurrentIndex(first, QItemSelectionModel::NoUpdate);
    mView->selectionModel()->select(selection, joining ? QItemSelectionModel::Select : QItemSelectionModel::ClearAndSelect);
    mQuietCurrent = false;
    if (joining)
        return;
    mView->scrollTo(first);
    if (mPendingPlay)
        previewCurrent();
}
void SortPane::refreshFreeSpace()
{
    const QUrl folder = url();
    if (!folder.isValid())
        return;
    auto job = KIO::fileSystemFreeSpace(folder);
    connect(job, &KJob::result, this, [this, job, folder] {
        if (!job->error() && folder.matches(url(), QUrl::StripTrailingSlash))
            mFreeSpace = qint64(job->availableSize());
        scheduleStatus();
    });
}
void SortPane::toggleBigPlayer()
{
    QWidget *browser = mSplitter->widget(0);
    const bool big = !browser->isHidden();
    // The player holds the keys while the list is hidden; they act on the
    // list's selection as before.
    // Only then: a click on a player beside its list must not take focus,
    // which would change the active pane before the click is handled.
    if (big) {
        mPlayer->setFocusPolicy(Qt::StrongFocus);
        setFocusProxy(mPlayer);
        mPlayer->setFocus(Qt::OtherFocusReason);
        browser->setVisible(false);
    } else {
        browser->setVisible(true);
        setFocusProxy(mView);
        mView->setFocus(Qt::OtherFocusReason);
        mPlayer->setFocusPolicy(Qt::NoFocus);
    }
}
bool SortPane::isBigPlayer() const
{
    return mSplitter->widget(0)->isHidden();
}
int SortPane::selectFilesOrAll()
{
    // Files first; a second Ctrl+A adds the folders.
    QItemSelection files;
    int fileCount = 0;
    for (int row = 0; row < mProxy->rowCount(); ++row) {
        const QModelIndex index = mProxy->index(row, 0);
        const KFileItem entry = mProxy->item(index);
        if (!entry.isNull() && !entry.isDir() && (index.flags() & Qt::ItemIsSelectable)) {
            files.select(index, index.siblingAtColumn(mProxy->columnCount() - 1));
            ++fileCount;
        }
    }
    const KFileItemList selected = selectedItems();
    const bool allFiles = fileCount > 0 && selected.size() == fileCount && std::none_of(selected.cbegin(), selected.cend(), [](const KFileItem &item) {
        return item.isDir();
    });
    if (allFiles || fileCount == 0) {
        mView->selectAll();
        return -1;
    }
    mView->selectionModel()->select(files, QItemSelectionModel::ClearAndSelect);
    return fileCount;
}
void SortPane::updateBusy()
{
    mProxy->refreshBusy();
}
void SortPane::scheduleStatus()
{
    mStatusTimer->start();
}
void SortPane::updateStatus()
{
    updateHistoryButtons();
    if (!mListingError.isEmpty()) {
        mStatus->setText(mListingError);
        mStatus->setToolTip(mListingError);
        return;
    }
    int files = 0, folders = 0;
    for (int row = 0; row < mProxy->rowCount(); ++row) {
        if (mProxy->item(mProxy->index(row, 0)).isDir())
            ++folders;
        else
            ++files;
    }
    QStringList parts;
    parts << i18np("1 file", "%1 files", files);
    if (folders > 0)
        parts << i18np("1 folder", "%1 folders", folders);
    const KFileItemList selected = selectedItems();
    if (selected.size() > 1 || (selected.size() == 1 && !selected.first().isDir())) {
        KIO::filesize_t size = 0;
        for (const KFileItem &entry : selected)
            if (!entry.isDir())
                size += entry.size();
        parts << i18np("1 selected, %2", "%1 selected, %2", selected.size(), KIO::convertSize(size));
    }
    if (mFreeSpace >= 0)
        parts << i18n("%1 free", KIO::convertSize(KIO::filesize_t(mFreeSpace)));
    if (!mFilter->text().isEmpty())
        parts << i18n("filtered");
    const QString text = parts.join(QStringLiteral(" · "));
    mStatus->setText(mStatus->fontMetrics().elidedText(text, Qt::ElideRight, qMax(40, mStatus->width() - 8)));
    mStatus->setToolTip(text);
}
QByteArray SortPane::saveState() const
{
    QByteArray state;
    QDataStream stream(&state, QIODevice::WriteOnly);
    stream << quint8(1) << mSplitter->saveState() << mView->header()->saveState();
    return state;
}
void SortPane::restoreState(const QByteArray &state)
{
    QDataStream stream(state);
    quint8 version = 0;
    QByteArray splitter, header;
    stream >> version >> splitter >> header;
    if (version != 1 || stream.status() != QDataStream::Ok)
        return;
    mSplitter->restoreState(splitter);
    mView->header()->restoreState(header);
    for (int column = KDirModel::ModifiedTime + 1; column < KDirModel::ColumnCount; ++column)
        mView->setColumnHidden(column, true);
}
bool SortPane::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        // The mouse's own back and forward buttons walk this pane's history.
        const auto button = static_cast<QMouseEvent *>(event)->button();
        if (button == Qt::BackButton || button == Qt::ForwardButton) {
            Q_EMIT activated();
            button == Qt::BackButton ? goBack() : goForward();
            return true;
        }
        if (watched != mFilter && watched != mView && watched != mView->viewport())
            Q_EMIT activated();
        break;
    }
    case QEvent::FocusIn:
        Q_EMIT activated();
        break;
    case QEvent::Resize:
        if (watched == mView)
            scheduleStatus();
        break;
    case QEvent::KeyPress: {
        const auto key = static_cast<QKeyEvent *>(event);
        if (watched == mFilter) {
            // From the filter, the arrows and Escape lead back to the list.
            if (key->key() == Qt::Key_Down || key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
                focusList();
                return true;
            }
            if (key->key() == Qt::Key_Escape) {
                if (mFilter->text().isEmpty())
                    focusList();
                else
                    mFilter->clear();
                return true;
            }
        }
        if (watched == mNavigator && key->key() == Qt::Key_Escape && mNavigator->isUrlEditable()) {
            mNavigator->setUrlEditable(false);
            focusList();
            return true;
        }
        break;
    }
    default:
        break;
    }
    return QFrame::eventFilter(watched, event);
}
}
#include "moc_sortpane.cpp"
