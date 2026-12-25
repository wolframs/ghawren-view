/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "videowallpage.h"
#include "sortoperations.h"
#include "videopane.h"

#include <KAcceleratorManager>
#include <KConfigGroup>
#include <KSharedConfig>
#include <KSqueezedTextLabel>
#include <QAbstractItemView>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QAudio>
#include <QAudioOutput>
#include <QClipboard>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QMediaPlayer>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPlatformSurfaceEvent>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStyle>
#include <QStyleOptionToolButton>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <QWidgetAction>
#include <QWindow>
#include <algorithm>
#include <functional>
#include <numeric>

#include <KLocalizedString>
#include <lib/mimetypeutils.h>
#include <utility>

namespace Gwenview
{
namespace
{
// A place to drop videos for a pane of their own: the empty cell of the grid,
// and the strip that shows during a drag when the grid has none.
// Drawn rather than taken from the icon theme, so that it is the colour of
// the words beside it under every colour scheme.
class PlusSign : public QWidget
{
public:
    explicit PlusSign(QWidget *parent)
        : QWidget(parent)
    {
        setFixedSize(22, 22);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(palette().color(QPalette::Active, QPalette::WindowText), 2.5, Qt::SolidLine, Qt::RoundCap));
        const QRectF area = QRectF(rect()).adjusted(4, 4, -4, -4);
        painter.drawLine(QPointF(area.center().x(), area.top()), QPointF(area.center().x(), area.bottom()));
        painter.drawLine(QPointF(area.left(), area.center().y()), QPointF(area.right(), area.center().y()));
    }
};
class WallDropTarget : public QWidget
{
public:
    // Whether a drop of this would open a pane now.
    std::function<bool(const QMimeData *)> wanted;
    std::function<void(const QList<QUrl> &)> add;
    std::function<void(const WallEntries &)> move;
    // The strip draws its outline; the empty cell is recognizable by its size.
    bool framed = false;
    explicit WallDropTarget(QWidget *parent)
        : QWidget(parent)
    {
        setAcceptDrops(true);
    }

protected:
    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (wanted && wanted(event->mimeData()) && WallDrag::take(event))
            setHovered(true);
    }
    void dragMoveEvent(QDragMoveEvent *event) override
    {
        if (!wanted || !wanted(event->mimeData()) || !WallDrag::take(event))
            event->ignore();
    }
    void dragLeaveEvent(QDragLeaveEvent *) override
    {
        setHovered(false);
    }
    void dropEvent(QDropEvent *event) override
    {
        setHovered(false);
        if (!wanted || !wanted(event->mimeData()) || !WallDrag::take(event))
            return;
        const WallEntries entries = WallDrag::entries(event->mimeData());
        if (entries.isValid())
            move(entries);
        else
            add(event->mimeData()->urls());
    }
    void paintEvent(QPaintEvent *event) override
    {
        if (!framed) {
            QWidget::paintEvent(event);
            return;
        }
        // In the text colour, which stands out from the wall whatever the
        // theme makes of its highlight.
        QColor outline = palette().color(QPalette::Active, QPalette::WindowText);
        outline.setAlpha(mHovered ? 255 : 170);
        QColor fill = outline;
        fill.setAlpha(mHovered ? 75 : 22);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(outline, 2, mHovered ? Qt::SolidLine : Qt::DashLine));
        painter.setBrush(fill);
        painter.drawRoundedRect(QRectF(rect()).adjusted(5, 4, -5, -4), 8, 8);
    }

private:
    void setHovered(bool hovered)
    {
        if (mHovered == hovered)
            return;
        mHovered = hovered;
        update();
    }
    bool mHovered = false;
};
class VideoWallBackground : public QWidget
{
public:
    explicit VideoWallBackground(QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("videoWallBackground"));
        setAttribute(Qt::WA_OpaquePaintEvent);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        QColor background = palette().color(QPalette::Window);
        background.setAlpha(255);
        painter.fillRect(rect(), background);
    }
};
// The key reference in the wall's corner. Each QVideoWidget presents through
// an embedded native window (a QVideoWindow in a window container), and an
// ordinary sibling widget cannot paint over it. The reference therefore paints
// into a native child window of its own, opaque and left out of input: the
// pointer and the keyboard go to what lies beneath.
// Stacking: a new native child window starts above its siblings, on X11 and
// as a Wayland subsurface alike, while raising one later works only on X11
// (Qt's Wayland windows ignore raise() for subsurfaces). So the reference
// recreates its window whenever a video window appears after it.
// The native child sits in this plain host so that Qt's rule of making a
// native widget's siblings native too stops at the host, away from the panes.
// The host must still be the wall's topmost child widget: Qt composes the
// window's widgets in one buffer and copies the native child's rectangle out
// of it, so a pane widget stacked above the host would show inside the
// reference.
class ShortcutHelp : public QWidget
{
public:
    struct Group {
        QString title;
        QList<VideoPane::KeyReference> rows;
        bool operator==(const Group &other) const
        {
            return title == other.title && rows == other.rows;
        }
    };
    explicit ShortcutHelp(QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("wallShortcutHelp"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setFocusPolicy(Qt::NoFocus);
        setAccessibleName(i18n("Keyboard shortcuts"));
        hide();
    }
    void setContent(const QString &title, const QString &hint, const QList<Group> &groups)
    {
        if (title == mTitle && hint == mHint && groups == mGroups)
            return;
        mTitle = title;
        mHint = hint;
        mGroups = groups;
        QStringList lines;
        for (const auto &group : std::as_const(mGroups)) {
            lines.append(group.title);
            for (const auto &row : group.rows)
                lines.append(row.keys + QLatin1Char('\t') + row.action);
        }
        setAccessibleDescription(lines.join(QLatin1Char('\n')));
        relayout();
    }
    // Lays the reference out in the bottom-right corner of `area`.
    void place(const QRect &area)
    {
        if (area == mArea)
            return;
        mArea = area;
        relayout();
    }
    void present()
    {
        if (!mSurface || mStale)
            createSurface();
        show();
        raise();
    }
    // Another native window was created; ours must come back on top.
    void surfaceCreated(QWindow *window)
    {
        if (mSurface && window == mSurface->windowHandle())
            return;
        mStale = true;
        scheduleRestack();
    }

protected:
    // The wall page itself may have been hidden while panes were added.
    void showEvent(QShowEvent *event) override
    {
        QWidget::showEvent(event);
        scheduleRestack();
    }

private:
    void scheduleRestack()
    {
        if (!mStale || !mSurface || !isVisible() || mRestackPending)
            return;
        mRestackPending = true;
        QTimer::singleShot(0, this, [this] {
            mRestackPending = false;
            if (isVisible() && mStale) {
                raise();
                createSurface();
            }
        });
    }
    class Surface : public QWidget
    {
    public:
        using QWidget::QWidget;
        std::function<void(QPainter &)> paint;

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QPainter painter(this);
            paint(painter);
        }
    };
    void createSurface()
    {
        mStale = false;
        delete mSurface;
        mSurface = new Surface(this);
        mSurface->setObjectName(QStringLiteral("wallShortcutHelpSurface"));
        mSurface->setWindowFlag(Qt::WindowTransparentForInput);
        mSurface->setAttribute(Qt::WA_TransparentForMouseEvents);
        mSurface->setAttribute(Qt::WA_ShowWithoutActivating);
        mSurface->setAttribute(Qt::WA_NativeWindow);
        mSurface->setAttribute(Qt::WA_DontCreateNativeAncestors);
        mSurface->setAttribute(Qt::WA_OpaquePaintEvent);
        mSurface->setFocusPolicy(Qt::NoFocus);
        mSurface->paint = [this](QPainter &painter) {
            paintReference(painter);
        };
        mSurface->setGeometry(rect());
        mSurface->show();
    }
    void paintReference(QPainter &painter)
    {
        QColor background = palette().color(QPalette::Window);
        background.setAlpha(255);
        QColor text = palette().color(QPalette::WindowText);
        text.setAlpha(255);
        QColor border = palette().color(QPalette::Mid);
        border.setAlpha(255);
        painter.fillRect(rect(), background);
        painter.setPen(border);
        painter.drawRect(rect().adjusted(0, 0, -1, -1));
        painter.setPen(text);
        QFont bold = mFont;
        bold.setBold(true);
        for (const auto &cell : std::as_const(mCells)) {
            if (cell.rule) {
                painter.setPen(border);
                painter.drawLine(cell.rect.topLeft(), cell.rect.topRight());
                painter.setPen(text);
                continue;
            }
            painter.setFont(cell.bold ? bold : mFont);
            painter.drawText(cell.rect, cell.flags, cell.text);
        }
    }
    struct Cell {
        QRect rect;
        QString text;
        bool bold = false;
        bool rule = false;
        int flags = Qt::AlignLeft | Qt::AlignTop;
    };
    // The fewest columns that keep the reference in the lower part of the
    // wall; more columns only while they fit its width, smaller text last.
    void relayout()
    {
        if (!parentWidget() || mArea.isEmpty())
            return;
        const QFont base = parentWidget()->font();
        const int margin = QFontMetrics(base).height() * 3 / 4;
        const QSize available = mArea.size() - QSize(2 * margin, 2 * margin);
        int chosenStep = 0;
        int chosenColumns = 1;
        bool found = false;
        for (int step = 0; step < 4 && !found; ++step) {
            mFont = base;
            if (step > 0 && base.pointSizeF() > 0)
                mFont.setPointSizeF(base.pointSizeF() * (1.0 - 0.1 * step));
            int fitting = 0;
            for (int columns = 1; columns <= 4; ++columns) {
                const QSize size = layOut(columns);
                if (size.width() > available.width())
                    break;
                if (size.height() <= available.height())
                    fitting = columns;
                if (size.height() <= available.height() * 3 / 5)
                    break;
            }
            if (fitting > 0 || step == 3) {
                chosenStep = step;
                chosenColumns = qMax(1, fitting);
                found = true;
            }
        }
        mFont = base;
        if (chosenStep > 0 && base.pointSizeF() > 0)
            mFont.setPointSizeF(base.pointSizeF() * (1.0 - 0.1 * chosenStep));
        const QSize size = layOut(chosenColumns).boundedTo(mArea.size());
        setGeometry(QRect(QPoint(qMax(mArea.left(), mArea.right() + 1 - margin - size.width()), qMax(mArea.top(), mArea.bottom() + 1 - margin - size.height())),
                          size));
        if (mSurface) {
            mSurface->setGeometry(rect());
            mSurface->update();
        }
    }
    QSize layOut(int columnCount)
    {
        mCells.clear();
        QFont bold = mFont;
        bold.setBold(true);
        const QFontMetrics plain(mFont);
        const QFontMetrics strong(bold);
        const int pad = plain.height() * 3 / 4;
        const int gap = strong.horizontalAdvance(QLatin1Char('M'));
        const int columnGap = 2 * gap;
        const int rowGap = qMax(2, plain.height() / 6);
        const int actionLimit = 34 * plain.averageCharWidth();
        const int titleHeight = strong.height();
        const int top = pad + titleHeight + pad / 2 + 1 + pad / 2;

        struct Row {
            QString keys;
            QString action;
            bool heading;
            int height;
            int keyWidth;
            int actionWidth;
        };
        QList<Row> rows;
        int total = 0;
        for (const auto &group : std::as_const(mGroups)) {
            if (group.rows.isEmpty())
                continue;
            rows.append({QString(), group.title, true, strong.height() + rowGap * (rows.isEmpty() ? 1 : 4), 0, strong.horizontalAdvance(group.title)});
            for (const auto &entry : group.rows) {
                const int actionHeight = plain.boundingRect(QRect(0, 0, actionLimit, 10000), Qt::TextWordWrap, entry.action).height();
                rows.append({entry.keys,
                             entry.action,
                             false,
                             qMax(strong.height(), actionHeight) + rowGap,
                             strong.horizontalAdvance(entry.keys),
                             qMin(actionLimit, plain.horizontalAdvance(entry.action) + 1)});
            }
        }
        for (const auto &row : std::as_const(rows))
            total += row.height;
        // Balanced columns in reading order; a heading never ends a column.
        const int target = (total + columnCount - 1) / columnCount;
        QList<QList<Row>> columns(1);
        int columnHeight = 0;
        for (int i = 0; i < rows.size(); ++i) {
            const bool full = columnHeight > 0 && columnHeight + rows[i].height / 2 > target;
            const bool orphan = rows[i].heading && i + 1 < rows.size() && columnHeight + rows[i].height + rows[i + 1].height > target;
            if (int(columns.size()) < columnCount && columnHeight > 0 && (full || orphan)) {
                columns.append(QList<Row>());
                columnHeight = 0;
            }
            Row row = rows[i];
            // A heading at the top of a column needs no space above it.
            if (row.heading && columnHeight == 0)
                row.height = strong.height() + rowGap;
            columns.last().append(row);
            columnHeight += row.height;
        }
        int x = pad;
        int height = 0;
        for (const auto &column : std::as_const(columns)) {
            int keyWidth = 0;
            int actionWidth = 0;
            for (const auto &row : column)
                if (!row.heading) {
                    keyWidth = qMax(keyWidth, row.keyWidth);
                    actionWidth = qMax(actionWidth, row.actionWidth);
                }
            for (const auto &row : column)
                if (row.heading)
                    actionWidth = qMax(actionWidth, row.actionWidth - keyWidth - gap);
            int y = top;
            for (const auto &row : column) {
                if (row.heading) {
                    mCells.append({QRect(x, y + row.height - rowGap - strong.height(), keyWidth + gap + actionWidth, strong.height()), row.action, true});
                } else {
                    mCells.append({QRect(x, y, keyWidth, row.height), row.keys, true});
                    mCells.append({QRect(x + keyWidth + gap, y, actionWidth, row.height),
                                   row.action,
                                   false,
                                   false,
                                   int(Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap)});
                }
                y += row.height;
            }
            height = qMax(height, y - top);
            x += keyWidth + gap + actionWidth + columnGap;
        }
        const int titleWidth = strong.horizontalAdvance(mTitle) + (mHint.isEmpty() ? 0 : columnGap + plain.horizontalAdvance(mHint));
        const int width = qMax(x - columnGap + pad, titleWidth + 2 * pad);
        mCells.prepend({QRect(pad, pad, width - 2 * pad, titleHeight), mTitle, true});
        if (!mHint.isEmpty())
            mCells.append({QRect(pad, pad, width - 2 * pad, titleHeight), mHint, false, false, int(Qt::AlignRight | Qt::AlignVCenter)});
        Cell rule;
        rule.rect = QRect(pad, pad + titleHeight + pad / 2, width - 2 * pad, 1);
        rule.rule = true;
        mCells.append(rule);
        return QSize(width, top + height + pad - rowGap);
    }
    Surface *mSurface = nullptr;
    QString mTitle;
    QString mHint;
    QList<Group> mGroups;
    QList<Cell> mCells;
    QRect mArea;
    QFont mFont;
    bool mStale = false;
    bool mRestackPending = false;
};
// Holds the wall's header inside a toolbar. It has no layout of its own: the
// toolbar sizes it from the fully collapsed header, never from the labels the
// header shows at the moment, so choosing labels from the width cannot change
// that width (no flicker at the threshold).
class HeaderHost : public QWidget
{
public:
    std::function<QSize()> hint;
    // Runs while the header is still a child: a toolbar deleted with the
    // window takes its widgets along.
    std::function<void(QWidget *)> dying;
    explicit HeaderHost(QWidget *parent)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("wallHeaderHost"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }
    ~HeaderHost() override
    {
        if (dying)
            dying(this);
    }
    QSize sizeHint() const override
    {
        return hint ? hint() : QSize();
    }
    QSize minimumSizeHint() const override
    {
        return sizeHint();
    }

protected:
    bool event(QEvent *event) override
    {
        // The toolbar makes the widgets it is given fixed; this one takes
        // the row's free room.
        if ((event->type() == QEvent::Polish || event->type() == QEvent::Show || event->type() == QEvent::ParentChange)
            && sizePolicy().horizontalPolicy() != QSizePolicy::Expanding)
            setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        return QWidget::event(event);
    }
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        for (auto child : findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            child->setGeometry(rect());
    }
};
// The toolbar entry for the header. XMLGUI plugs it; rebuilding a toolbar
// deletes its host, so the header is taken back first.
class HeaderAction : public QWidgetAction
{
public:
    std::function<void(QWidget *)> created;
    std::function<void(QWidget *)> deleting;
    std::function<QSize()> hint;
    using QWidgetAction::QWidgetAction;

protected:
    QWidget *createWidget(QWidget *parent) override
    {
        if (!qobject_cast<QToolBar *>(parent))
            return nullptr;
        auto host = new HeaderHost(parent);
        host->hint = hint;
        host->dying = deleting;
        created(host);
        return host;
    }
    void deleteWidget(QWidget *widget) override
    {
        deleting(widget);
        QWidgetAction::deleteWidget(widget);
    }
};
// Hidden by hide() or setVisible(false), not merely not shown yet.
bool explicitlyHidden(const QWidget *widget)
{
    return widget->isHidden() && widget->testAttribute(Qt::WA_WState_ExplicitShowHide);
}
// A tool button's size hint for the given style, as QToolButton::sizeHint()
// computes it, so the header can measure labels it does not show.
int toolButtonWidth(const QToolButton *button, Qt::ToolButtonStyle style, const QString &text)
{
    if (button->icon().isNull())
        style = Qt::ToolButtonTextOnly;
    QStyleOptionToolButton option;
    option.initFrom(button);
    option.subControls = QStyle::SC_ToolButton;
    option.toolButtonStyle = style;
    option.icon = button->icon();
    option.iconSize = button->iconSize();
    option.text = text;
    option.features = QStyleOptionToolButton::None;
    if (button->menu())
        option.features |= QStyleOptionToolButton::HasMenu;
    if (button->popupMode() == QToolButton::MenuButtonPopup)
        option.features |= QStyleOptionToolButton::MenuButtonPopup;
    if (button->autoRaise())
        option.state |= QStyle::State_AutoRaise;
    const QFontMetrics metrics = button->fontMetrics();
    int width = 0;
    int height = 0;
    if (style != Qt::ToolButtonTextOnly) {
        width = option.iconSize.width();
        height = option.iconSize.height();
    }
    if (style != Qt::ToolButtonIconOnly) {
        QSize textSize = metrics.size(Qt::TextShowMnemonic, text);
        textSize.rwidth() += 2 * metrics.horizontalAdvance(QLatin1Char(' '));
        if (style == Qt::ToolButtonTextBesideIcon) {
            width += 4 + textSize.width();
            height = qMax(height, textSize.height());
        } else {
            width = textSize.width();
            height = textSize.height();
        }
    }
    option.rect.setSize(QSize(width, height));
    if (button->popupMode() == QToolButton::MenuButtonPopup)
        width += button->style()->pixelMetric(QStyle::PM_MenuButtonIndicator, &option, button);
    return button->style()->sizeFromContents(QStyle::CT_ToolButton, &option, QSize(width, height), button).width();
}
}

VideoWallPage::VideoWallPage(QWidget *parent)
    : QWidget(parent)
    , mSplitter(new QSplitter(Qt::Horizontal, this))
    , mWall(new VideoWallBackground(mSplitter))
    , mGrid(new QGridLayout)
    , mHeader(new QWidget(mWall))
    , mStatus(new KSqueezedTextLabel(mWall))
    , mAddButton(new QToolButton(mWall))
    , mPauseButton(new QToolButton(mWall))
    , mClearButton(new QToolButton(mWall))
    , mMuteButton(new QToolButton(mWall))
    , mUndoButton(new QToolButton(mWall))
    , mRestoreGridButton(new QToolButton(mWall))
    , mFocusButton(new QToolButton(mWall))
    , mWallMenu(new QMenu(this))
    , mAddMenu(new QMenu(this))
    , mVacant(new WallDropTarget(mWall))
    , mNewPaneDrop(new WallDropTarget(mWall))
    , mNewPaneHint(new QLabel(mNewPaneDrop))
    , mDropHideTimer(new QTimer(this))
    , mRestoreSessionButton(new QPushButton(mVacant))
    , mVolume(new QSlider(Qt::Horizontal, mWall))
    , mNoticeTimer(new QTimer(this))
    , mSaveTimer(new QTimer(this))
    , mChromeTimer(new QTimer(this))
    , mEscapeTimer(new QTimer(this))
{
    setObjectName(QStringLiteral("videoWallPage"));
    setAcceptDrops(true);
    // KDE adds Alt accelerators to button texts on its own: "1/11&0" on a
    // playlist button, Alt+L for the first pane's Loop only. The wall has
    // its own keys.
    KAcceleratorManager::setNoAccel(mWall);
    // The header too, which spends windowed time in the main toolbar.
    KAcceleratorManager::setNoAccel(mHeader);
    mHeader->installEventFilter(this);
    // Pointer activity anywhere in the wall brings hidden controls back.
    qApp->installEventFilter(this);
    KConfigGroup config(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
    mSplitterState = config.readEntry("SplitterState", QByteArray());
    const int savedCount = qBound(0, config.readEntry("SessionCount", 0), MaxPaneCount);
    const int savedSource = config.readEntry("SessionSource", 0);
    for (int i = 0; i < savedCount; ++i) {
        KConfigGroup entry(&config, QString::number(i));
        QList<QUrl> playlist;
        for (const auto &value : entry.readEntry("Playlist", QStringList())) {
            const QUrl url(value);
            if (url.isValid() && !url.isEmpty())
                playlist.append(url);
        }
        // Walls saved before playlists had one URL and QMediaPlayer loop counts.
        if (playlist.isEmpty()) {
            const QUrl legacyUrl = entry.readEntry("Url", QUrl());
            if (legacyUrl.isValid() && !legacyUrl.isEmpty())
                playlist.append(legacyUrl);
        }
        const int legacyRepeat =
            entry.readEntry("Loops", int(QMediaPlayer::Infinite)) == QMediaPlayer::Infinite ? int(VideoPane::RepeatOne) : int(VideoPane::NoRepeat);
        const int repeatMode = qBound(int(VideoPane::NoRepeat), entry.readEntry("RepeatMode", legacyRepeat), int(VideoPane::RepeatPlaylist));
        if (!playlist.isEmpty())
            mSavedSession.append({playlist,
                                  qBound(0, entry.readEntry("CurrentIndex", 0), int(playlist.size()) - 1),
                                  entry.readEntry("Position", qint64(0)),
                                  false,
                                  repeatMode,
                                  entry.readEntry("Rate", 1.0),
                                  i,
                                  i == savedSource,
                                  entry.readEntry("Fill", false),
                                  entry.readEntry("Shuffle", false)});
    }
    mMuted = config.readEntry("Muted", false);
    mBrowserVisible = config.readEntry("BrowserVisible", true);
    mAutoHide = config.readEntry("AutoHideControls", false);
    mLoopNewVideos = config.readEntry("LoopNewVideos", true);
    mShowShortcutHelp = config.readEntry("ShowShortcutHelp", false);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(mSplitter);
    mSplitter->setChildrenCollapsible(false);
    connect(mSplitter, &QSplitter::splitterMoved, this, [this] {
        saveSplitter();
    });
    // Videos run edge to edge: the header is the only chrome around the grid.
    mWallLayout = new QVBoxLayout(mWall);
    auto wallLayout = mWallLayout;
    wallLayout->setContentsMargins(0, 0, 0, 0);
    wallLayout->setSpacing(0);
    mHeader->setObjectName(QStringLiteral("videoWallHeader"));
    auto header = new QHBoxLayout(mHeader);
    header->setContentsMargins(6, 3, 6, 3);
    auto button = [header](QToolButton *b, const QString &text, const QString &icon) {
        b->setText(text);
        b->setIcon(wallIcon(QIcon::fromTheme(icon)));
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        header->addWidget(b);
    };
    // Adding comes first; its arrow offers the playlist variants.
    mAddButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    mAddButton->setObjectName(QStringLiteral("addSelectedButton"));
    mAddButton->setMenu(mAddMenu);
    mAddButton->setPopupMode(QToolButton::MenuButtonPopup);
    header->addWidget(mAddButton);
    button(mPauseButton, i18n("Pause all"), QStringLiteral("media-playback-pause"));
    mPauseButton->setObjectName(QStringLiteral("pauseAllButton"));
    connect(mPauseButton, &QToolButton::clicked, this, &VideoWallPage::togglePauseAll);
    button(mMuteButton, i18n("Mute wall"), QStringLiteral("audio-volume-muted"));
    mMuteButton->setObjectName(QStringLiteral("wallMuteButton"));
    mMuteButton->setCheckable(true);
    mMuteButton->setChecked(mMuted);
    connect(mMuteButton, &QToolButton::toggled, this, &VideoWallPage::setMuted);
    mVolume->setRange(0, 100);
    mVolume->setValue(config.readEntry("Volume", 80));
    mVolume->setFixedWidth(90);
    mVolume->setAccessibleName(i18n("Wall volume"));
    mVolume->setToolTip(i18n("Wall volume"));
    header->addWidget(mVolume);
    connect(mVolume, &QSlider::valueChanged, this, [this](int value) {
        KConfigGroup c(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
        c.writeEntry("Volume", value);
        routeAudio();
    });
    // Status and the latest notice share the space left between the groups.
    mStatus->setObjectName(QStringLiteral("wallStatus"));
    mStatus->setMinimumWidth(0);
    mStatus->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    mStatus->setTextFormat(Qt::PlainText);
    mStatus->setWordWrap(false);
    mStatus->setTextElideMode(Qt::ElideRight);
    mStatus->setAlignment(Qt::AlignCenter);
    header->addWidget(mStatus, 1);
    button(mUndoButton, i18n("Undo"), QStringLiteral("edit-undo"));
    mUndoButton->setObjectName(QStringLiteral("wallUndoButton"));
    connect(mUndoButton, &QToolButton::clicked, this, &VideoWallPage::undo);
    button(mRestoreGridButton, i18n("Restore grid"), QStringLiteral("view-grid"));
    mRestoreGridButton->setObjectName(QStringLiteral("restoreGridButton"));
    mRestoreGridButton->setToolTip(i18n("Show all panes again (Esc)"));
    connect(mRestoreGridButton, &QToolButton::clicked, this, &VideoWallPage::restoreGrid);
    mRestoreGridButton->hide();
    button(mFocusButton, i18n("Fullscreen"), QStringLiteral("view-fullscreen"));
    mFocusButton->setObjectName(QStringLiteral("wallFullScreenButton"));
    mFocusButton->setCheckable(true);
    mFocusButton->hide();
    // Destructive scope is deliberately separated from transport.
    auto more = new QToolButton(mHeader);
    more->setObjectName(QStringLiteral("wallMenuButton"));
    more->setIcon(wallIcon({"overflow-menu", "application-menu"}));
    more->setText(i18n("More"));
    if (more->icon().isNull())
        more->setToolButtonStyle(Qt::ToolButtonTextOnly);
    more->setToolTip(i18n("Wall actions"));
    auto menu = mWallMenu;
    auto clearAction = menu->addAction(i18n("Clear wall"), this, &VideoWallPage::clear);
    mActions.insert(QStringLiteral("clearFallback"), clearAction);
    mDetailsAction = menu->addAction(i18n("Wall status and notice details"), this, [this] {
        QMessageBox::information(this, i18n("Wall details"), mStatusText + QStringLiteral("\n\n") + mNoticeText);
    });
    auto autoHideAction = menu->addAction(i18n("Hide pane controls until the mouse moves"));
    autoHideAction->setObjectName(QStringLiteral("wallAutoHideAction"));
    autoHideAction->setCheckable(true);
    autoHideAction->setChecked(mAutoHide);
    connect(autoHideAction, &QAction::toggled, this, &VideoWallPage::setAutoHideControls);
    auto loopNewAction = menu->addAction(i18n("Loop videos added as their own pane"));
    loopNewAction->setObjectName(QStringLiteral("wallLoopNewVideosAction"));
    loopNewAction->setToolTip(i18n("New single-video panes start with Loop on. Playlists still play through once."));
    loopNewAction->setCheckable(true);
    loopNewAction->setChecked(mLoopNewVideos);
    connect(loopNewAction, &QAction::toggled, this, [this](bool loop) {
        mLoopNewVideos = loop;
        KConfigGroup c(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
        c.writeEntry("LoopNewVideos", loop);
    });
    menu->setToolTipsVisible(true);
    more->setMenu(menu);
    more->setPopupMode(QToolButton::InstantPopup);
    header->addWidget(more);
    mClearButton->hide();
    mHeaderIconSize = mPauseButton->iconSize();
    wallLayout->addWidget(mHeader);
    // The main window shows the header in its toolbar row; see placeHeader().
    auto headerAction = new HeaderAction(this);
    headerAction->setObjectName(QStringLiteral("wallHeaderAction"));
    headerAction->setText(i18n("Video Wall Controls"));
    headerAction->hint = [this] {
        return QSize(headerWidth(2), mHeader->sizeHint().height() - mHeader->layout()->contentsMargins().top() - mHeader->layout()->contentsMargins().bottom());
    };
    headerAction->created = [this](QWidget *host) {
        setHeaderHost(host);
    };
    headerAction->deleting = [self = QPointer<VideoWallPage>(this)](QWidget *host) {
        if (self && host == self->mHeaderHost)
            self->setHeaderHost(nullptr);
    };
    connect(headerAction, &QAction::visibleChanged, this, &VideoWallPage::placeHeader);
    mHeaderAction = headerAction;
    mNoticeTimer->setSingleShot(true);
    connect(mNoticeTimer, &QTimer::timeout, this, [this] {
        mNoticeText.clear();
        updateStatus();
    });
    mChromeTimer->setObjectName(QStringLiteral("wallChromeTimer"));
    mChromeTimer->setSingleShot(true);
    mChromeTimer->setInterval(2500);
    connect(mChromeTimer, &QTimer::timeout, this, &VideoWallPage::hideChromeIfIdle);
    // The window in which a second Escape leaves the wall.
    mEscapeTimer->setObjectName(QStringLiteral("wallEscapeTimer"));
    mEscapeTimer->setSingleShot(true);
    mEscapeTimer->setInterval(3000);
    connect(mEscapeTimer, &QTimer::timeout, this, [this] {
        mNoticeTimer->stop();
        mNoticeText.clear();
        updateStatus();
    });
    auto vacantLayout = new QVBoxLayout(mVacant);
    auto hint = new QLabel(i18n("Drop videos here to play them as one playlist\nDrop onto a pane to add to its playlist. Add selected gives each video its own pane."), mVacant);
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    vacantLayout->addStretch();
    vacantLayout->addWidget(hint);
    mRestoreSessionButton->setText(i18n("Restore last wall (paused)"));
    connect(mRestoreSessionButton, &QPushButton::clicked, this, &VideoWallPage::restoreSession);
    vacantLayout->addWidget(mRestoreSessionButton, 0, Qt::AlignCenter);
    vacantLayout->addStretch();
    auto dropTarget = static_cast<WallDropTarget *>(mVacant);
    dropTarget->wanted = [this](const QMimeData *data) {
        return makesNewPane(data);
    };
    dropTarget->add = [this](const QList<QUrl> &urls) {
        addPlaylist(urls);
    };
    dropTarget->move = [this](const WallEntries &entries) {
        dropEntries(entries, nullptr, -1);
    };
    // With panes in every cell, this strip is where a new pane is dropped.
    // It takes its own room above the grid: nothing can be drawn over the
    // videos' native windows.
    auto strip = static_cast<WallDropTarget *>(mNewPaneDrop);
    strip->setObjectName(QStringLiteral("wallNewPaneDrop"));
    strip->framed = true;
    strip->wanted = dropTarget->wanted;
    strip->add = dropTarget->add;
    strip->move = dropTarget->move;
    auto stripLayout = new QHBoxLayout(strip);
    stripLayout->setContentsMargins(12, 12, 12, 12);
    stripLayout->setSpacing(8);
    auto plus = new PlusSign(strip);
    mNewPaneHint->setObjectName(QStringLiteral("wallNewPaneHint"));
    mNewPaneHint->setTextFormat(Qt::PlainText);
    QFont hintFont = mNewPaneHint->font();
    hintFont.setBold(true);
    if (hintFont.pointSizeF() > 0)
        hintFont.setPointSizeF(hintFont.pointSizeF() * 1.15);
    mNewPaneHint->setFont(hintFont);
    stripLayout->addStretch();
    stripLayout->addWidget(plus);
    stripLayout->addWidget(mNewPaneHint);
    stripLayout->addStretch();
    // Tall enough to hit without aiming.
    strip->setMinimumHeight(QFontMetrics(hintFont).height() * 4);
    strip->hide();
    wallLayout->addWidget(strip);
    mDropHideTimer->setSingleShot(true);
    connect(mDropHideTimer, &QTimer::timeout, this, [this] {
        setNewPaneDropVisible(false);
    });
    mGrid->setContentsMargins(0, 0, 0, 0);
    mGrid->setSpacing(0);
    wallLayout->addLayout(mGrid, 1);
    mShortcutHelp = new ShortcutHelp(mWall);
    mWall->installEventFilter(this);
    mSaveTimer->setSingleShot(true);
    mSaveTimer->setInterval(1000);
    connect(mSaveTimer, &QTimer::timeout, this, &VideoWallPage::saveSession);
    auto checkpoint = new QTimer(this);
    checkpoint->setInterval(15000);
    connect(checkpoint, &QTimer::timeout, this, [this] {
        if (mSessionActivated) {
            mSessionDirty = true;
            saveSession();
        }
    });
    checkpoint->start();
    updateLayout();
    revealChrome();
}
VideoWallPage::~VideoWallPage()
{
    // Bring the header home before its toolbar entry goes.
    auto headerAction = std::exchange(mHeaderAction, nullptr);
    placeHeader();
    delete headerAction;
    saveSplitter();
    if (mSessionActivated) {
        mSessionDirty = true;
        saveSession();
    }
}
void VideoWallPage::saveSplitter()
{
    if (!mBrowser || !mBrowserVisible)
        return;
    mSplitterState = mSplitter->saveState();
    KConfigGroup c(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
    c.writeEntry("SplitterState", mSplitterState);
}
void VideoWallPage::attachBrowser(QWidget *browser)
{
    if (mBrowser == browser && mSplitter->indexOf(browser) >= 0)
        return;
    mBrowser = browser;
    mSplitter->insertWidget(0, browser);
    browser->show();
    mSplitter->setStretchFactor(0, 0);
    mSplitter->setStretchFactor(1, 1);
    if (mSplitterState.isEmpty() || !mSplitter->restoreState(mSplitterState))
        mSplitter->setSizes({350, 850});
    browser->setVisible(mBrowserVisible);
}
void VideoWallPage::detachBrowser()
{
    saveSplitter();
    mBrowser = nullptr;
}
void VideoWallPage::setBrowserVisible(bool visible)
{
    if (!visible)
        saveSplitter();
    mBrowserVisible = visible;
    if (mBrowser) {
        mBrowser->setVisible(visible);
        if (visible && !mSplitterState.isEmpty())
            mSplitter->restoreState(mSplitterState);
    }
    KConfigGroup c(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
    c.writeEntry("BrowserVisible", visible);
    if (auto a = mActions.value(QStringLiteral("wall_hide_browser")))
        a->setChecked(!visible);
}
void VideoWallPage::setActive(bool active)
{
    mActive = active;
    updateStatus();
}
void VideoWallPage::setAddAction(QAction *action)
{
    addShortcutReference(action);
    action->setIcon(wallIcon(action->icon()));
    mAddButton->setDefaultAction(action);
    mAddMenu->insertAction(mAddMenu->actions().value(0), action);
    const auto updateHint = [this, action] {
        if (auto hint = mVacant->findChild<QLabel *>()) {
            const QString shortcut = action->shortcut().toString(QKeySequence::NativeText);
            hint->setText(shortcut.isEmpty() ? i18n("Drop videos here to play them as one playlist\nDrop onto a pane to add to its playlist. Add selected gives each video its own pane.")
                                             : i18n("Drop videos here to play them as one playlist\nDrop onto a pane to add to its playlist. %1 gives each selected video its own pane.", shortcut));
            mVacant->setAccessibleName(hint->text());
        }
    };
    connect(action, &QAction::changed, this, updateHint);
    updateHint();
}
void VideoWallPage::setAction(const QString &key, QAction *action)
{
    mActions.insert(key, action);
    addShortcutReference(action);
    if (key == QStringLiteral("wall_pause_all")) {
        disconnect(mPauseButton, nullptr, this, nullptr);
        mPauseButton->setDefaultAction(action);
        connect(action, &QAction::triggered, this, &VideoWallPage::togglePauseAll);
    } else if (key == QStringLiteral("wall_clear")) {
        if (auto fallback = mActions.take(QStringLiteral("clearFallback"))) {
            mWallMenu->removeAction(fallback);
            delete fallback;
        }
        mWallMenu->addAction(action);
        connect(action, &QAction::triggered, this, &VideoWallPage::clear);
    } else if (key == QStringLiteral("wall_mute")) {
        disconnect(mMuteButton, nullptr, this, nullptr);
        action->setCheckable(true);
        action->setChecked(mMuted);
        mMuteButton->setDefaultAction(action);
        connect(action, &QAction::toggled, this, &VideoWallPage::setMuted);
    } else if (key == QStringLiteral("wall_hide_browser")) {
        action->setCheckable(true);
        action->setChecked(!mBrowserVisible);
        mWallMenu->addAction(action);
        connect(action, &QAction::toggled, this, [this](bool hidden) {
            setBrowserVisible(!hidden);
        });
    } else if (key == QStringLiteral("wall_undo")) {
        disconnect(mUndoButton, nullptr, this, nullptr);
        action->setText(i18n("Undo"));
        action->setToolTip(i18n("Undo the last close, clear, replacement or move between panes"));
        mUndoButton->setDefaultAction(action);
        connect(action, &QAction::triggered, this, &VideoWallPage::undo);
    } else if (key == QStringLiteral("wall_restore_session")) {
        mWallMenu->addAction(action);
        connect(action, &QAction::triggered, this, &VideoWallPage::restoreSession);
    } else if (key == QStringLiteral("wall_shortcut_help")) {
        action->setCheckable(true);
        action->setChecked(mShowShortcutHelp);
        // Beside the other display switches.
        const auto entries = mWallMenu->actions();
        const auto loopNew = std::find_if(entries.cbegin(), entries.cend(), [](QAction *entry) {
            return entry->objectName() == QStringLiteral("wallLoopNewVideosAction");
        });
        mWallMenu->insertAction(loopNew != entries.cend() && loopNew + 1 != entries.cend() ? *(loopNew + 1) : nullptr, action);
        connect(action, &QAction::toggled, this, &VideoWallPage::setShortcutHelpVisible);
    }
    if (key == QStringLiteral("fullscreen")) {
        // The window's action swaps its own icon and label; mirror its state.
        connect(mFocusButton, &QToolButton::clicked, action, &QAction::trigger);
        const auto mirror = [this, action] {
            const bool fullScreen = action->isChecked();
            mFocusButton->setChecked(fullScreen);
            mFocusButton->setText(fullScreen ? i18n("Exit fullscreen") : i18n("Fullscreen"));
            mFocusButton->setIcon(wallIcon({fullScreen ? "view-restore" : "view-fullscreen"}));
            const QString keys = action->shortcut().toString(QKeySequence::NativeText);
            mFocusButton->setToolTip(fullScreen ? i18n("Leave fullscreen (Esc)")
                                         : keys.isEmpty() ? i18n("Fill the screen with the wall; controls appear when the mouse moves")
                                                          : i18n("Fill the screen with the wall; controls appear when the mouse moves (%1)", keys));
            mFocusButton->setEnabled(action->isEnabled());
            updateHeader();
        };
        connect(action, &QAction::changed, this, mirror);
        mirror();
        mFocusButton->show();
        return;
    }
    // Header and menu entries share the wall's high-contrast icons.
    action->setIcon(wallIcon(action->icon()));
    if (key == QStringLiteral("wall_focus_view") || key == QStringLiteral("wall_enlarge"))
        mWallMenu->addAction(action);
    else if (key == QStringLiteral("wall_playlist_add") || key == QStringLiteral("wall_playlist_append"))
        mAddMenu->addAction(action);
    else if (key == QStringLiteral("wall_split_folder")) {
        // Its own menu lists the pane counts, so it shows as a submenu here.
        mAddMenu->addSeparator();
        mAddMenu->addAction(action);
    }
    updateStatus();
}
VideoPane *VideoWallPage::createPane(const QUrl &url, bool playing)
{
    auto pane = new VideoPane(url, mWall, false);
    mPanes.append(pane);
    pane->setSuspended(mSuspended);
    pane->setPlaybackIntent(playing);
    connect(pane, &VideoPane::audioRequested, this, [this, pane] {
        selectAudio(pane);
    });
    connect(pane, &VideoPane::closeRequested, this, [this, pane] {
        removePane(pane);
    });
    connect(pane, &VideoPane::stateChanged, this, &VideoWallPage::updateStatus);
    connect(pane, &VideoPane::playbackIntentChanged, this, [this] {
        scheduleSessionSave();
        updateStatus();
    });
    connect(pane, &VideoPane::showInBrowserRequested, this, [this, pane] {
        Q_EMIT showInBrowserRequested(pane->url());
    });
    connect(pane, &VideoPane::contextMenuRequested, this, [this, pane](const QPoint &p) {
        showPaneMenu(pane, p);
    });
    connect(pane, &VideoPane::urlsDropped, this, [this, pane](const QList<QUrl> &urls, int position) {
        appendToPane(pane, urls, position);
    });
    connect(pane, &VideoPane::entriesDropped, this, [this, pane](const WallEntries &entries, int position) {
        dropEntries(entries, pane, position);
    });
    connect(pane, &VideoPane::moveRequested, this, [this, pane](const QList<int> &rows, int number) {
        moveToNumber(pane, rows, number);
    });
    pane->fillMoveMenu = [this, pane](QMenu *menu, const QList<int> &rows) {
        fillMoveMenu(menu, pane, rows, true);
    };
    connect(pane, &VideoPane::enlargeRequested, this, [this, pane] {
        toggleEnlargedPane(mPanes.indexOf(pane) + 1);
    });
    pane->setChromeVisible(!mChromeHidden);
    const auto playlistUpdated = [this] {
        scheduleSessionSave();
        updateStatus();
        // Membership can change without adding or closing a pane.
        Q_EMIT paneCountChanged(mPanes.size());
    };
    connect(pane, &VideoPane::playlistChanged, this, playlistUpdated);
    connect(pane, &VideoPane::currentTrackChanged, this, playlistUpdated);
    return pane;
}
void VideoWallPage::withVideos(const QList<QUrl> &urls, const std::function<void(const QList<Batch> &batches, int skipped)> &use)
{
    // Looked at once each: telling a video from a folder asks the disk.
    enum Kind {
        Video,
        Folder,
        Other,
    };
    QList<Kind> kinds;
    for (const QUrl &url : urls)
        kinds.append(WallDrag::isVideo(url) ? Video : mExpandFolders && WallDrag::isFolder(url) ? Folder : Other);
    const auto sorted = [urls, kinds, use](const QList<QList<QUrl>> &listed, const QList<int> &unreadable) {
        QList<Batch> batches;
        int skipped = 0;
        for (int i = 0; i < urls.size(); ++i) {
            if (kinds[i] == Folder)
                batches.append({listed.value(i), true, unreadable.contains(i)});
            else if (kinds[i] == Video)
                batches.append({{urls[i]}, false});
            else
                ++skipped;
        }
        use(batches, skipped);
    };
    const int folderCount = kinds.count(Folder);
    if (folderCount == 0) {
        sorted({}, {});
        return;
    }
    // It stays until the folders are read, which on a slow disk takes a while.
    const QString reading = i18np("Looking for the videos in %1 folder…", "Looking for the videos in %1 folders…", folderCount);
    notice(reading, true);
    mExpandFolders(urls, this, [this, sorted, reading](const QList<QList<QUrl>> &listed, const QList<int> &unreadable) {
        sorted(listed, unreadable);
        if (mNoticeText == reading)
            notice(QString());
        // The wall may have gone out of sight meanwhile, where nothing
        // starts playing: what was added waits like the rest.
        if (!mActive)
            pauseForHiddenMode();
    });
}
QStringList VideoWallPage::leftOut(const QList<Batch> &batches, int skipped) const
{
    int unreadable = 0, empty = 0;
    for (const Batch &batch : batches) {
        unreadable += batch.unreadable;
        empty += batch.folder && !batch.unreadable && batch.videos.isEmpty();
    }
    QStringList result;
    if (unreadable)
        result << i18np("%1 folder could not be read.", "%1 folders could not be read.", unreadable);
    if (empty)
        result << i18np("%1 folder has no videos.", "%1 folders have no videos.", empty);
    if (skipped)
        result << i18np("Skipped %1 unsupported file.", "Skipped %1 unsupported files.", skipped);
    return result;
}
void VideoWallPage::addPlaylist(const QList<QUrl> &urls)
{
    withVideos(urls, [this](const QList<Batch> &batches, int skipped) {
        QList<QUrl> videos;
        for (const Batch &batch : batches)
            videos += batch.videos;
        addPlaylistOf(videos, leftOut(batches, skipped));
    });
}
void VideoWallPage::addPlaylistOf(const QList<QUrl> &valid, const QStringList &remarks)
{
    if (valid.isEmpty()) {
        notice((QStringList{i18n("No supported videos in this selection.")} + remarks).join(QLatin1Char(' ')));
        return;
    }
    if (mPanes.size() >= MaxPaneCount) {
        notice(i18n("The wall is full. Drop onto an existing pane to append to its playlist."));
        return;
    }
    auto pane = createPane(valid.first(), false);
    pane->setPlaylist(valid);
    pane->setRepeatMode(VideoPane::NoRepeat);
    pane->setPlaybackIntent(true);
    if (!mAudioPane)
        selectAudio(pane, false);
    else
        routeAudio();
    updateLayout();
    notice((QStringList{i18np("Created a playlist with %1 video.", "Created a playlist with %1 videos.", valid.size())} + remarks).join(QLatin1Char(' ')));
    scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
}
QList<QList<QUrl>> VideoWallPage::splitIntoChunks(const QList<QUrl> &urls, int count)
{
    QList<QList<QUrl>> chunks;
    count = qMin(count, int(urls.size()));
    if (count <= 0)
        return chunks;
    // Consecutive runs keep a numbered series in order within each pane.
    const int base = urls.size() / count;
    const int larger = urls.size() % count;
    qsizetype start = 0;
    for (int i = 0; i < count; ++i) {
        const int size = base + (i < larger ? 1 : 0);
        chunks.append(urls.mid(start, size));
        start += size;
    }
    return chunks;
}
void VideoWallPage::splitIntoPanes(const QList<QUrl> &urls, int count)
{
    if (count < 1 || count > MaxPaneCount || urls.size() < count) {
        notice(i18np("Splitting needs at least %1 video.", "Splitting needs at least %1 videos.", qMax(count, 2)));
        return;
    }
    openPlaylists(splitIntoChunks(urls, count), i18np("Split %2 videos across %1 pane.", "Split %2 videos across %1 panes.", count, urls.size()));
}
void VideoWallPage::addPlaylistPanes(const QList<QList<QUrl>> &playlists)
{
    QList<QList<QUrl>> filled;
    int videos = 0;
    for (const QList<QUrl> &playlist : playlists) {
        if (playlist.isEmpty())
            continue;
        filled.append(playlist);
        videos += playlist.size();
    }
    if (filled.isEmpty()) {
        notice(i18n("No videos in these folders."));
        return;
    }
    if (filled.size() > MaxPaneCount) {
        notice(i18n("The wall holds %1 panes; choose fewer folders, or split their videos across panes.", MaxPaneCount));
        return;
    }
    openPlaylists(filled, i18np("Opened %2 videos in %1 pane.", "Opened %2 videos in %1 panes, one per folder.", filled.size(), videos));
}
void VideoWallPage::openPlaylists(const QList<QList<QUrl>> &playlists, const QString &opened)
{
    const bool replace = !splitFits(playlists.size());
    if (replace) {
        // The same snapshot Clear takes; Undo also removes the split panes.
        mMoveUndo.reset();
        mUndo.clear();
        for (auto pane : std::as_const(mPanes))
            mUndo.append(snapshot(pane));
        mUndoAudioRevision = mAudioRevision;
        const auto panes = mPanes;
        mPanes.clear();
        mAudioPane = nullptr;
        Q_EMIT audioSourceChanged(nullptr);
        for (auto pane : panes)
            discard(pane);
        // Nothing paused is left; the new wall starts playing.
        mSuspended = false;
    }
    QList<QPointer<VideoPane>> created;
    for (const auto &chunk : playlists) {
        // One player per pane; the rest of each chunk is only a queue.
        auto pane = createPane(chunk.first(), false);
        pane->setPlaylist(chunk);
        // Panes of different lengths keep playing instead of going dark one by one.
        pane->setRepeatMode(VideoPane::RepeatPlaylist);
        pane->setPlaybackIntent(true);
        created.append(pane);
    }
    if (replace)
        mUndoReplacements = created;
    if (!mAudioPane)
        selectAudio(created.first(), false);
    else
        routeAudio();
    updateLayout();
    QString message = opened;
    if (replace)
        message += QLatin1Char(' ') + i18n("Undo restores the previous wall.");
    notice(message);
    scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
}
void VideoWallPage::appendToPane(VideoPane *pane, const QList<QUrl> &urls, int position)
{
    if (!pane || !mPanes.contains(pane))
        return;
    withVideos(urls, [this, target = QPointer<VideoPane>(pane), position](const QList<Batch> &batches, int skipped) {
        // Listing folders takes a moment; the pane may be gone by then.
        if (!target || !mPanes.contains(target.data())) {
            notice(i18n("The pane closed before its videos were found; nothing was added."));
            return;
        }
        QList<QUrl> valid;
        for (const Batch &batch : batches)
            valid += batch.videos;
        const QStringList remarks = leftOut(batches, skipped);
        if (valid.isEmpty()) {
            notice((QStringList{i18n("No supported videos in this selection.")} + remarks).join(QLatin1Char(' ')));
            return;
        }
        target->insertUrls(position < 0 ? int(target->playlist().size()) : position, valid);
        notice((QStringList{i18np("Appended %1 video to pane %2.", "Appended %1 videos to pane %2.", valid.size(), mPanes.indexOf(target.data()) + 1)} + remarks)
                   .join(QLatin1Char(' ')));
        scheduleSessionSave();
    });
}
void VideoWallPage::addUrls(const QList<QUrl> &urls, const std::function<void(int panes)> &done)
{
    withVideos(urls, [this, done](const QList<Batch> &batches, int skipped) {
        const int panes = addBatches(batches, skipped);
        if (done)
            done(panes);
    });
}
int VideoWallPage::addBatches(const QList<Batch> &batches, int skipped)
{
    int added = 0, folders = 0, overflow = 0;
    bool folderLeftOut = false;
    const bool wasFull = mPanes.size() >= MaxPaneCount;
    for (const Batch &batch : batches) {
        if (batch.videos.isEmpty())
            continue;
        if (mPanes.size() >= MaxPaneCount) {
            ++overflow;
            folderLeftOut = folderLeftOut || batch.folder;
            continue;
        }
        VideoPane *pane = nullptr;
        if (batch.folder) {
            // A folder plays as one playlist, on repeat like a split.
            pane = createPane(batch.videos.first(), false);
            pane->setPlaylist(batch.videos);
            pane->setRepeatMode(VideoPane::RepeatPlaylist);
            pane->setPlaybackIntent(true);
            ++folders;
        } else {
            pane = createPane(batch.videos.first(), true);
            if (mLoopNewVideos)
                pane->setRepeatMode(VideoPane::RepeatOne);
            ++added;
        }
        if (!mAudioPane)
            selectAudio(pane, false);
    }
    if (folders)
        routeAudio();
    updateLayout();
    // What did not work out comes first: the line is short.
    QStringList result;
    if (overflow && wasFull) {
        const auto append = mActions.value(QStringLiteral("wall_playlist_append"));
        const QString keys = append ? append->shortcut().toString(QKeySequence::NativeText) : QString();
        result << (keys.isEmpty() ? i18n("The wall is full. Close a pane, or drop the videos onto a pane to add them to its playlist.")
                                  : i18n("The wall is full. Close a pane, or append the selection to the chosen pane (%1).", keys));
    } else if (overflow) {
        result << (folderLeftOut ? i18np("No room for %1 more.", "No room for %1 more.", overflow) : i18np("No room for %1 video.", "No room for %1 videos.", overflow));
    }
    result += leftOut(batches, skipped);
    if (added)
        result << i18np("Added %1 video.", "Added %1 videos.", added);
    if (folders)
        result << i18np("Added %1 folder as a playlist.", "Added %1 folders as playlists.", folders);
    if (!wasFull || !overflow)
        result << i18np("%1 space left.", "%1 spaces left.", MaxPaneCount - mPanes.size());
    notice(result.join(QLatin1Char(' ')));
    if (added || folders)
        scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
    return added + folders;
}
bool VideoWallPage::moveEntries(VideoPane *from, const QList<int> &rows, VideoPane *to, int position)
{
    if (!from || !mPanes.contains(from) || from == to || (to && !mPanes.contains(to)))
        return false;
    const QList<QUrl> playlist = from->playlist();
    QList<int> sorted;
    for (int row : rows)
        if (row >= 0 && row < playlist.size() && !sorted.contains(row))
            sorted.append(row);
    std::sort(sorted.begin(), sorted.end());
    if (sorted.isEmpty())
        return false;
    const bool emptied = sorted.size() == playlist.size();
    const int sourceNumber = int(mPanes.indexOf(from)) + 1;
    if (!to && emptied) {
        notice(i18n("These are all the videos of pane %1; it already is their pane.", sourceNumber));
        return false;
    }
    if (!to && mPanes.size() >= MaxPaneCount) {
        notice(i18n("The wall is full. Move the videos to one of its panes."));
        return false;
    }
    QList<QUrl> urls;
    for (int row : std::as_const(sorted))
        urls.append(playlist.at(row));
    // What Undo needs to take the move back.
    MoveUndo record;
    record.rows = sorted;
    record.urls = urls;
    record.audioRevision = mAudioRevision;
    if (sorted.contains(from->currentIndex())) {
        record.playedRow = from->currentIndex();
        record.playedPosition = from->player()->position();
    }
    if (emptied)
        record.closed = snapshot(from);
    const int targetBefore = to ? int(mPanes.indexOf(to)) + 1 : 0;
    // They arrive before they leave, so nothing is lost on the way.
    const bool created = !to;
    record.created = created;
    if (record.playedRow >= 0)
        record.sourceOrder = from->shuffleOrder();
    if (to) {
        const bool looping = to->repeatMode() == VideoPane::RepeatOne;
        record.position = position < 0 ? int(to->playlist().size()) : qBound(0, position, int(to->playlist().size()));
        to->insertUrls(record.position, urls);
        record.targetLooped = looping && to->repeatMode() == VideoPane::RepeatPlaylist;
    } else {
        to = createPane(urls.first(), false);
        to->setPlaylist(urls);
        to->setRepeatMode(urls.size() == 1 && mLoopNewVideos ? VideoPane::RepeatOne : VideoPane::NoRepeat);
        to->setPlaybackIntent(true);
        if (!mAudioPane)
            selectAudio(to, false);
        else
            routeAudio();
    }
    if (emptied)
        removePane(from, false);
    else
        from->removeTracks(sorted);
    // The move is what Undo takes back from now on. An older close or
    // replacement could not be undone any more without losing these videos.
    record.source = emptied ? nullptr : from;
    record.successorRow = emptied ? -1 : from->currentIndex();
    record.target = to;
    record.sourceRevision = emptied ? 0 : from->playlistRevision();
    record.targetRevision = to->playlistRevision();
    mUndo.clear();
    mUndoReplacements.clear();
    mMoveUndo = record;
    // Closing the emptied pane renumbers those after it: the pane is named
    // by the number it had when the move was asked for, and by its new one.
    const int number = int(mPanes.indexOf(to)) + 1;
    const QString message =
        created ? i18np("Moved %1 video to a new pane, pane %2.", "Moved %1 videos to a new pane, pane %2.", urls.size(), number)
        : !emptied ? i18np("Moved %1 video to pane %2.", "Moved %1 videos to pane %2.", urls.size(), number)
        : number == targetBefore
        ? i18np("Moved %1 video to pane %2; pane %3 was left empty and closed.",
                "Moved %1 videos to pane %2; pane %3 was left empty and closed.",
                urls.size(),
                number,
                sourceNumber)
        : i18np("Moved %1 video to pane %2, now pane %3; pane %4 was left empty and closed.",
                "Moved %1 videos to pane %2, now pane %3; pane %4 was left empty and closed.",
                urls.size(),
                targetBefore,
                number,
                sourceNumber);
    updateLayout();
    notice(message);
    scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
    return true;
}
bool VideoWallPage::dropEntries(const WallEntries &entries, VideoPane *to, int position)
{
    const auto source = std::find_if(mPanes.cbegin(), mPanes.cend(), [&entries](VideoPane *pane) {
        return quintptr(pane) == entries.pane;
    });
    if (source == mPanes.cend() || !entries.isValid())
        return false;
    // Row numbers taken before the playlist changed mean other videos now;
    // with the same video in it twice, comparing names would not show that.
    const QList<QUrl> playlist = (*source)->playlist();
    bool stale = (*source)->playlistRevision() != entries.revision;
    for (int i = 0; i < entries.rows.size() && !stale; ++i)
        stale = entries.rows[i] < 0 || playlist.value(entries.rows[i]) != entries.urls[i];
    if (stale) {
        notice(i18n("The playlist changed while its videos were dragged; nothing was moved."));
        return false;
    }
    return moveEntries(*source, entries.rows, to, position);
}
void VideoWallPage::moveToNumber(VideoPane *from, const QList<int> &rows, int number)
{
    if (!from || !mPanes.contains(from) || rows.isEmpty())
        return;
    if (number >= 1 && number <= mPanes.size()) {
        if (mPanes[number - 1] == from)
            notice(i18np("This video is in pane %2 already.", "These videos are in pane %2 already.", rows.size(), number));
        else
            moveEntries(from, rows, mPanes[number - 1]);
    } else if (number == 0 || (number == mPanes.size() + 1 && number <= MaxPaneCount)) {
        moveEntries(from, rows, nullptr);
    } else {
        notice(i18np("There is no pane %2; the wall has %1 pane.", "There is no pane %2; the wall has %1 panes.", mPanes.size(), number));
    }
}
void VideoWallPage::moveCurrentVideoTo(int number)
{
    if (mAudioPane)
        moveToNumber(mAudioPane, {mAudioPane->currentIndex()}, number);
}
void VideoWallPage::fillMoveMenu(QMenu *menu, VideoPane *from, const QList<int> &rows, bool playlistKeys)
{
    // A move can close the pane whose menu or playlist window this is: it
    // runs once the menu is done. By then a pane may be gone, or the
    // playlist another: the rows are those of the playlist the menu showed.
    const auto later = [this, source = QPointer<VideoPane>(from), rows, revision = from ? from->playlistRevision() : 0](const QPointer<VideoPane> &to, bool fresh) {
        QMetaObject::invokeMethod(
            this,
            [this, source, rows, revision, to, fresh] {
                if (!source || (!fresh && !to))
                    return;
                if (source->playlistRevision() != revision) {
                    notice(i18n("The playlist changed in the meantime; nothing was moved."));
                    return;
                }
                moveEntries(source, rows, to);
            },
            Qt::QueuedConnection);
    };
    // The keys that do the same, shown where a menu shows shortcuts.
    const auto withKeys = [this, from, playlistKeys](const QString &text, int number) {
        QString keys;
        if (playlistKeys) {
            keys = QKeySequence(Qt::ALT | Qt::Key(Qt::Key_0 + number)).toString(QKeySequence::NativeText);
        } else if (from == mAudioPane) {
            const QString name = QStringLiteral("wall_move_video_%1").arg(number);
            for (const auto &action : std::as_const(mShortcutActions))
                if (action && action->objectName() == name)
                    keys = action->shortcut().toString(QKeySequence::NativeText);
        }
        return keys.isEmpty() ? text : text + QLatin1Char('\t') + keys;
    };
    for (int i = 0; i < mPanes.size(); ++i) {
        VideoPane *pane = mPanes[i];
        if (pane == from)
            continue;
        const QString name = pane->url().fileName().replace(QLatin1Char('&'), QStringLiteral("&&"));
        auto action = menu->addAction(withKeys(i18nc("@action:inmenu a pane's number and the video it plays", "Pane %1 — %2", i + 1, name), i + 1));
        action->setObjectName(QStringLiteral("moveToPane%1").arg(i + 1));
        connect(action, &QAction::triggered, this, [later, target = QPointer<VideoPane>(pane)] {
            later(target, false);
        });
    }
    if (!menu->isEmpty())
        menu->addSeparator();
    auto fresh = menu->addAction(wallIcon({"list-add"}), withKeys(i18n("New pane"), int(mPanes.size()) + 1));
    fresh->setObjectName(QStringLiteral("moveToNewPane"));
    fresh->setEnabled(from && mPanes.size() < MaxPaneCount && rows.size() < from->playlist().size());
    connect(fresh, &QAction::triggered, this, [later] {
        later(nullptr, true);
    });
}
void VideoWallPage::routeAudio()
{
    for (auto pane : std::as_const(mPanes))
        pane->setAudible(false);
    const qreal fraction = mVolume->value() / 100.0;
    const qreal linear = QAudio::convertVolume(fraction, QAudio::LogarithmicVolumeScale, QAudio::LinearVolumeScale);
    for (auto pane : std::as_const(mPanes)) {
        pane->setVolume(linear);
        pane->setAudioState(pane == mAudioPane, mMuted);
    }
    updateStatus();
}
void VideoWallPage::selectAudio(VideoPane *pane, bool userChoice)
{
    if (pane && !mPanes.contains(pane))
        return;
    if (userChoice)
        ++mAudioRevision;
    mAudioPane = pane;
    routeAudio();
    Q_EMIT audioSourceChanged(mAudioPane);
    scheduleSessionSave();
}
void VideoWallPage::selectAudioNumber(int n)
{
    if (n > 0 && n <= mPanes.size())
        selectAudio(mPanes[n - 1]);
}
void VideoWallPage::pickPane(VideoPane *pane)
{
    if (!pane || !mPanes.contains(pane))
        return;
    // A hidden pane can take neither focus nor attention; the one shown
    // follows the pick, so a maximized wall flips through its panes.
    if (isEnlarged() && mEnlargedPane != pane) {
        mEnlargedPane = pane;
        updateLayout();
    }
    if (pane != mAudioPane)
        selectAudio(pane);
    pane->focusVideo();
}
void VideoWallPage::pickPaneNumber(int number)
{
    if (number < 1 || number > MaxPaneCount)
        return;
    if (number > mPanes.size()) {
        // Nothing changes; the panes keep their sound and keys.
        notice(i18np("There is no pane %2; the wall has %1 pane.", "There is no pane %2; the wall has %1 panes.", mPanes.size(), number));
        return;
    }
    pickPane(mPanes[number - 1]);
}
void VideoWallPage::pickAdjacentPane(int step)
{
    if (mPanes.isEmpty())
        return;
    QWidget *focus = QApplication::focusWidget();
    const bool inWall = focus && (focus == this || focus == mWall || mWall->isAncestorOf(focus));
    if (!inWall || step == 0) {
        pickPane(mAudioPane ? mAudioPane : mPanes.first());
        return;
    }
    // The pane holding focus is where the user is; otherwise the one heard.
    int current = int(mPanes.indexOf(mAudioPane));
    for (int i = 0; i < mPanes.size(); ++i)
        if (mPanes[i]->isAncestorOf(focus))
            current = i;
    const int count = int(mPanes.size());
    const int next = current < 0 ? (step > 0 ? 0 : count - 1) : ((current + step) % count + count) % count;
    pickPane(mPanes[next]);
}
bool VideoWallPage::isControl(const QWidget *widget) const
{
    if (!widget)
        return false;
    if (mHeader->isAncestorOf(widget) || mVacant->isAncestorOf(widget))
        return true;
    return std::any_of(mPanes.cbegin(), mPanes.cend(), [widget](VideoPane *pane) {
        for (const QString &bar : {QStringLiteral("paneTitleBar"), QStringLiteral("paneControlBar")})
            if (auto chrome = pane->findChild<QWidget *>(bar); chrome && chrome->isAncestorOf(widget))
                return true;
        return false;
    });
}
void VideoWallPage::focusAdjacentControl(bool forward)
{
    // Moving focus onto a control needs it on screen. Videos are left out:
    // reaching one would move the keyboard without the sound.
    revealChrome();
    QWidget *focus = QApplication::focusWidget();
    if (!focus)
        return;
    for (QWidget *candidate = forward ? focus->nextInFocusChain() : focus->previousInFocusChain(); candidate && candidate != focus;
         candidate = forward ? candidate->nextInFocusChain() : candidate->previousInFocusChain()) {
        if (isControl(candidate) && candidate->isVisible() && candidate->isEnabled() && (candidate->focusPolicy() & Qt::TabFocus)) {
            candidate->setFocus(forward ? Qt::TabFocusReason : Qt::BacktabFocusReason);
            return;
        }
    }
}
std::function<void()> VideoWallPage::wallKey(QObject *watched, const QKeyEvent *event)
{
    // Unanswered key events climb the parent chain; decide at the focused
    // widget only. Menus and other windows keep their keys.
    QWidget *focus = QApplication::focusWidget();
    if (!focus || watched != focus || !isVisible() || focus->window() != window() || QApplication::activePopupWidget())
        return {};
    const int key = event->key();
    const Qt::KeyboardModifiers modifiers = event->modifiers() & ~Qt::KeypadModifier;
    const bool backtab = key == Qt::Key_Backtab || (key == Qt::Key_Tab && (modifiers & Qt::ShiftModifier));
    const bool tab = key == Qt::Key_Tab || key == Qt::Key_Backtab;
    if (mBrowser && mBrowser->isAncestorOf(focus)) {
        // From the browser's file list, Tab goes back to the picked pane. Its
        // letters and digits stay type-ahead search on file names.
        if (key == Qt::Key_Tab && modifiers == Qt::NoModifier && qobject_cast<QAbstractItemView *>(focus) && !mPanes.isEmpty() && mWall->isVisible())
            return [this] {
                pickAdjacentPane(0);
            };
        return {};
    }
    if (focus != this && focus != mWall && !mWall->isAncestorOf(focus) && !inHeader(focus))
        return {};
    // Text fields type digits and letters.
    if (focus->testAttribute(Qt::WA_InputMethodEnabled))
        return {};
    if (tab && (modifiers & ~Qt::ShiftModifier) == Qt::ControlModifier)
        return [this, backtab] {
            focusAdjacentControl(!backtab);
        };
    // On a control, Tab moves on through the controls and the paging keys
    // page the sliders; a digit goes back to a pane.
    const bool onControl = isControl(focus);
    if (tab && (modifiers & ~Qt::ShiftModifier) == Qt::NoModifier) {
        if (onControl)
            return [this, backtab] {
                focusAdjacentControl(!backtab);
            };
        if (mPanes.isEmpty())
            return {};
        return [this, backtab] {
            pickAdjacentPane(backtab ? -1 : 1);
        };
    }
    if (modifiers != Qt::NoModifier)
        return {};
    if (key >= Qt::Key_1 && key < Qt::Key_1 + MaxPaneCount)
        return [this, key] {
            pickPaneNumber(key - Qt::Key_0);
        };
    if ((key == Qt::Key_PageDown || key == Qt::Key_PageUp) && !onControl && !mPanes.isEmpty())
        return [this, key] {
            pickAdjacentPane(key == Qt::Key_PageDown ? 1 : -1);
        };
    if (key == Qt::Key_B)
        return [this] {
            if (auto action = mActions.value(QStringLiteral("wall_focus_browser")))
                action->trigger();
        };
    return {};
}
void VideoWallPage::setMuted(bool muted)
{
    mMuted = muted;
    KConfigGroup c(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
    c.writeEntry("Muted", muted);
    mMuteButton->setChecked(muted);
    if (auto action = mActions.value(QStringLiteral("wall_mute"))) {
        const QSignalBlocker blocker(action);
        action->setChecked(muted);
    }
    routeAudio();
}
void VideoWallPage::pauseAll()
{
    if (mPanes.isEmpty() || mSuspended)
        return;
    mSuspended = true;
    for (auto pane : std::as_const(mPanes))
        pane->setSuspended(true);
    updateStatus();
}
void VideoWallPage::pauseForHiddenMode()
{
    if (mPanes.isEmpty())
        return;
    mSuspended = true;
    for (auto pane : std::as_const(mPanes))
        pane->setSuspended(true);
    updateStatus();
}
void VideoWallPage::setVolume(qreal linear)
{
    const qreal logarithmic = QAudio::convertVolume(qBound(qreal(0), linear, qreal(1)), QAudio::LinearVolumeScale, QAudio::LogarithmicVolumeScale);
    mVolume->setValue(qRound(logarithmic * 100));
}
void VideoWallPage::setSourcePlayback(bool playing)
{
    if (!mAudioPane)
        return;
    if (playing)
        mAudioPane->setSuspended(false);
    mAudioPane->setPlaybackIntent(playing);
}

void VideoWallPage::togglePauseAll()
{
    if (!mSuspended) {
        pauseAll();
        return;
    }
    mSuspended = false;
    for (auto pane : std::as_const(mPanes))
        pane->setSuspended(false);
    updateStatus();
}
VideoWallPage::Snapshot VideoWallPage::snapshot(VideoPane *pane) const
{
    return {pane->playlist(),
            pane->currentIndex(),
            pane->player()->position(),
            pane->playbackIntent(),
            int(pane->repeatMode()),
            pane->player()->playbackRate(),
            int(mPanes.indexOf(pane)),
            pane == mAudioPane,
            pane->property("wallFill").toBool(),
            pane->shuffle()};
}
void VideoWallPage::clear()
{
    if (mPanes.isEmpty())
        return;
    mUndoReplacements.clear();
    mMoveUndo.reset();
    mUndo.clear();
    for (auto pane : std::as_const(mPanes))
        mUndo.append(snapshot(pane));
    mUndoAudioRevision = mAudioRevision;
    const auto panes = mPanes;
    mPanes.clear();
    mAudioPane = nullptr;
    Q_EMIT audioSourceChanged(nullptr);
    for (auto pane : panes)
        discard(pane);
    updateLayout();
    notice(i18n("Wall cleared. Undo restores the videos."));
    scheduleSessionSave();
    Q_EMIT paneCountChanged(0);
}
void VideoWallPage::removePane(VideoPane *pane, bool forUndo)
{
    int index = mPanes.indexOf(pane);
    if (index < 0)
        return;
    if (forUndo) {
        mUndoReplacements.clear();
        mMoveUndo.reset();
        mUndo = {snapshot(pane)};
        mUndoAudioRevision = mAudioRevision;
    }
    bool selected = pane == mAudioPane;
    mPanes.removeAt(index);
    if (selected) {
        mAudioPane = nullptr;
        Q_EMIT audioSourceChanged(nullptr);
    }
    if (mEnlargedPane == pane)
        mEnlargedPane = nullptr;
    if (forUndo) {
        discard(pane);
    } else {
        // The drag that emptied it may have begun in its playlist window
        // and still be inside it; so may the key or the menu.
        pane->disconnect(this);
        pane->retire();
    }
    if (selected)
        selectAudio(mPanes.isEmpty() ? nullptr : mPanes[qMin(index, int(mPanes.size()) - 1)], false);
    if (!forUndo)
        return;
    updateLayout();
    notice(i18n("Pane closed. Undo restores it."));
    scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
}
bool VideoWallPage::afterRowDrag(const std::function<void()> &run)
{
    // Panes on their way out included: they are the ones waiting for it.
    const auto panes = mWall->findChildren<VideoPane *>();
    for (VideoPane *pane : panes)
        if (pane->afterRowDrag(run))
            return true;
    return false;
}
void VideoWallPage::discard(VideoPane *pane)
{
    // It may live on for a moment, and must not count as maximized then.
    if (mEnlargedPane == pane)
        mEnlargedPane = nullptr;
    // Rows being dragged out of its playlist window keep that window's list
    // on the stack until they are dropped: the pane goes after that.
    if (pane->dragsRows()) {
        pane->disconnect(this);
        pane->retire();
        return;
    }
    pane->stop();
    delete pane;
}
void VideoWallPage::relocate(const QList<std::pair<QUrl, QUrl>> &moves)
{
    if (moves.isEmpty())
        return;
    const auto where = [&moves](const QUrl &url) {
        return SortOperations::relocated(url, moves);
    };
    bool changed = false;
    for (VideoPane *pane : std::as_const(mPanes))
        changed = pane->relocate(where) || changed;
    for (QList<Snapshot> *snapshots : {&mUndo, &mSavedSession})
        for (Snapshot &snapshot : *snapshots)
            for (QUrl &entry : snapshot.playlist) {
                const QUrl moved = where(entry);
                changed = changed || moved != entry;
                entry = moved;
            }
    if (mSelectedBrowserUrl.isValid())
        mSelectedBrowserUrl = where(mSelectedBrowserUrl);
    if (changed) {
        scheduleSessionSave();
        updateStatus();
        Q_EMIT paneCountChanged(mPanes.size());
    }
}
void VideoWallPage::forget(const QList<QUrl> &urls)
{
    for (VideoPane *pane : std::as_const(mPanes))
        pane->letGo(urls, i18n("Moved to the trash or deleted in Sort mode. Retry plays it if Undo brings it back."));
}
VideoPane *VideoWallPage::reopen(const Snapshot &entry)
{
    auto pane = createPane(entry.playlist.at(entry.currentIndex), false);
    pane->setPlaylist(entry.playlist, entry.currentIndex);
    mPanes.removeOne(pane);
    mPanes.insert(qBound(0, entry.slot, int(mPanes.size())), pane);
    pane->restorePlayback(entry.position, entry.playing, entry.repeatMode == int(VideoPane::RepeatOne) ? QMediaPlayer::Infinite : 1, entry.rate);
    pane->setRepeatMode(static_cast<VideoPane::RepeatMode>(entry.repeatMode));
    pane->setShuffle(entry.shuffle);
    setFill(pane, entry.fill);
    return pane;
}
bool VideoWallPage::moveUndoStands() const
{
    if (!mMoveUndo)
        return false;
    const auto unchanged = [this](const QPointer<VideoPane> &pane, quint64 revision) {
        return pane && mPanes.contains(pane.data()) && pane->playlistRevision() == revision;
    };
    return unchanged(mMoveUndo->target, mMoveUndo->targetRevision) && (mMoveUndo->closed || unchanged(mMoveUndo->source, mMoveUndo->sourceRevision));
}
void VideoWallPage::undoMove()
{
    if (!moveUndoStands()) {
        mMoveUndo.reset();
        notice(i18n("The playlists have changed since the move; Undo can no longer take it back."));
        return;
    }
    if (mMoveUndo->closed && mPanes.size() >= MaxPaneCount) {
        notice(i18n("Undo needs a free space for the pane that the move closed. Closing a pane creates a new Undo step in its place."));
        return;
    }
    const MoveUndo move = *mMoveUndo;
    mMoveUndo.reset();
    VideoPane *target = move.target;
    VideoPane *source = move.source;
    // The sound of a pane that Undo closes goes back with its videos.
    const bool soundReturns = move.created && target == mAudioPane;
    // Back first and away second, so nothing is lost on the way.
    if (move.closed) {
        source = reopen(*move.closed);
        if (move.closed->selected && mAudioRevision == move.audioRevision)
            selectAudio(source, false);
        else
            routeAudio();
    } else {
        // How the playlist repeats is no part of the move: adding to a
        // playlist and resuming a video can both change it on the way.
        const VideoPane::RepeatMode repeat = source->repeatMode();
        // The video that was playing plays on, unless something else was
        // put on since: only while the pane is still on what followed it.
        const bool resume = move.playedRow >= 0 && source->currentIndex() == move.successorRow;
        // Lowest row first, a run of neighbours at a time: each video
        // lands on the row it had.
        for (qsizetype first = 0; first < move.rows.size();) {
            qsizetype end = first + 1;
            while (end < move.rows.size() && move.rows.at(end) == move.rows.at(end - 1) + 1)
                ++end;
            source->insertUrls(move.rows.at(first), move.urls.mid(first, end - first));
            first = end;
        }
        if (resume) {
            const qreal rate = source->player()->playbackRate();
            source->selectTrack(move.playedRow);
            source->restorePlayback(move.playedPosition, source->playbackIntent(), 1, rate);
            // With it, the shuffled round is where it was: put back at
            // random, the video could come last and end the round at once.
            source->setShuffleOrder(move.sourceOrder);
        }
        source->setRepeatMode(repeat);
    }
    if (move.created) {
        removePane(target, false);
        if (soundReturns)
            selectAudio(source, false);
    } else {
        QList<int> rows(move.urls.size());
        std::iota(rows.begin(), rows.end(), move.position);
        target->removeTracks(rows);
        // Alone again, the video loops again.
        if (move.targetLooped && target->repeatMode() == VideoPane::RepeatPlaylist)
            target->setRepeatMode(VideoPane::RepeatOne);
    }
    updateLayout();
    scheduleSessionSave();
    notice(i18np("Undo: moved %1 video back to pane %2.", "Undo: moved %1 videos back to pane %2.", move.urls.size(), mPanes.indexOf(source) + 1));
    Q_EMIT paneCountChanged(mPanes.size());
}
void VideoWallPage::undo()
{
    if (mMoveUndo) {
        undoMove();
        return;
    }
    if (mUndo.isEmpty())
        return;
    QList<VideoPane *> replacements;
    for (const auto &replacement : std::as_const(mUndoReplacements))
        if (replacement && mPanes.contains(replacement.data()))
            replacements.append(replacement.data());
    if (mPanes.size() + mUndo.size() - replacements.size() > MaxPaneCount) {
        notice(i18n("Undo needs %1 free spaces. Closing or clearing creates a new Undo snapshot.", mUndo.size()));
        return;
    }
    const auto entries = mUndo;
    mUndo.clear();
    mUndoReplacements.clear();
    VideoPane *source = nullptr;
    bool replacementWasSelected = false;
    for (auto replacement : std::as_const(replacements)) {
        if (replacement == mAudioPane) {
            replacementWasSelected = true;
            mAudioPane = nullptr;
            Q_EMIT audioSourceChanged(nullptr);
        }
        mPanes.removeOne(replacement);
        discard(replacement);
    }
    VideoPane *firstBack = nullptr;
    for (const auto &entry : entries) {
        auto pane = reopen(entry);
        if (entry.selected)
            source = pane;
        if (!firstBack)
            firstBack = pane;
    }
    // None of them had the sound, which is free now: the first one takes it.
    if (!source && replacementWasSelected)
        source = firstBack;
    if (source && (mAudioRevision == mUndoAudioRevision || replacementWasSelected))
        selectAudio(source, false);
    else
        routeAudio();
    updateLayout();
    scheduleSessionSave();
    notice(i18n("Wall restored."));
    Q_EMIT paneCountChanged(mPanes.size());
}
int VideoWallPage::paneCount() const
{
    return mPanes.size();
}
QList<QUrl> VideoWallPage::urls() const
{
    QList<QUrl> result;
    for (auto p : std::as_const(mPanes))
        result.append(p->url());
    return result;
}
void VideoWallPage::notice(const QString &text, bool lasting)
{
    mNoticeText = text;
    if (lasting)
        mNoticeTimer->stop();
    else
        mNoticeTimer->start(6000);
    updateStatus();
}
void VideoWallPage::updateStatus()
{
    // A wall that every pane has individually left is no longer paused.
    if (mSuspended && !mPanes.isEmpty() && std::none_of(mPanes.cbegin(), mPanes.cend(), [](VideoPane *pane) {
            return pane->isSuspended();
        }))
        mSuspended = false;
    QString text = i18n("%1/%2 panes", mPanes.size(), MaxPaneCount);
    if (mAudioPane)
        text += i18n(" · Source %1: %2 · %3", mPanes.indexOf(mAudioPane) + 1, mAudioPane->url().fileName(), mAudioPane->stateDescription());
    if (mMuted)
        text += i18n(" · Wall muted");
    if (mSuspended)
        text += i18n(" · Resume available");
    mStatusText = text;
    // The latest notice takes the status line for a few seconds.
    const QString shown = mNoticeText.isEmpty() ? text : mNoticeText;
    mStatus->setText(shown);
    mStatus->setToolTip(mNoticeText.isEmpty() ? text : mNoticeText + QStringLiteral("\n") + text);
    mStatus->setAccessibleName(shown);
    auto pause = mActions.value(QStringLiteral("wall_pause_all"));
    const QString label = mSuspended ? i18n("Resume wall") : i18n("Pause all");
    if (pause) {
        pause->setText(label);
        pause->setEnabled(mActive && !mPanes.isEmpty());
        pause->setIcon(wallIcon({mSuspended ? "media-playback-start" : "media-playback-pause"}));
    } else {
        mPauseButton->setText(label);
        mPauseButton->setEnabled(mActive && !mPanes.isEmpty());
    }
    const bool canUndo = mActive && (!mUndo.isEmpty() || moveUndoStands());
    mUndoButton->setEnabled(canUndo);
    if (auto a = mActions.value(QStringLiteral("wall_undo")))
        a->setEnabled(canUndo);
    if (auto a = mActions.value(QStringLiteral("wall_clear")))
        a->setEnabled(mActive && !mPanes.isEmpty());
    if (auto a = mActions.value(QStringLiteral("clearFallback")))
        a->setEnabled(mActive && !mPanes.isEmpty());
    for (const QString &key : {QStringLiteral("wall_mute"), QStringLiteral("wall_hide_browser")})
        if (auto a = mActions.value(key))
            a->setEnabled(mActive);
    if (auto a = mActions.value(QStringLiteral("wall_restore_session")))
        a->setEnabled(mActive && !mSavedSession.isEmpty());
    mMuteButton->setEnabled(mActive);
    mVolume->setEnabled(mActive);
    mRestoreSessionButton->setVisible(mPanes.isEmpty() && !mSavedSession.isEmpty());
    mRestoreSessionButton->setEnabled(mActive);
    mDetailsAction->setEnabled(mActive);
    updateHeader();
}
void VideoWallPage::updateLayout()
{
    while (auto item = mGrid->takeAt(0))
        delete item;
    const bool enlarged = isEnlarged();
    const int columns = enlarged ? 1 : (mPanes.size() <= 1 ? 1 : (mPanes.size() <= 4 ? 2 : 3));
    const bool vacant = !enlarged && (mPanes.isEmpty() || mPanes.size() == 3 || mPanes.size() == 5);
    const int cells = enlarged ? 1 : int(mPanes.size()) + (vacant ? 1 : 0);
    for (int i = 0; i < MaxPaneCount; ++i) {
        mGrid->setColumnStretch(i, i < columns ? 1 : 0);
        mGrid->setRowStretch(i, i < (cells + columns - 1) / columns ? 1 : 0);
    }
    for (int i = 0; i < mPanes.size(); ++i) {
        auto pane = mPanes[i];
        pane->setPaneNumber(i + 1);
        pane->setEnlarged(enlarged && pane == mEnlargedPane);
        if (!enlarged || pane == mEnlargedPane) {
            mGrid->addWidget(pane, enlarged ? 0 : i / columns, enlarged ? 0 : i % columns);
            pane->show();
        } else
            pane->hide();
    }
    mVacant->setVisible(vacant);
    if (vacant)
        mGrid->addWidget(mVacant, mPanes.size() / columns, mPanes.size() % columns);
    mRestoreGridButton->setVisible(enlarged);
    updateStatus();
    if (mShowShortcutHelp)
        updateShortcutHelp();
    if (mReportedEnlarged != enlarged) {
        mReportedEnlarged = enlarged;
        Q_EMIT enlargedChanged(enlarged);
    }
}
int VideoWallPage::enlargedPaneNumber() const
{
    return mEnlargedPane ? int(mPanes.indexOf(mEnlargedPane)) + 1 : 0;
}
void VideoWallPage::toggleEnlargedPane(int number)
{
    VideoPane *pane = number > 0 && number <= mPanes.size()
        ? mPanes[number - 1]
        : (number == 0 ? (mAudioPane ? mAudioPane : (mPanes.isEmpty() ? nullptr : mPanes.first())) : nullptr);
    if (!pane)
        return;
    if (mEnlargedPane == pane) {
        restoreGrid();
        return;
    }
    mEnlargedPane = pane;
    updateLayout();
    pane->focusVideo();
}
void VideoWallPage::restoreGrid()
{
    mEnlargedPane = nullptr;
    updateLayout();
}
void VideoWallPage::setFill(VideoPane *pane, bool fill)
{
    if (!pane)
        return;
    pane->setProperty("wallFill", fill);
    if (auto video = pane->findChild<QVideoWidget *>())
        video->setAspectRatioMode(fill ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio);
}
int VideoWallPage::headerWidth(int collapse) const
{
    // Measured independently of the labels shown now, so fonts, translations
    // and the user's widget theme set the points where labels go.
    int spacing = mHeader->layout()->spacing();
    if (spacing < 0)
        spacing = mHeader->style()->pixelMetric(QStyle::PM_LayoutHorizontalSpacing);
    if (spacing < 0)
        spacing = 6;
    int width = collapse > 0 ? 60 : 90; // volume
    int controls = 2; // volume and status
    for (auto button : mHeader->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (explicitlyHidden(button))
            continue;
        ++controls;
        const bool collapsible =
            button == mAddButton || button == mPauseButton || button == mMuteButton || button == mUndoButton || button == mRestoreGridButton || button == mFocusButton;
        if (!collapsible) {
            width += button->sizeHint().width();
            continue;
        }
        // Labels that swap with the state count at their longest, so pausing
        // or going fullscreen does not move the point where labels go.
        QStringList texts{button->text()};
        if (button == mPauseButton)
            texts << i18n("Pause all") << i18n("Resume wall");
        else if (button == mFocusButton)
            texts << i18n("Fullscreen") << i18n("Exit fullscreen");
        // Add selected keeps its label longest.
        const bool labelled = collapse == 0 || (collapse == 1 && button == mAddButton);
        int widest = 0;
        for (const QString &text : std::as_const(texts))
            widest = qMax(widest, toolButtonWidth(button, labelled ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly, KLocalizedString::removeAcceleratorMarker(text)));
        width += widest;
    }
    width += (controls - 1) * spacing;
    // While labels can still go, the status line keeps room for a typical
    // line; a fixed sample rather than the live text, so that notices coming
    // and going do not move the labels.
    if (collapse < 2) {
        const QString sample = i18n("%1/%2 panes", MaxPaneCount, MaxPaneCount)
            + i18n(" · Source %1: %2 · %3", MaxPaneCount, QStringLiteral("holiday-clip-01.mp4"), i18n("Playing"));
        width += mStatus->fontMetrics().horizontalAdvance(sample) + mStatus->fontMetrics().averageCharWidth();
    }
    return width;
}
void VideoWallPage::updateHeader()
{
    // Labels while they fit beside a readable status line; then icons with
    // tooltips, Add selected named longest. The width the choice is made
    // from does not depend on it (see HeaderHost), so resizing across the
    // point never flickers.
    const QMargins margins = mHeader->layout()->contentsMargins();
    const int available = mHeader->width() - margins.left() - margins.right();
    auto bar = headerInToolBar() ? qobject_cast<QToolBar *>(mHeaderHost->parentWidget()) : nullptr;
    int collapse = 2;
    if (!bar || bar->toolButtonStyle() != Qt::ToolButtonIconOnly)
        collapse = available >= headerWidth(0) ? 0 : available >= headerWidth(1) ? 1 : 2;
    mHeaderCollapse = collapse;
    for (auto button : {mPauseButton, mMuteButton, mUndoButton, mRestoreGridButton, mFocusButton})
        button->setToolButtonStyle(button->icon().isNull() ? Qt::ToolButtonTextOnly : collapse > 0 ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    // Add stays named even when the user's theme has no corresponding icon.
    mAddButton->setToolButtonStyle(collapse > 1 && !mAddButton->icon().isNull() ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    mVolume->setFixedWidth(collapse > 0 ? 60 : 90);
    // Never ask for more than the collapsed header: labels shown at one
    // width must not widen the wall or the toolbar entry they were chosen in.
    const int collapsed = headerWidth(2);
    if (mHeader->minimumWidth() != collapsed + margins.left() + margins.right())
        mHeader->setMinimumWidth(collapsed + margins.left() + margins.right());
    if (mHeaderHost && mHeaderHost->property("hintWidth").toInt() != collapsed) {
        mHeaderHost->setProperty("hintWidth", collapsed);
        mHeaderHost->updateGeometry();
    }
}
bool VideoWallPage::headerInToolBar() const
{
    return mHeaderHost && mHeader->parentWidget() == mHeaderHost;
}
bool VideoWallPage::inHeader(const QWidget *widget) const
{
    return widget && (widget == mHeader || mHeader->isAncestorOf(widget));
}
void VideoWallPage::setHeaderHost(QWidget *host)
{
    if (mHeaderHost == host)
        return;
    if (auto old = mHeaderHost ? mHeaderHost->parentWidget() : nullptr)
        disconnect(old, nullptr, this, nullptr);
    mHeaderHost = host;
    if (auto bar = host ? qobject_cast<QToolBar *>(host->parentWidget()) : nullptr) {
        connect(bar, &QToolBar::orientationChanged, this, &VideoWallPage::schedulePlaceHeader);
        connect(bar, &QToolBar::iconSizeChanged, this, &VideoWallPage::schedulePlaceHeader);
        connect(bar, &QToolBar::toolButtonStyleChanged, this, &VideoWallPage::schedulePlaceHeader);
    }
    // Without a host the header must leave before the old one is deleted.
    placeHeader();
}
void VideoWallPage::schedulePlaceHeader()
{
    if (mHeaderPlacePending)
        return;
    mHeaderPlacePending = true;
    QTimer::singleShot(0, this, &VideoWallPage::placeHeader);
}
void VideoWallPage::placeHeader()
{
    // Windowed, the header shares the row of the window's toolbar. Fullscreen
    // hides that toolbar, and the header goes back above the panes, where it
    // appears with the pointer and hides again; so does a hidden or vertical
    // toolbar, or one without the header's entry.
    mHeaderPlacePending = false;
    auto bar = mHeaderHost ? qobject_cast<QToolBar *>(mHeaderHost->parentWidget()) : nullptr;
    const bool inToolBar = bar && mHeaderAction && mHeaderAction->isVisible() && !mImmersive && !explicitlyHidden(bar) && bar->orientation() == Qt::Horizontal;
    QWidget *target = inToolBar ? mHeaderHost.data() : mWall;
    if (mHeader->parentWidget() != target) {
        // Reparenting hides a widget; keep whatever the auto-hiding chose.
        const bool shown = !explicitlyHidden(mHeader);
        if (inToolBar) {
            mWallLayout->removeWidget(mHeader);
            mHeader->setParent(target);
            mHeader->setGeometry(target->rect());
        } else {
            mHeader->setParent(mWall);
            mWallLayout->insertWidget(0, mHeader);
        }
        mHeader->setVisible(shown);
    }
    // In the toolbar row the controls look like its other buttons: flat, at
    // its icon size, without the margins of a bar of their own.
    mHeader->layout()->setContentsMargins(inToolBar ? QMargins() : QMargins(6, 3, 6, 3));
    for (auto button : mHeader->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly)) {
        button->setAutoRaise(inToolBar);
        button->setIconSize(inToolBar ? bar->iconSize() : mHeaderIconSize);
    }
    updateHeader();
    if (mShowShortcutHelp)
        placeShortcutHelp();
}
bool VideoWallPage::entriesStayPut(const QDropEvent *event) const
{
    // A drag that the widget under it refuses climbs up to this page. Rows
    // of a playlist dropped among the browser's files, or back on the pane
    // they belong to, are not a wish for a new pane.
    const WallEntries entries = WallDrag::entries(event->mimeData());
    if (!entries.isValid())
        return false;
    const QPoint position = event->position().toPoint();
    if (mBrowser && mBrowser->isVisible() && mBrowser->geometry().contains(mSplitter->mapFrom(this, position)))
        return true;
    return std::any_of(mPanes.cbegin(), mPanes.cend(), [&](VideoPane *pane) {
        return quintptr(pane) == entries.pane && pane->isVisible() && pane->rect().contains(pane->mapFrom(this, position));
    });
}
bool VideoWallPage::makesNewPane(const QMimeData *data) const
{
    if (!data || mPanes.size() >= MaxPaneCount || !WallDrag::accepts(data))
        return false;
    // The whole of a pane's playlist has a pane of its own already.
    const WallEntries entries = WallDrag::entries(data);
    return !entries.isValid() || std::none_of(mPanes.cbegin(), mPanes.cend(), [&entries](VideoPane *pane) {
        return quintptr(pane) == entries.pane && entries.rows.size() >= pane->playlist().size();
    });
}
void VideoWallPage::dragEnterEvent(QDragEnterEvent *event)
{
    if (!makesNewPane(event->mimeData()) || entriesStayPut(event) || !WallDrag::take(event))
        return;
    notice(i18n("Drop to create a playlist · %1 spaces left", MaxPaneCount - mPanes.size()));
}
void VideoWallPage::dragMoveEvent(QDragMoveEvent *event)
{
    if (!makesNewPane(event->mimeData()) || entriesStayPut(event) || !WallDrag::take(event))
        event->ignore();
}
void VideoWallPage::dropEvent(QDropEvent *event)
{
    if (!makesNewPane(event->mimeData()) || entriesStayPut(event) || !WallDrag::take(event))
        return;
    const WallEntries entries = WallDrag::entries(event->mimeData());
    if (entries.isValid())
        dropEntries(entries, nullptr, -1);
    else
        addPlaylist(event->mimeData()->urls());
}
void VideoWallPage::trackDrag(QObject *watched, QEvent *event)
{
    // Over this page, the browser included: a drag that starts among the
    // files shows the strip before the pointer reaches the wall, so nothing
    // moves under it there. Rows dragged about inside a playlist window
    // leave the wall as it is.
    const auto onPage = [this, watched] {
        auto widget = qobject_cast<QWidget *>(watched);
        return widget && (widget == this || isAncestorOf(widget));
    };
    switch (event->type()) {
    case QEvent::DragEnter:
        if (!onPage())
            break;
        if (mNewPaneDrop->isHidden()) {
            const QMimeData *data = static_cast<QDragEnterEvent *>(event)->mimeData();
            if (!WallDrag::offers(static_cast<QDragEnterEvent *>(event)))
                break;
            if (mPanes.size() >= MaxPaneCount) {
                // No strip, and no word of why, would leave the panes as the
                // only place to drop without saying so.
                const QString full = i18n("The wall is full. Drop onto an existing pane to append to its playlist.");
                if (mActive && isVisible() && mNoticeText != full)
                    notice(full);
                break;
            }
            if (!makesNewPane(data))
                break;
            const WallEntries entries = WallDrag::entries(data);
            mDraggedCount = entries.isValid() ? int(entries.rows.size()) : int(data->urls().size());
        }
        mDropHideTimer->stop();
        setNewPaneDropVisible(true);
        break;
    case QEvent::DragMove:
        if (!mNewPaneDrop->isHidden() && onPage())
            mDropHideTimer->stop();
        break;
    case QEvent::DragLeave:
        // Going from one widget to the next is a leave and an enter.
        if (!mNewPaneDrop->isHidden())
            mDropHideTimer->start(300);
        break;
    case QEvent::Drop:
        if (!mNewPaneDrop->isHidden())
            mDropHideTimer->start(0);
        break;
    default:
        break;
    }
}
void VideoWallPage::setNewPaneDropVisible(bool visible)
{
    // An empty cell of the grid already is that place, and beside a
    // maximized pane a new one would open out of sight.
    const int room = MaxPaneCount - int(mPanes.size());
    visible = visible && mActive && isVisible() && !mPanes.isEmpty() && room > 0 && mVacant->isHidden() && !isEnlarged();
    if (visible) {
        // Several videos dropped here share the one pane, unlike with Add
        // selected: the strip says so.
        const QString what =
            mDraggedCount > 1 ? i18n("Drop here for a new pane that plays all %1 as one playlist", mDraggedCount) : i18n("Drop here for a new pane");
        const QString text = i18ncp("%2 is what a drop does", "%2 · %1 space left", "%2 · %1 spaces left", room, what);
        mNewPaneHint->setText(text);
        mNewPaneDrop->setAccessibleName(text);
    }
    if (mNewPaneDrop->isHidden() == visible)
        mNewPaneDrop->setVisible(visible);
}
void VideoWallPage::showPaneMenu(VideoPane *pane, const QPoint &point)
{
    QPointer<VideoPane> target(pane);
    QMenu menu(this);
    const auto icon = [](const char *name) {
        return wallIcon({name});
    };
    // Shortcut hints name the keys of a focused pane; they are not bindings.
    const auto hint = [](const QString &text, const char *keys) {
        return text + QLatin1Char('\t') + QLatin1String(keys);
    };
    menu.addSection(i18n("Pane %1 — playback", mPanes.indexOf(pane) + 1));
    menu.addAction(icon("media-seek-backward"), hint(i18n("Restart video"), "Home"), this, [target] {
        if (target) {
            target->player()->setPosition(0);
            target->setPlaybackIntent(true);
        }
    });
    auto loop = menu.addAction(icon("media-repeat-single"), hint(i18n("Loop this video"), "L"));
    loop->setCheckable(true);
    loop->setChecked(pane->repeatMode() == VideoPane::RepeatOne);
    connect(loop, &QAction::triggered, this, [target](bool checked) {
        if (target)
            target->setRepeatMode(checked ? VideoPane::RepeatOne : VideoPane::NoRepeat);
    });
    auto speed = menu.addMenu(icon("speedometer"), i18n("Playback speed"));
    auto speedGroup = new QActionGroup(speed);
    for (qreal rate : {0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0}) {
        auto action = speed->addAction(i18n("%1×", rate));
        action->setCheckable(true);
        action->setChecked(qFuzzyCompare(pane->player()->playbackRate(), rate));
        speedGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, target, rate] {
            if (target) {
                target->player()->setPlaybackRate(rate);
                scheduleSessionSave();
            }
        });
    }
    auto fill = menu.addAction(icon("zoom-fit-best"), i18n("Fill pane (crops edges)"));
    fill->setCheckable(true);
    fill->setChecked(pane->property("wallFill").toBool());
    connect(fill, &QAction::toggled, this, [this, target](bool enabled) {
        if (target) {
            setFill(target, enabled);
            scheduleSessionSave();
        }
    });
    menu.addAction(icon(mEnlargedPane == pane ? "view-restore" : "view-fullscreen"),
                   hint(mEnlargedPane == pane ? i18n("Restore grid") : i18n("Maximize this pane"), "F"),
                   this,
                   [this, target] {
                       if (target)
                           toggleEnlargedPane(mPanes.indexOf(target) + 1);
                   });

    menu.addSection(i18np("Playlist — %1 video", "Playlist — %1 videos", pane->playlist().size()));
    menu.addAction(icon("view-media-playlist"), hint(i18n("Open playlist…"), "Q"), this, [target] {
        if (target)
            target->showPlaylist();
    });
    auto previous = menu.addAction(icon("media-skip-backward"), hint(i18n("Previous video"), "P"), this, [target] {
        if (target)
            target->previousTrack();
    });
    previous->setEnabled(pane->canGoPrevious());
    auto next = menu.addAction(icon("media-skip-forward"), hint(i18n("Next video"), "N"), this, [target] {
        if (target)
            target->nextTrack();
    });
    next->setEnabled(pane->canGoNext());
    auto repeat = menu.addAction(icon("media-playlist-repeat"), hint(i18n("Repeat the playlist"), "R"));
    repeat->setCheckable(true);
    repeat->setChecked(pane->repeatMode() == VideoPane::RepeatPlaylist);
    connect(repeat, &QAction::triggered, this, [target](bool checked) {
        if (target)
            target->setRepeatMode(checked ? VideoPane::RepeatPlaylist : VideoPane::NoRepeat);
    });
    auto shuffle = menu.addAction(icon("media-playlist-shuffle"), hint(i18n("Shuffle the playlist"), "S"));
    shuffle->setCheckable(true);
    shuffle->setChecked(pane->shuffle());
    connect(shuffle, &QAction::triggered, this, [target](bool checked) {
        if (target)
            target->setShuffle(checked);
    });
    fillMoveMenu(menu.addMenu(icon("go-jump"), i18n("Move this video to")), pane, {pane->currentIndex()}, false);
    auto replace = menu.addAction(i18n("Replace with selected browser video"));
    replace->setEnabled(mSelectedBrowserUrl.isValid() && MimeTypeUtils::urlKind(mSelectedBrowserUrl) == MimeTypeUtils::KIND_VIDEO);
    connect(replace, &QAction::triggered, this, [this, target] {
        if (!target || MimeTypeUtils::urlKind(mSelectedBrowserUrl) != MimeTypeUtils::KIND_VIDEO)
            return;
        int index = mPanes.indexOf(target);
        if (index < 0)
            return;
        // Source-change observers can update the browser selection synchronously.
        // Keep the user's chosen replacement stable throughout the operation.
        const QUrl replacementUrl = mSelectedBrowserUrl;
        auto old = snapshot(target);
        mUndoReplacements.clear();
        mMoveUndo.reset();
        mUndo = {old};
        mUndoAudioRevision = mAudioRevision;
        bool chosen = target == mAudioPane;
        const bool enlarged = mEnlargedPane == target;
        mPanes.removeAt(index);
        if (chosen) {
            mAudioPane = nullptr;
            Q_EMIT audioSourceChanged(nullptr);
        }
        discard(target.data());
        auto replacement = createPane(replacementUrl, old.playing);
        if (mLoopNewVideos)
            replacement->setRepeatMode(VideoPane::RepeatOne);
        mPanes.removeOne(replacement);
        mPanes.insert(index, replacement);
        mUndoReplacements = {replacement};
        if (enlarged)
            mEnlargedPane = replacement;
        if (chosen)
            selectAudio(replacement, false);
        else
            routeAudio();
        updateLayout();
        notice(i18n("Pane replaced. Undo restores the previous video."));
        scheduleSessionSave();
        Q_EMIT paneCountChanged(mPanes.size());
    });
    menu.addSection(pane->url().fileName());
    menu.addAction(icon("folder-open"), i18n("Show in browser"), this, [this, target] {
        if (target)
            Q_EMIT showInBrowserRequested(target->url());
    });
    menu.addAction(icon("edit-copy"), i18n("Copy location"), this, [target] {
        if (target)
            QApplication::clipboard()->setText(target->url().isLocalFile() ? target->url().toLocalFile() : target->url().toString());
    });
    menu.addAction(icon("view-preview"), i18n("Open in View (pauses wall)"), this, [this, target] {
        if (target)
            Q_EMIT openInViewRequested(target->url());
    });
    menu.addSection(i18n("Pane"));
    // Explicit moves preserve widgets, decoder state and chosen-source identity.
    for (int direction : {-1, 1}) {
        auto move = menu.addAction(direction < 0 ? i18n("Move left") : i18n("Move right"));
        int index = mPanes.indexOf(pane);
        move->setEnabled(index + direction >= 0 && index + direction < mPanes.size());
        connect(move, &QAction::triggered, this, [this, target, direction] {
            if (!target)
                return;
            int i = mPanes.indexOf(target);
            if (i < 0 || i + direction < 0 || i + direction >= mPanes.size())
                return;
            mPanes.move(i, i + direction);
            updateLayout();
            target->focusVideo();
            scheduleSessionSave();
            Q_EMIT paneCountChanged(mPanes.size());
        });
    }
    auto closeOthers = menu.addAction(i18n("Close other panes"));
    closeOthers->setEnabled(mPanes.size() > 1);
    connect(closeOthers, &QAction::triggered, this, [this, target] {
        if (!target)
            return;
        mUndoReplacements.clear();
        mMoveUndo.reset();
        mUndo.clear();
        const auto panes = mPanes;
        for (auto p : panes)
            if (p != target)
                mUndo.append(snapshot(p));
        mUndoAudioRevision = mAudioRevision;
        mPanes = {target.data()};
        if (mAudioPane != target) {
            mAudioPane = nullptr;
            Q_EMIT audioSourceChanged(nullptr);
        }
        for (auto p : panes)
            if (p != target)
                discard(p);
        if (!mAudioPane)
            selectAudio(target, false);
        updateLayout();
        scheduleSessionSave();
        notice(i18n("Other panes closed. Undo restores them."));
        Q_EMIT paneCountChanged(mPanes.size());
    });
    menu.addAction(i18n("Close pane"), this, [this, target] {
        if (target)
            removePane(target);
    });
    menu.exec(point);
}
void VideoWallPage::scheduleSessionSave()
{
    mSessionActivated = true;
    mSessionDirty = true;
    mSaveTimer->start();
}
void VideoWallPage::saveSession()
{
    if (!mSessionDirty)
        return;
    mSessionDirty = false;
    KConfigGroup config(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
    config.writeEntry("SessionCount", mPanes.size());
    config.writeEntry("SessionSource", mPanes.indexOf(mAudioPane));
    for (int i = 0; i < mPanes.size(); ++i) {
        auto entry = snapshot(mPanes[i]);
        KConfigGroup c(&config, QString::number(i));
        QStringList playlist;
        for (const auto &url : entry.playlist)
            playlist.append(url.toString(QUrl::FullyEncoded));
        c.writeEntry("Playlist", playlist);
        c.writeEntry("CurrentIndex", entry.currentIndex);
        c.writeEntry("RepeatMode", entry.repeatMode);
        // Keep the current URL readable by older builds.
        c.writeEntry("Url", entry.playlist.at(entry.currentIndex));
        c.writeEntry("Position", entry.position);
        c.writeEntry("Loops", entry.repeatMode == int(VideoPane::RepeatOne) ? int(QMediaPlayer::Infinite) : 1);
        c.writeEntry("Rate", entry.rate);
        c.writeEntry("Fill", entry.fill);
        c.writeEntry("Shuffle", entry.shuffle);
    }
    config.sync();
}
void VideoWallPage::restoreSession()
{
    if (mSavedSession.isEmpty()) {
        notice(i18n("No saved wall is available."));
        return;
    }
    if (!mPanes.isEmpty()) {
        notice(i18n("Clear the current wall before restoring a saved wall."));
        return;
    }
    mSuspended = false;
    int missing = 0;
    for (const auto &entry : mSavedSession) {
        for (const auto &url : entry.playlist)
            if (url.isLocalFile() && !QFileInfo::exists(url.toLocalFile()))
                ++missing;
        auto pane = createPane(entry.playlist.at(entry.currentIndex), false);
        pane->setPlaylist(entry.playlist, entry.currentIndex);
        pane->restorePlayback(qMax(qint64(0), entry.position), false, entry.repeatMode == int(VideoPane::RepeatOne) ? QMediaPlayer::Infinite : 1, entry.rate);
        pane->setRepeatMode(static_cast<VideoPane::RepeatMode>(entry.repeatMode));
        pane->setShuffle(entry.shuffle);
        setFill(pane, entry.fill);
        if (entry.selected)
            mAudioPane = pane;
    }
    if (!mAudioPane && !mPanes.isEmpty())
        mAudioPane = mPanes.first();
    routeAudio();
    Q_EMIT audioSourceChanged(mAudioPane);
    updateLayout();
    notice(i18n("Restored paused · %1 missing files", missing));
    scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
}
void VideoWallPage::setImmersive(bool immersive)
{
    if (mImmersive == immersive)
        return;
    mImmersive = immersive;
    revealChrome();
    placeHeader();
    // Plain keys (Space, arrows, L, R, S, F) act on the chosen pane at once.
    if (immersive && mAudioPane && mAudioPane->isVisible())
        mAudioPane->focusVideo();
}
void VideoWallPage::setAutoHideControls(bool autoHide)
{
    if (mAutoHide == autoHide)
        return;
    mAutoHide = autoHide;
    KConfigGroup c(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
    c.writeEntry("AutoHideControls", autoHide);
    if (auto action = mWallMenu->findChild<QAction *>(QStringLiteral("wallAutoHideAction")))
        action->setChecked(autoHide);
    revealChrome();
}
void VideoWallPage::addShortcutReference(QAction *action)
{
    if (!action || mShortcutActions.contains(action))
        return;
    mShortcutActions.append(action);
    // Shortcuts edited in Configure Keyboard Shortcuts arrive as changes.
    connect(action, &QAction::changed, this, &VideoWallPage::scheduleShortcutHelpUpdate);
    scheduleShortcutHelpUpdate();
}
void VideoWallPage::setShortcutHelpVisible(bool visible)
{
    if (auto action = mActions.value(QStringLiteral("wall_shortcut_help")))
        action->setChecked(visible);
    if (mShowShortcutHelp == visible)
        return;
    mShowShortcutHelp = visible;
    KConfigGroup c(KSharedConfig::openConfig(), QStringLiteral("VideoWall"));
    c.writeEntry("ShowShortcutHelp", visible);
    // Deliberately not revealChrome(): the reference is no pointer activity.
    updateShortcutHelp();
}
void VideoWallPage::scheduleShortcutHelpUpdate()
{
    // Status updates touch action icons often; rebuild once per event loop
    // turn, and only while the reference is up.
    if (!mShowShortcutHelp || mShortcutHelpPending)
        return;
    mShortcutHelpPending = true;
    QTimer::singleShot(0, this, [this] {
        mShortcutHelpPending = false;
        updateShortcutHelp();
    });
}
void VideoWallPage::updateShortcutHelp()
{
    auto help = static_cast<ShortcutHelp *>(mShortcutHelp);
    if (!mShowShortcutHelp) {
        help->hide();
        return;
    }
    const auto keysOf = [](const QAction *action) {
        QStringList keys;
        for (const auto &shortcut : action->shortcuts())
            if (!shortcut.isEmpty())
                keys.append(shortcut.toString(QKeySequence::NativeText));
        return keys.join(QStringLiteral(" / "));
    };
    const auto textOf = [](const QAction *action) {
        return KLocalizedString::removeAcceleratorMarker(action->text());
    };
    QList<VideoPane::KeyReference> wall;
    QList<QAction *> actions;
    for (const auto &action : std::as_const(mShortcutActions))
        if (action && !keysOf(action).isEmpty())
            actions.append(action);
    // A numbered series such as "Choose sound from pane 1" … "6" on Alt+1 …
    // Alt+6 takes one line while its keys still count up with the numbers.
    static const QRegularExpression numbered(QStringLiteral("^(.*_)(\\d+)$"));
    for (int i = 0; i < actions.size(); ++i) {
        const auto action = actions[i];
        int last = i;
        const auto match = numbered.match(action->objectName());
        const int first = match.captured(2).toInt();
        const QString firstText = textOf(action);
        if (match.hasMatch() && action->shortcuts().size() == 1 && action->shortcut().count() == 1 && firstText.endsWith(QString::number(first))) {
            const auto modifiers = action->shortcut()[0].keyboardModifiers();
            const auto isStep = [&](const QAction *candidate, int number) {
                return candidate->objectName() == match.captured(1) + QString::number(number) && candidate->shortcuts().size() == 1
                    && candidate->shortcut().count() == 1 && candidate->shortcut()[0] == QKeyCombination(modifiers, Qt::Key(Qt::Key_0 + number))
                    && textOf(candidate) == firstText.chopped(QString::number(first).size()) + QString::number(number);
            };
            if (first >= 0 && first <= 9 && isStep(action, first))
                while (last + 1 < actions.size() && first + last + 1 - i <= 9 && isStep(actions[last + 1], first + last + 1 - i))
                    ++last;
        }
        if (last > i + 1) {
            wall.append({i18nc("@info range of shortcuts", "%1 … %2", keysOf(action), keysOf(actions[last])),
                         firstText.chopped(QString::number(first).size()) + i18nc("@info range of numbers", "%1–%2", first, first + last - i)});
            i = last;
        } else {
            wall.append({keysOf(action), textOf(action)});
        }
    }
    QString hint;
    if (auto toggle = mActions.value(QStringLiteral("wall_shortcut_help")); toggle && !keysOf(toggle).isEmpty())
        hint = i18n("%1 hides this", keysOf(toggle));
    // The keys wallKey() answers, fixed like the pane keys.
    const auto native = [](QKeyCombination key) {
        return QKeySequence(key).toString(QKeySequence::NativeText);
    };
    const QString slash = QStringLiteral(" / ");
    const QList<VideoPane::KeyReference> pick{
        {i18nc("@info range of shortcuts", "%1 … %2", native(Qt::Key_1), native(Qt::Key(Qt::Key_1 + MaxPaneCount - 1))), i18n("Pick that pane: its keys and its sound")},
        {native(Qt::Key_Tab) + slash + native(Qt::Key_PageDown), i18n("Next pane")},
        {native(Qt::SHIFT | Qt::Key_Tab) + slash + native(Qt::Key_PageUp), i18n("Previous pane")},
        {native(Qt::Key_B), i18n("Go to the browser (Tab comes back)")},
        {native(Qt::CTRL | Qt::Key_Tab), i18n("Show the controls and move onto them")},
    };
    help->setContent(i18n("Keyboard shortcuts"),
                     hint,
                     {{i18n("Pick a pane"), pick},
                      {i18n("Focused pane"), VideoPane::keyReference()},
                      {i18nc("@title shortcuts that act on the whole wall", "Wall"), wall}});
    placeShortcutHelp();
    // Also after a layout change: new panes are new child widgets on top.
    help->present();
}
void VideoWallPage::placeShortcutHelp()
{
    // Below the header while it is part of the wall; in the toolbar row it
    // takes nothing from the wall's corner.
    QRect area = mWall->rect();
    if (mHeader->parentWidget() == mWall && !explicitlyHidden(mHeader))
        area.setTop(mHeader->geometry().bottom() + 1);
    static_cast<ShortcutHelp *>(mShortcutHelp)->place(area);
}
void VideoWallPage::revealChrome()
{
    if (mChromeHidden) {
        mChromeHidden = false;
        mHeader->show();
        for (auto pane : std::as_const(mPanes))
            pane->setChromeVisible(true);
        mWall->unsetCursor();
    }
    mLastActivity.restart();
    if (autoHide())
        mChromeTimer->start();
    else
        mChromeTimer->stop();
}
void VideoWallPage::hideChromeIfIdle()
{
    if (!autoHide() || mChromeHidden)
        return;
    // An empty wall has nothing to watch; keep its controls within reach.
    if (mPanes.isEmpty())
        return;
    // A pointer resting on the controls earns them a longer stay, not a
    // permanent one: revealing them can slide a bar under a still pointer.
    bool hovered = mHeader->underMouse();
    for (auto pane : std::as_const(mPanes))
        hovered = hovered || (pane->isVisible() && pane->chromeBusy());
    const bool busy = (hovered && mLastActivity.elapsed() < 3 * mChromeTimer->interval()) || QApplication::activePopupWidget()
        || QApplication::mouseButtons() != Qt::NoButton || mVolume->isSliderDown();
    if (busy) {
        mChromeTimer->start();
        return;
    }
    mChromeHidden = true;
    for (auto pane : std::as_const(mPanes))
        pane->setChromeVisible(false);
    if (mImmersive) {
        mHeader->hide();
        mWall->setCursor(Qt::BlankCursor);
    }
}
bool VideoWallPage::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == mHeader && event->type() == QEvent::Resize)
        updateHeader();
    if (mShowShortcutHelp
        && ((watched == mWall && event->type() == QEvent::Resize)
            || (watched == mHeader && (event->type() == QEvent::Show || event->type() == QEvent::Hide || event->type() == QEvent::Move
                                        || event->type() == QEvent::Resize))))
        placeShortcutHelp();
    // Showing or hiding the toolbar moves the header in or out of it.
    if (mHeaderHost && watched == mHeaderHost->parentWidget() && (event->type() == QEvent::Show || event->type() == QEvent::Hide))
        schedulePlaceHeader();
    // A pane's video window, created after the reference's, covers it.
    if (event->type() == QEvent::PlatformSurface
        && static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated) {
        if (auto created = qobject_cast<QWindow *>(watched); created && created->parent() && window()->windowHandle()) {
            QWindow *root = created;
            while (root->parent())
                root = root->parent();
            if (root == window()->windowHandle())
                static_cast<ShortcutHelp *>(mShortcutHelp)->surfaceCreated(created);
        }
    }
    if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove || event->type() == QEvent::DragLeave || event->type() == QEvent::Drop)
        trackDrag(watched, event);
    if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
        // Picking a pane comes ahead of any single-key shortcut of the
        // window, and brings no hidden control back.
        if (const auto run = wallKey(watched, static_cast<QKeyEvent *>(event))) {
            if (event->type() == QEvent::KeyPress)
                run();
            event->accept();
            return true;
        }
    }
    switch (event->type()) {
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::Wheel: {
        const QPoint pointer = static_cast<QSinglePointEvent *>(event)->globalPosition().toPoint();
        // Layout changes under a resting pointer, such as a key maximizing a
        // pane, are not user activity. Know where it rests before anything hides.
        const bool moved = event->type() != QEvent::MouseMove || pointer != mLastPointer;
        mLastPointer = pointer;
        // No pointer event arrives during a drag: one that does says a drag
        // ended without telling.
        if (!mNewPaneDrop->isHidden() && !mDropHideTimer->isActive())
            mDropHideTimer->start(0);
        if (!moved || !autoHide() || !isVisible())
            break;
        if (QRect(mWall->mapToGlobal(QPoint(0, 0)), mWall->size()).contains(pointer)) {
            revealChrome();
        }
        break;
    }
    case QEvent::KeyPress: {
        // Keys act on the videos without bringing hidden controls back; only
        // the pointer does. Tab on a control moves focus between controls,
        // so it shows them first, and keys typed into a shown control keep
        // it up.
        QWidget *focus = QApplication::focusWidget();
        if (!autoHide() || !isVisible() || !focus || (!mWall->isAncestorOf(focus) && !inHeader(focus)))
            break;
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Tab || key == Qt::Key_Backtab)
            revealChrome();
        else if (!mChromeHidden
                 && (mHeader->isAncestorOf(focus) || std::any_of(mPanes.cbegin(), mPanes.cend(), [](VideoPane *pane) {
                         return pane->chromeHasFocus();
                     })))
            revealChrome();
        break;
    }
    case QEvent::ShortcutOverride: {
        // Escape first leaves fullscreen, then a maximized pane; only then
        // does it reach the window's own shortcut.
        const auto key = static_cast<QKeyEvent *>(event);
        auto widget = qobject_cast<QWidget *>(watched);
        if (key->key() != Qt::Key_Escape || key->modifiers() != Qt::NoModifier || !widget || !isVisible() || widget->window() != window()
            || QApplication::activePopupWidget())
            break;
        if (mImmersive) {
            QMetaObject::invokeMethod(this, &VideoWallPage::exitFullScreenRequested, Qt::QueuedConnection);
            event->accept();
            return true;
        }
        if (isEnlarged() && (isAncestorOf(widget) || inHeader(widget))) {
            QMetaObject::invokeMethod(this, &VideoWallPage::restoreGrid, Qt::QueuedConnection);
            event->accept();
            return true;
        }
        // Leaving the wall pauses it, so one stray Escape only asks.
        // An unaccepted override climbs the parent chain; decide once, at the
        // focused widget, and let the rest of that climb pass.
        if (!mActive || (QApplication::focusWidget() && widget != QApplication::focusWidget()))
            break;
        if (mEscapeTimer->isActive() && !key->isAutoRepeat()) {
            mEscapeTimer->stop();
            mNoticeText.clear();
            break;
        }
        if (!key->isAutoRepeat()) {
            notice(i18n("Press Esc again to return to browsing"));
            mEscapeTimer->start();
        }
        event->accept();
        return true;
    }
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}
void VideoWallPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateStatus();
    updateHeader();
}
}
#include "moc_videowallpage.cpp"
