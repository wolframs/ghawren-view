/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "videopane.h"
#include "sortoperations.h"
#include <KLocalizedString>
#include <KSqueezedTextLabel>
#include <QApplication>
#include <QAudioOutput>
#include <QCloseEvent>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDataStream>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QIconEngine>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QMenu>
#include <QMimeData>
#include <QMimeDatabase>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <QWheelEvent>
#include <algorithm>
#include <functional>
#include <memory>
#include <numeric>
#include <lib/mimetypeutils.h>
namespace Gwenview
{
namespace
{
class PlaylistDialog : public QDialog
{
public:
    explicit PlaylistDialog(QWidget *parent)
        : QDialog(parent, Qt::Tool)
    {
    }
    // The search field that the Find key focuses.
    QPointer<QWidget> findTarget;
    // Alt, or Ctrl+Alt, and a digit move the selected videos to that pane
    // wherever the keyboard is in this window; true for such a key.
    std::function<bool(QKeyEvent *)> moveKey;
    // True when the window cannot go yet and has arranged to close later:
    // a drag out of its list is still inside that list.
    std::function<bool()> deferClose;
    // Watches the search field, which would type the digit.
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::KeyPress && moveKey && moveKey(static_cast<QKeyEvent *>(event)))
            return true;
        return QDialog::eventFilter(watched, event);
    }
    void done(int result) override
    {
        if (deferClose && deferClose())
            hide();
        else
            QDialog::done(result);
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        if (deferClose && deferClose()) {
            hide();
            event->ignore();
            return;
        }
        QDialog::closeEvent(event);
    }
    // The keys no child wanted: a button has the keyboard, say.
    void keyPressEvent(QKeyEvent *event) override
    {
        if (moveKey && moveKey(event))
            event->accept();
        else
            QDialog::keyPressEvent(event);
    }
    bool event(QEvent *event) override
    {
        // A tool window shares its parent's shortcuts. Plain keys typed here,
        // Escape and Delete above all, must never reach the main window's
        // Browse or file-deletion actions. Find is this window's own search,
        // not the browser's Find filename command on the same key.
        if (event->type() == QEvent::ShortcutOverride) {
            const auto key = static_cast<QKeyEvent *>(event);
            // So is Ctrl+Alt+digit, which moves the selected videos to that
            // pane; on the wall it would move the playing one.
            const bool moveKey = (key->modifiers() & ~Qt::KeypadModifier) == (Qt::ControlModifier | Qt::AltModifier) && key->key() >= Qt::Key_1
                && key->key() <= Qt::Key_9;
            if (!(key->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)) || key->matches(QKeySequence::Find) || moveKey) {
                event->accept();
                return true;
            }
        }
        if (event->type() == QEvent::KeyPress && findTarget && static_cast<QKeyEvent *>(event)->matches(QKeySequence::Find)) {
            findTarget->setFocus(Qt::ShortcutFocusReason);
            return true;
        }
        return QDialog::event(event);
    }
};
QString timestamp(qint64 milliseconds)
{
    const qint64 seconds = qMax<qint64>(0, milliseconds) / 1000;
    const QString minutes = QString::number((seconds / 60) % 60).rightJustified(2, QLatin1Char('0'));
    const QString remainder = QString::number(seconds % 60).rightJustified(2, QLatin1Char('0'));
    if (seconds >= 3600)
        return QStringLiteral("%1:%2:%3").arg(seconds / 3600).arg(minutes, remainder);
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(remainder);
}
class PlaylistList : public QListWidget
{
public:
    // Called after the user dragged rows to new positions.
    std::function<void()> reordered;
    // Called with the insertion row for videos dropped from elsewhere.
    std::function<void(int, const QList<QUrl> &)> urlsDropped;
    // The same for entries dragged over from another pane's playlist.
    std::function<void(const WallEntries &, int)> entriesDropped;
    // Adds to a drag of these rows what another pane needs to take them.
    std::function<void(QMimeData *, const QList<int> &)> describeRows;
    // Rows change places only while the whole list shows.
    std::function<bool()> canReorder;
    // True while a drag that began in this list is under way, and what to
    // do once it has returned.
    bool dragging = false;
    std::function<void()> afterDrag;
    // Playlist keys take precedence over the view's type-ahead search.
    std::function<bool(QKeyEvent *)> keyHandler;
    explicit PlaylistList(QWidget *parent)
        : QListWidget(parent)
    {
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (keyHandler && keyHandler(event))
            event->accept();
        else
            QListWidget::keyPressEvent(event);
    }
    QMimeData *mimeData(const QList<QListWidgetItem *> &items) const override
    {
        QMimeData *data = QListWidget::mimeData(items);
        QList<int> rows;
        for (const QListWidgetItem *item : items)
            rows.append(item->data(Qt::UserRole).toInt());
        std::sort(rows.begin(), rows.end());
        if (data && describeRows && !rows.isEmpty())
            describeRows(data, rows);
        return data;
    }
    void startDrag(Qt::DropActions actions) override
    {
        // Moving is all a row can do, here or over to another pane.
        dragging = true;
        QListWidget::startDrag(actions | Qt::MoveAction);
        dragging = false;
        if (const auto run = std::exchange(afterDrag, {}))
            run();
    }
    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (event->source() == this)
            QListWidget::dragEnterEvent(event);
        else if (!WallDrag::take(event))
            event->ignore();
    }
    void dragMoveEvent(QDragMoveEvent *event) override
    {
        if (event->source() == this) {
            if (canReorder && !canReorder())
                event->ignore();
            else
                QListWidget::dragMoveEvent(event);
        } else if (!WallDrag::take(event))
            event->ignore();
    }
    void dropEvent(QDropEvent *event) override
    {
        if (event->source() == this) {
            if (canReorder && !canReorder()) {
                event->ignore();
                return;
            }
            QListWidget::dropEvent(event);
            // Report outside the view's own drag-and-drop bookkeeping.
            if (reordered)
                QTimer::singleShot(0, this, reordered);
            return;
        }
        if (!WallDrag::accepts(event->mimeData())) {
            event->ignore();
            return;
        }
        int position = count();
        if (auto item = itemAt(event->position().toPoint())) {
            const QRect area = visualItemRect(item);
            position = item->data(Qt::UserRole).toInt() + (event->position().y() > area.center().y() ? 1 : 0);
        }
        const WallEntries entries = WallDrag::entries(event->mimeData());
        if ((entries.isValid() ? !entriesDropped : !urlsDropped) || !WallDrag::take(event)) {
            event->ignore();
            return;
        }
        if (entries.isValid())
            entriesDropped(entries, position);
        else
            urlsDropped(position, event->mimeData()->urls());
    }
};
class TintedIconEngine : public QIconEngine
{
public:
    explicit TintedIconEngine(const QIcon &base)
        : mBase(base)
    {
    }
    void paint(QPainter *painter, const QRect &rect, QIcon::Mode mode, QIcon::State) override
    {
        painter->drawPixmap(rect, render(rect.size(), painter->device()->devicePixelRatioF(), mode));
    }
    QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State) override
    {
        return render(size, 1, mode);
    }
    QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State, qreal scale) override
    {
        return render(size, scale, mode);
    }
    QSize actualSize(const QSize &size, QIcon::Mode, QIcon::State) override
    {
        return mBase.actualSize(size);
    }
    bool isNull() override
    {
        return mBase.isNull();
    }
    QIconEngine *clone() const override
    {
        return new TintedIconEngine(mBase);
    }

private:
    QPixmap render(const QSize &size, qreal scale, QIcon::Mode mode) const
    {
        const QPixmap source = mBase.pixmap(size, scale, QIcon::Normal, QIcon::Off);
        if (source.isNull())
            return source;
        QImage image = source.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
        // Read the palette at paint time: fullscreen swaps the colour scheme.
        QColor colour = QApplication::palette().color(mode == QIcon::Selected ? QPalette::HighlightedText : QPalette::WindowText);
        colour.setAlphaF(mode == QIcon::Disabled ? 0.35 : 1.0);
        QPainter painter(&image);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(image.rect(), colour);
        painter.end();
        QPixmap result = QPixmap::fromImage(image);
        result.setDevicePixelRatio(source.devicePixelRatio());
        return result;
    }
    QIcon mBase;
};
QIcon themeIcon(std::initializer_list<const char *> names)
{
    return wallIcon(names);
}
// Icon-only when the theme supplies one, a short label otherwise.
void setButtonIcon(QToolButton *button, std::initializer_list<const char *> names, const QString &fallbackText)
{
    const QIcon icon = themeIcon(names);
    button->setIcon(icon);
    button->setText(fallbackText);
    button->setToolButtonStyle(icon.isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
}
}
QIcon wallIcon(const QIcon &icon)
{
    return icon.isNull() ? icon : QIcon(new TintedIconEngine(icon));
}
QIcon wallIcon(std::initializer_list<const char *> names)
{
    for (const char *name : names) {
        const QIcon icon = QIcon::fromTheme(QLatin1String(name));
        if (!icon.isNull())
            return wallIcon(icon);
    }
    return {};
}
namespace WallDrag
{
static const QString EntriesMimeType = QStringLiteral("application/x-ghawren-wall-entries");
bool isVideo(const QUrl &url)
{
    if (MimeTypeUtils::urlKind(url) == MimeTypeUtils::KIND_VIDEO)
        return true;
    // Extensionless HTTP media cannot be classified reliably before loading.
    // Let the media backend report an error instead of guessing from the URL.
    if (url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http"))
        return false;
    const auto extensionType = QMimeDatabase().mimeTypeForFile(url.path(), QMimeDatabase::MatchExtension);
    return extensionType.isDefault() || extensionType.name().startsWith(QLatin1String("video/"));
}
bool isFolder(const QUrl &url)
{
    return url.isLocalFile() && MimeTypeUtils::urlKind(url) == MimeTypeUtils::KIND_DIR;
}
bool accepts(const QMimeData *data)
{
    if (data->hasFormat(EntriesMimeType))
        return entries(data).isValid();
    const QList<QUrl> urls = data->urls();
    return std::any_of(urls.cbegin(), urls.cend(), [](const QUrl &url) {
        return isVideo(url) || isFolder(url);
    });
}
void setEntries(QMimeData *data, const VideoPane *pane, const QList<int> &rows)
{
    const QList<QUrl> playlist = pane->playlist();
    QList<QUrl> urls;
    for (int row : rows)
        urls.append(playlist.value(row));
    QByteArray encoded;
    QDataStream stream(&encoded, QIODevice::WriteOnly);
    stream << quint64(quintptr(pane)) << quint64(pane->playlistRevision()) << rows << urls;
    data->setData(EntriesMimeType, encoded);
}
WallEntries entries(const QMimeData *data)
{
    WallEntries result;
    if (!data->hasFormat(EntriesMimeType))
        return result;
    QDataStream stream(data->data(EntriesMimeType));
    quint64 pane = 0;
    stream >> pane >> result.revision >> result.rows >> result.urls;
    if (stream.status() == QDataStream::Ok)
        result.pane = quintptr(pane);
    return result;
}
bool offers(const QDropEvent *event)
{
    const QMimeData *data = event->mimeData();
    return data && accepts(data) && (data->hasFormat(EntriesMimeType) || (event->possibleActions() & (Qt::CopyAction | Qt::LinkAction)));
}
bool take(QDropEvent *event)
{
    if (!offers(event))
        return false;
    if (event->mimeData()->hasFormat(EntriesMimeType)) {
        event->acceptProposedAction();
        return true;
    }
    event->setDropAction(event->possibleActions() & Qt::CopyAction ? Qt::CopyAction : Qt::LinkAction);
    event->accept();
    return true;
}
}
VideoPane::VideoPane(const QUrl &url, QWidget *parent, bool initialPlaying)
    : QFrame(parent)
    , mUrl(url)
    , mPlaylist{url}
    , mPlayer(new QMediaPlayer(this))
    , mAudio(new QAudioOutput(this))
    , mVideo(new QVideoWidget(this))
    , mPlayButton(new QToolButton(this))
    , mPreviousButton(new QToolButton(this))
    , mNextButton(new QToolButton(this))
    , mPlaylistButton(new QToolButton(this))
    , mAudioButton(new QToolButton(this))
    , mCloseButton(new QToolButton(this))
    , mLoopButton(new QToolButton(this))
    , mRepeatButton(new QToolButton(this))
    , mShuffleButton(new QToolButton(this))
    , mEnlargeButton(new QToolButton(this))
    , mMenuButton(new QToolButton(this))
    , mTitleBar(new QWidget(this))
    , mControlBar(new QWidget(this))
    , mSeekSlider(new QSlider(Qt::Horizontal, this))
    , mTime(new QLabel(this))
    , mError(new QLabel(this))
    , mTitle(new QLabel(this))
    , mNumber(new QLabel(this))
    , mSurface(new QStackedWidget(this))
    , mSeekTimer(new QTimer(this))
    , mIntent(initialPlaying)
{
    setObjectName(QStringLiteral("videoPane"));
    setAcceptDrops(true);
    setProperty("audible", false);
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *before, QWidget *after) {
        if ((before && isAncestorOf(before)) || (after && isAncestorOf(after)))
            update();
    });
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(220, 150);
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QWidget::customContextMenuRequested, this, [this](QPoint p) {
        Q_EMIT contextMenuRequested(mapToGlobal(p));
    });
    // The painted border is the only space between neighbouring videos.
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(2, 2, 2, 2);
    layout->setSpacing(0);
    for (auto button :
         {mPlayButton, mPreviousButton, mNextButton, mPlaylistButton, mAudioButton, mCloseButton, mLoopButton, mRepeatButton, mShuffleButton, mEnlargeButton, mMenuButton}) {
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::TabFocus);
    }

    mTitleBar->setObjectName(QStringLiteral("paneTitleBar"));
    auto header = new QHBoxLayout(mTitleBar);
    header->setContentsMargins(6, 0, 0, 0);
    header->setSpacing(1);
    auto numberFont = mNumber->font();
    numberFont.setBold(true);
    mNumber->setFont(numberFont);
    mTitle->setTextFormat(Qt::PlainText);
    mTitle->setMinimumWidth(0);
    mTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    header->addWidget(mNumber);
    header->addSpacing(5);
    header->addWidget(mTitle, 1);
    mAudioButton->setObjectName(QStringLiteral("listenButton"));
    mAudioButton->setCheckable(true);
    mAudioButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    connect(mAudioButton, &QToolButton::clicked, this, &VideoPane::audioRequested);
    header->addWidget(mAudioButton);
    mEnlargeButton->setObjectName(QStringLiteral("enlargeButton"));
    connect(mEnlargeButton, &QToolButton::clicked, this, &VideoPane::enlargeRequested);
    header->addWidget(mEnlargeButton);
    mMenuButton->setObjectName(QStringLiteral("paneMenuButton"));
    setButtonIcon(mMenuButton, {"overflow-menu", "application-menu", "open-menu-symbolic"}, i18nc("@action:button short label for a pane's menu", "Menu"));
    connect(mMenuButton, &QToolButton::clicked, this, [this] {
        Q_EMIT contextMenuRequested(mMenuButton->mapToGlobal(QPoint(0, mMenuButton->height())));
    });
    header->addWidget(mMenuButton);
    mCloseButton->setObjectName(QStringLiteral("closePaneButton"));
    setButtonIcon(mCloseButton, {"window-close", "dialog-close"}, QStringLiteral("✕"));
    connect(mCloseButton, &QToolButton::clicked, this, &VideoPane::closeRequested);
    header->addWidget(mCloseButton);
    layout->addWidget(mTitleBar);

    mVideo->setMinimumSize(1, 1);
    mVideo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    mVideo->setFocusPolicy(Qt::StrongFocus);
    mVideo->installEventFilter(this);
    mSurface->addWidget(mVideo);
    auto errorPanel = new QWidget(this);
    auto errors = new QVBoxLayout(errorPanel);
    mError->setMinimumWidth(0);
    mError->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    mError->setWordWrap(true);
    mError->setTextFormat(Qt::PlainText);
    errors->addStretch();
    errors->addWidget(mError);
    auto retryButton = new QToolButton(errorPanel);
    retryButton->setObjectName(QStringLiteral("retryButton"));
    retryButton->setText(i18n("Retry"));
    retryButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    retryButton->setIcon(themeIcon({"view-refresh"}));
    connect(retryButton, &QToolButton::clicked, this, &VideoPane::retry);
    errors->addWidget(retryButton);
    auto showButton = new QToolButton(errorPanel);
    showButton->setObjectName(QStringLiteral("showInBrowserButton"));
    showButton->setText(i18n("Show in browser"));
    connect(showButton, &QToolButton::clicked, this, &VideoPane::showInBrowserRequested);
    errors->addWidget(showButton);
    errors->addStretch();
    mSurface->addWidget(errorPanel);
    layout->addWidget(mSurface, 1);

    mControlBar->setObjectName(QStringLiteral("paneControlBar"));
    auto controls = new QHBoxLayout(mControlBar);
    controls->setContentsMargins(0, 0, 0, 0);
    controls->setSpacing(1);
    mPreviousButton->setObjectName(QStringLiteral("previousTrackButton"));
    setButtonIcon(mPreviousButton, {"media-skip-backward"}, QStringLiteral("⏮"));
    connect(mPreviousButton, &QToolButton::clicked, this, &VideoPane::previousTrack);
    controls->addWidget(mPreviousButton);
    mPlayButton->setObjectName(QStringLiteral("playPauseButton"));
    mPlayButton->setToolButtonStyle(Qt::ToolButtonIconOnly);
    connect(mPlayButton, &QToolButton::clicked, this, &VideoPane::togglePlayback);
    controls->addWidget(mPlayButton);
    mNextButton->setObjectName(QStringLiteral("nextTrackButton"));
    setButtonIcon(mNextButton, {"media-skip-forward"}, QStringLiteral("⏭"));
    connect(mNextButton, &QToolButton::clicked, this, &VideoPane::nextTrack);
    controls->addWidget(mNextButton);
    // Icon themes draw transport glyphs such as ringed play buttons for 24 px
    // and up; at 16 px their thin rings break up into grey steps.
    for (auto button : {mPreviousButton, mPlayButton, mNextButton})
        button->setIconSize(QSize(24, 24));
    mSeekSlider->setObjectName(QStringLiteral("seekSlider"));
    mSeekSlider->setRange(0, 10000);
    mSeekSlider->setEnabled(false);
    mSeekSlider->setFocusPolicy(Qt::StrongFocus);
    mSeekSlider->setMouseTracking(true);
    mSeekSlider->setMinimumWidth(40);
    mSeekSlider->installEventFilter(this);
    mSeekTimer->setSingleShot(true);
    mSeekTimer->setInterval(100);
    connect(mSeekTimer, &QTimer::timeout, this, &VideoPane::seek);
    connect(mSeekSlider, &QSlider::valueChanged, this, [this] {
        if (!mSeekTimer->isActive())
            mSeekTimer->start();
    });
    connect(mSeekSlider, &QSlider::sliderReleased, this, [this] {
        mSeekTimer->stop();
        seek();
    });
    controls->addSpacing(3);
    controls->addWidget(mSeekSlider, 1);
    controls->addSpacing(3);
    mTime->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    controls->addWidget(mTime);
    controls->addSpacing(3);
    // Loop, repeat and shuffle stay visible as three independent toggles.
    mLoopButton->setObjectName(QStringLiteral("loopButton"));
    mLoopButton->setCheckable(true);
    setButtonIcon(mLoopButton, {"media-repeat-single", "media-playlist-repeat-song"}, i18nc("@action:button short label", "Loop"));
    connect(mLoopButton, &QToolButton::clicked, this, [this](bool checked) {
        setRepeatMode(checked ? RepeatOne : NoRepeat);
    });
    controls->addWidget(mLoopButton);
    mRepeatButton->setObjectName(QStringLiteral("repeatButton"));
    mRepeatButton->setCheckable(true);
    setButtonIcon(mRepeatButton, {"media-playlist-repeat", "media-repeat-all"}, i18nc("@action:button short label", "Repeat"));
    connect(mRepeatButton, &QToolButton::clicked, this, [this](bool checked) {
        setRepeatMode(checked ? RepeatPlaylist : NoRepeat);
    });
    controls->addWidget(mRepeatButton);
    mShuffleButton->setObjectName(QStringLiteral("shuffleButton"));
    mShuffleButton->setCheckable(true);
    setButtonIcon(mShuffleButton, {"media-playlist-shuffle"}, i18nc("@action:button short label", "Shuffle"));
    connect(mShuffleButton, &QToolButton::clicked, this, &VideoPane::setShuffle);
    controls->addWidget(mShuffleButton);
    mPlaylistButton->setObjectName(QStringLiteral("playlistButton"));
    mPlaylistButton->setIcon(themeIcon({"view-media-playlist", "media-playlist-normal", "view-list-details"}));
    connect(mPlaylistButton, &QToolButton::clicked, this, &VideoPane::showPlaylist);
    controls->addWidget(mPlaylistButton);
    layout->addWidget(mControlBar);

    mAudio->setMuted(true);
    mAudio->setVolume(0.6);
    mPlayer->setAudioOutput(mAudio);
    mPlayer->setVideoOutput(mVideo);
    mPlayer->setLoops(1);
    connect(mPlayer, &QMediaPlayer::positionChanged, this, &VideoPane::updateTime);
    connect(mPlayer, &QMediaPlayer::durationChanged, this, [this] {
        updateState();
        applyRestore();
    });
    connect(mPlayer, &QMediaPlayer::seekableChanged, this, [this] {
        updateState();
        applyRestore();
    });
    connect(mPlayer, &QMediaPlayer::playbackStateChanged, this, &VideoPane::updateState);
    connect(mPlayer, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia) {
            // Change sources outside the backend's status notification stack.
            const quint64 generation = mTrackGeneration;
            QTimer::singleShot(0, this, [this, generation] {
                if (generation == mTrackGeneration && mPlayer->mediaStatus() == QMediaPlayer::EndOfMedia)
                    handleEndOfMedia();
            });
        }
        updateState();
        applyRestore();
    });
    connect(mPlayer, &QMediaPlayer::hasAudioChanged, this, &VideoPane::updateState);
    connect(mPlayer, &QMediaPlayer::metaDataChanged, this, &VideoPane::updateState);
    connect(mPlayer, &QMediaPlayer::playbackRateChanged, this, &VideoPane::updateState);
    connect(mPlayer, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error error, const QString &message) {
        if (error == QMediaPlayer::NoError)
            return;
        mFailed = true;
        mError->setText(i18n("%1\nPlayback failed: %2", mUrl.fileName(), message.isEmpty() ? i18n("The source could not be opened.") : message));
        updateState();
    });
    for (auto child : findChildren<QWidget *>()) {
        child->setAcceptDrops(true);
        child->installEventFilter(this);
    }
    updateState();
    mPlayer->setSource(url);
    if (mIntent)
        mPlayer->play();
}
QUrl VideoPane::url() const
{
    return mUrl;
}
QList<QUrl> VideoPane::playlist() const
{
    return mPlaylist;
}
int VideoPane::currentIndex() const
{
    return mCurrentIndex;
}
quint64 VideoPane::playlistRevision() const
{
    return mPlaylistRevision;
}
void VideoPane::restructured(const QList<int> &rowsAfter)
{
    ++mPlaylistRevision;
    mRowsAfterChange = rowsAfter;
}
void VideoPane::setPlaylist(const QList<QUrl> &urls, int index)
{
    if (urls.isEmpty())
        return;
    restructured({});
    mPlaylist = urls;
    mCurrentIndex = qBound(0, index, int(mPlaylist.size()) - 1);
    if (mShuffle)
        rebuildShuffleOrder();
    loadTrack(mCurrentIndex);
    Q_EMIT playlistChanged();
}
bool VideoPane::relocate(const std::function<QUrl(const QUrl &)> &where)
{
    bool changed = false;
    for (QUrl &entry : mPlaylist) {
        const QUrl moved = where(entry);
        if (moved != entry) {
            entry = moved;
            changed = true;
        }
    }
    const QUrl current = where(mUrl);
    if (!changed && current == mUrl)
        return false;
    // Within one disk the open file is the moved one; only the name changes.
    // From another disk the player still holds the old copy, whose space
    // stays taken until it lets go: it opens the new one where it was.
    const QUrl previous = mUrl;
    const bool otherDisk = current != previous && !mPlayer->source().isEmpty() && SortOperations::onDifferentDisk(previous, current);
    mUrl = current;
    // Every entry is where it was, under a name a drag of it does not know.
    QList<int> rows(mPlaylist.size());
    std::iota(rows.begin(), rows.end(), 0);
    restructured(rows);
    if (otherDisk) {
        const qint64 position = mPlayer->position();
        loadTrack(mCurrentIndex);
        mRestorePosition = position;
        applyRestore();
    }
    updateTitle();
    updateState();
    Q_EMIT playlistChanged();
    return true;
}
bool VideoPane::letGo(const QList<QUrl> &urls, const QString &reason)
{
    const QUrl playing = mUrl;
    if (mPlayer->source().isEmpty() || !std::any_of(urls.cbegin(), urls.cend(), [&playing](const QUrl &url) {
            return url.matches(playing, QUrl::StripTrailingSlash) || url.isParentOf(playing);
        }))
        return false;
    ++mTrackGeneration;
    mPlayer->stop();
    mPlayer->setSource(QUrl());
    mFailed = true;
    mError->setText(QStringLiteral("%1\n%2").arg(mUrl.fileName(), reason));
    updateState();
    return true;
}
void VideoPane::appendUrls(const QList<QUrl> &urls)
{
    insertUrls(mPlaylist.size(), urls);
}
void VideoPane::insertUrls(int position, const QList<QUrl> &urls)
{
    if (urls.isEmpty())
        return;
    position = qBound(0, position, int(mPlaylist.size()));
    const int added = urls.size();
    QList<int> rows(mPlaylist.size());
    for (int row = 0; row < rows.size(); ++row)
        rows[row] = row < position ? row : row + added;
    restructured(rows);
    // A looping single video would never reach what is queued behind it:
    // carry the wish to keep playing over to the playlist.
    if (mPlaylist.size() == 1 && mRepeatMode == RepeatOne) {
        mRepeatMode = RepeatPlaylist;
        mPlayer->setLoops(1);
    }
    for (int offset = 0; offset < added; ++offset)
        mPlaylist.insert(position + offset, urls.at(offset));
    // The playing entry keeps playing; only its number can change.
    if (position <= mCurrentIndex)
        mCurrentIndex += added;
    if (mShuffle) {
        for (int &entry : mShuffleOrder)
            if (entry >= position)
                entry += added;
        // New entries join the part of the shuffle that is still to come.
        for (int offset = 0; offset < added; ++offset) {
            const int played = mShuffleOrder.indexOf(mCurrentIndex) + 1;
            mShuffleOrder.insert(QRandomGenerator::global()->bounded(played, int(mShuffleOrder.size()) + 1), position + offset);
        }
    }
    updateState();
    Q_EMIT playlistChanged();
}
void VideoPane::reorderPlaylist(const QList<int> &order)
{
    if (order.size() != mPlaylist.size())
        return;
    QList<int> newPosition(order.size(), -1);
    for (int position = 0; position < order.size(); ++position) {
        const int old = order.at(position);
        if (old < 0 || old >= order.size() || newPosition.at(old) >= 0)
            return;
        newPosition[old] = position;
    }
    QList<QUrl> reordered;
    reordered.reserve(order.size());
    for (int old : order)
        reordered.append(mPlaylist.at(old));
    if (reordered == mPlaylist && newPosition.at(mCurrentIndex) == mCurrentIndex)
        return;
    restructured(newPosition);
    mPlaylist = reordered;
    mCurrentIndex = newPosition.at(mCurrentIndex);
    for (int &entry : mShuffleOrder)
        entry = newPosition.at(entry);
    updateState();
    Q_EMIT playlistChanged();
}
void VideoPane::loadTrack(int index)
{
    if (index < 0 || index >= mPlaylist.size())
        return;
    ++mTrackGeneration;
    mSeekTimer->stop();
    mRestorePosition = -1;
    mRestoreFallbackScheduled = false;
    mCurrentIndex = index;
    mUrl = mPlaylist.at(index);
    mFailed = false;
    const qreal rate = mPlayer->playbackRate();
    mPlayer->stop();
    // Reset even identical URLs: duplicate queue entries are independent visits.
    mPlayer->setSource(QUrl());
    mPlayer->setSource(mUrl);
    mPlayer->setPlaybackRate(rate);
    mPlayer->setLoops(mRepeatMode == RepeatOne ? QMediaPlayer::Infinite : 1);
    setPlaybackIntent(mIntent);
    Q_EMIT currentTrackChanged();
}
void VideoPane::selectTrack(int index)
{
    if (index != mCurrentIndex)
        loadTrack(index);
}
bool VideoPane::canGoPrevious() const
{
    if (mPlaylist.isEmpty())
        return false;
    if (mRepeatMode == RepeatPlaylist)
        return true;
    return mShuffle ? mShuffleOrder.indexOf(mCurrentIndex) > 0 : mCurrentIndex > 0;
}
bool VideoPane::canGoNext() const
{
    if (mPlaylist.isEmpty())
        return false;
    if (mRepeatMode == RepeatPlaylist)
        return true;
    return (mShuffle ? mShuffleOrder.indexOf(mCurrentIndex) : mCurrentIndex) + 1 < mPlaylist.size();
}
int VideoPane::precedingIndex() const
{
    const int count = mPlaylist.size();
    const bool wrap = mRepeatMode == RepeatPlaylist;
    if (count == 0)
        return -1;
    if (!mShuffle)
        return mCurrentIndex > 0 ? mCurrentIndex - 1 : wrap ? count - 1 : -1;
    const int played = mShuffleOrder.indexOf(mCurrentIndex);
    return played > 0 ? mShuffleOrder.at(played - 1) : wrap ? mShuffleOrder.last() : -1;
}
int VideoPane::followingIndex(bool advance)
{
    const int count = mPlaylist.size();
    const bool wrap = mRepeatMode == RepeatPlaylist;
    if (count == 0)
        return -1;
    if (!mShuffle)
        return mCurrentIndex + 1 < count ? mCurrentIndex + 1 : wrap ? 0 : -1;
    const int played = mShuffleOrder.indexOf(mCurrentIndex);
    if (played >= 0 && played + 1 < count)
        return mShuffleOrder.at(played + 1);
    if (!wrap)
        return -1;
    if (advance) {
        // Every video has played once: deal a new order for the next round,
        // without repeating the video that just finished.
        std::shuffle(mShuffleOrder.begin(), mShuffleOrder.end(), *QRandomGenerator::global());
        if (count > 1 && mShuffleOrder.first() == mCurrentIndex)
            mShuffleOrder.swapItemsAt(0, count - 1);
    }
    return mShuffleOrder.first();
}
void VideoPane::rebuildShuffleOrder()
{
    mShuffleOrder.clear();
    for (int index = 0; index < mPlaylist.size(); ++index)
        if (index != mCurrentIndex)
            mShuffleOrder.append(index);
    std::shuffle(mShuffleOrder.begin(), mShuffleOrder.end(), *QRandomGenerator::global());
    // The playing video is the first of the round, so shuffling never skips.
    mShuffleOrder.prepend(mCurrentIndex);
}
void VideoPane::previousTrack()
{
    loadTrack(precedingIndex());
}
void VideoPane::nextTrack()
{
    loadTrack(followingIndex(true));
}
VideoPane::RepeatMode VideoPane::repeatMode() const
{
    return mRepeatMode;
}
void VideoPane::setRepeatMode(RepeatMode mode)
{
    if (mode != NoRepeat && mode != RepeatOne && mode != RepeatPlaylist)
        return;
    mPlayer->setLoops(mode == RepeatOne ? QMediaPlayer::Infinite : 1);
    if (mRepeatMode == mode) {
        updateState();
        return;
    }
    mRepeatMode = mode;
    updateState();
    Q_EMIT playlistChanged();
}
void VideoPane::cycleRepeatMode()
{
    setRepeatMode(mRepeatMode == NoRepeat ? RepeatOne : mRepeatMode == RepeatOne ? RepeatPlaylist : NoRepeat);
}
bool VideoPane::shuffle() const
{
    return mShuffle;
}
void VideoPane::setShuffle(bool shuffle)
{
    if (mShuffle == shuffle) {
        updateState();
        return;
    }
    mShuffle = shuffle;
    if (shuffle)
        rebuildShuffleOrder();
    else
        mShuffleOrder.clear();
    updateState();
    Q_EMIT playlistChanged();
}
QList<int> VideoPane::shuffleOrder() const
{
    return mShuffleOrder;
}
void VideoPane::setShuffleOrder(const QList<int> &order)
{
    QList<int> rows = order;
    std::sort(rows.begin(), rows.end());
    for (int row = 0; row < rows.size(); ++row)
        if (rows.at(row) != row)
            return;
    if (!mShuffle || order.size() != mPlaylist.size())
        return;
    mShuffleOrder = order;
    updateState();
    Q_EMIT playlistChanged();
}
void VideoPane::handleEndOfMedia()
{
    if (!mIntent || mSuspended)
        return;
    if (mRepeatMode == RepeatOne) {
        loadTrack(mCurrentIndex);
        return;
    }
    const int next = followingIndex(true);
    if (next >= 0)
        loadTrack(next);
    else
        setPlaybackIntent(false);
}
void VideoPane::removeTracks(QList<int> indexes)
{
    std::sort(indexes.begin(), indexes.end(), std::greater<int>());
    indexes.erase(std::unique(indexes.begin(), indexes.end()), indexes.end());
    indexes.removeIf([this](int index) {
        return index < 0 || index >= mPlaylist.size();
    });
    if (indexes.isEmpty())
        return;
    if (indexes.size() >= mPlaylist.size()) {
        // Preserve the whole queue in the wall's close/Undo snapshot.
        Q_EMIT closeRequested();
        return;
    }
    // All at once, with one change announced: a playlist window redraws its
    // whole list for each.
    const QSet<int> leaving(indexes.cbegin(), indexes.cend());
    const bool currentLeaves = leaving.contains(mCurrentIndex);
    // In place of a playing video that goes: the next one that stays, or
    // the last one before it, in the order they play.
    QList<int> playOrder = mShuffleOrder;
    if (!mShuffle || !playOrder.contains(mCurrentIndex)) {
        playOrder.clear();
        for (int index = 0; index < mPlaylist.size(); ++index)
            playOrder.append(index);
    }
    int current = mCurrentIndex;
    bool startsOver = false;
    if (currentLeaves) {
        const int played = playOrder.indexOf(mCurrentIndex);
        int place = played;
        while (place < playOrder.size() && leaving.contains(playOrder.at(place)))
            ++place;
        if (place >= playOrder.size()) {
            // Nothing is left to come: a repeating playlist starts over, as
            // it would have after this video.
            startsOver = mRepeatMode == RepeatPlaylist;
            if (startsOver)
                for (place = 0; leaving.contains(playOrder.at(place)); ++place) { }
            else
                for (place = played; leaving.contains(playOrder.at(place)); --place) { }
        }
        current = playOrder.at(place);
    }
    // Where each entry that stays ends up.
    QList<int> newIndex(mPlaylist.size(), -1);
    QList<QUrl> kept;
    kept.reserve(mPlaylist.size() - indexes.size());
    for (int index = 0; index < mPlaylist.size(); ++index) {
        if (leaving.contains(index))
            continue;
        newIndex[index] = kept.size();
        kept.append(mPlaylist.at(index));
    }
    QList<int> order;
    for (int entry : std::as_const(mShuffleOrder))
        if (newIndex.value(entry, -1) >= 0)
            order.append(newIndex.at(entry));
    restructured(newIndex);
    mPlaylist = kept;
    mShuffleOrder = order;
    mCurrentIndex = newIndex.at(current);
    // A new round, with this video first.
    if (startsOver && mShuffle)
        rebuildShuffleOrder();
    if (currentLeaves)
        loadTrack(mCurrentIndex);
    else
        updateState();
    Q_EMIT playlistChanged();
}
void VideoPane::showPlaylist()
{
    if (mPlaylistPanel) {
        mPlaylistPanel->show();
        mPlaylistPanel->raise();
        mPlaylistPanel->activateWindow();
        return;
    }
    auto panel = new PlaylistDialog(this);
    mPlaylistPanel = panel;
    panel->setObjectName(QStringLiteral("panePlaylistPanel"));
    panel->setAttribute(Qt::WA_DeleteOnClose);
    panel->setSizeGripEnabled(true);
    const QSize available = screen()->availableGeometry().size();
    panel->setMinimumSize(qMin(420, available.width()), qMin(300, available.height()));
    panel->resize(qMin(620, available.width()), qMin(560, available.height()));
    auto layout = new QVBoxLayout(panel);
    auto current = new KSqueezedTextLabel(panel);
    current->setObjectName(QStringLiteral("playlistCurrent"));
    current->setTextFormat(Qt::PlainText);
    current->setTextElideMode(Qt::ElideMiddle);
    current->setMinimumWidth(0);
    current->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(current);

    const auto toolButton = [panel](const char *name, std::initializer_list<const char *> icons, const QString &text, const QString &tip, bool labelled) {
        auto button = new QToolButton(panel);
        button->setObjectName(QLatin1String(name));
        button->setText(text);
        button->setIcon(themeIcon(icons));
        button->setToolTip(tip);
        button->setAccessibleName(text);
        button->setToolButtonStyle(button->icon().isNull() ? Qt::ToolButtonTextOnly : labelled ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
        return button;
    };
    // Transport and the three play-order toggles mirror the pane's own bar.
    auto transport = new QHBoxLayout;
    auto previous = toolButton("playlistPrevious", {"media-skip-backward"}, i18n("Previous"), i18n("Previous video (P)"), false);
    auto next = toolButton("playlistNext", {"media-skip-forward"}, i18n("Next"), i18n("Next video (N)"), false);
    auto loop = toolButton("playlistLoop",
                           {"media-repeat-single", "media-playlist-repeat-song"},
                           i18n("Loop video"),
                           i18n("Play the current video again and again (L)"),
                           true);
    auto repeat = toolButton("playlistRepeat",
                             {"media-playlist-repeat", "media-repeat-all"},
                             i18n("Repeat list"),
                             i18n("Start the playlist again after its last video (R)"),
                             true);
    auto shuffle = toolButton("playlistShuffle", {"media-playlist-shuffle"}, i18n("Shuffle"), i18n("Play the videos in random order, each once per round (S)"), true);
    for (auto toggle : {loop, repeat, shuffle})
        toggle->setCheckable(true);
    transport->addWidget(previous);
    transport->addWidget(next);
    transport->addSpacing(8);
    transport->addWidget(loop);
    transport->addWidget(repeat);
    transport->addWidget(shuffle);
    transport->addStretch();
    layout->addLayout(transport);

    auto filter = new QLineEdit(panel);
    filter->setObjectName(QStringLiteral("playlistFilter"));
    filter->setPlaceholderText(i18n("Find in playlist…"));
    filter->setAccessibleName(i18n("Find in playlist"));
    filter->setClearButtonEnabled(true);
    layout->addWidget(filter);
    auto list = new PlaylistList(panel);
    list->setObjectName(QStringLiteral("playlistTracks"));
    list->setAccessibleName(i18n("Playlist videos"));
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setUniformItemSizes(true);
    list->setTextElideMode(Qt::ElideMiddle);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setMinimumSize(0, 0);
    list->setAlternatingRowColors(true);
    list->setDragDropMode(QAbstractItemView::InternalMove);
    list->setDefaultDropAction(Qt::MoveAction);
    list->setAcceptDrops(true);
    list->setDropIndicatorShown(true);
    layout->addWidget(list, 1);
    auto count = new KSqueezedTextLabel(panel);
    count->setObjectName(QStringLiteral("playlistCount"));
    count->setTextFormat(Qt::PlainText);
    count->setTextElideMode(Qt::ElideRight);
    count->setMinimumWidth(0);
    count->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(count);

    auto commands = new QHBoxLayout;
    auto activate = new QPushButton(themeIcon({"media-playback-start"}), i18n("Switch to selected"), panel);
    activate->setObjectName(QStringLiteral("playlistActivate"));
    activate->setToolTip(i18n("Switch to the selected video, keeping this pane playing or paused. Double-click or press Enter in the list."));
    auto moveUp = toolButton("playlistMoveUp", {"go-up", "arrow-up"}, i18n("Move up"), i18n("Move the selected videos up (Alt+Up)"), false);
    auto moveDown = toolButton("playlistMoveDown", {"go-down", "arrow-down"}, i18n("Move down"), i18n("Move the selected videos down (Alt+Down)"), false);
    auto moveTo = toolButton("playlistMoveTo",
                             {"go-jump", "edit-move", "go-next"},
                             i18n("Move to pane"),
                             i18n("Move the selected videos to another pane's playlist (Alt+1 … Alt+6). Dragging them onto a pane does the same."),
                             true);
    moveTo->setPopupMode(QToolButton::InstantPopup);
    moveTo->setMenu(new QMenu(moveTo));
    auto remove = new QPushButton(themeIcon({"list-remove", "edit-delete"}), i18n("Remove"), panel);
    remove->setObjectName(QStringLiteral("playlistRemove"));
    remove->setToolTip(i18n("Remove the selected videos from this playlist (Delete). Files stay on disk. Removing the last video closes this pane; wall Undo restores it."));
    auto locate = new QPushButton(i18n("Show current"), panel);
    locate->setObjectName(QStringLiteral("playlistLocateCurrent"));
    locate->setToolTip(i18n("Clear the search and scroll to the playing video"));
    auto close = new QDialogButtonBox(QDialogButtonBox::Close, panel);
    commands->addWidget(activate);
    commands->addWidget(moveUp);
    commands->addWidget(moveDown);
    commands->addWidget(moveTo);
    commands->addWidget(remove);
    commands->addStretch();
    commands->addWidget(locate);
    commands->addWidget(close);
    layout->addLayout(commands);
    for (auto button : panel->findChildren<QPushButton *>())
        button->setAutoDefault(false);

    // Rows to select once the next refresh has rebuilt the list.
    auto pendingSelection = std::make_shared<QList<int>>();
    auto hasPendingSelection = std::make_shared<bool>(false);
    const auto visibleSelection = [list] {
        QList<int> selected;
        for (auto item : list->selectedItems())
            if (!item->isHidden())
                selected.append(item->data(Qt::UserRole).toInt());
        std::sort(selected.begin(), selected.end());
        return selected;
    };
    const auto updateSelection = [this, list, filter, count, activate, remove, moveUp, moveDown, moveTo, visibleSelection] {
        const QList<int> selected = visibleSelection();
        // What the keys act on is said in so many words: a row can be
        // selected and out of sight.
        int visible = 0;
        for (int row = 0; row < list->count(); ++row)
            visible += !list->item(row)->isHidden();
        const bool filtered = !filter->text().isEmpty();
        const int total = list->count();
        count->setText(visible == 0 ? i18n("No matching videos")
                           : !selected.isEmpty() && filtered ? i18np("%1 selected of the %2 shown · Alt+1 … Alt+6 moves it to that pane",
                                                                     "%1 selected of the %2 shown · Alt+1 … Alt+6 moves them to that pane",
                                                                     selected.size(),
                                                                     visible)
                           : !selected.isEmpty() ? i18np("%1 of %2 selected · a drag or Alt+1 … Alt+6 moves it to another pane",
                                                         "%1 of %2 selected · a drag or Alt+1 … Alt+6 moves them to another pane",
                                                         selected.size(),
                                                         total)
                           : filtered ? i18n("%1 of %2 videos · clear the search to reorder", visible, total)
                                      : i18np("%1 video · drop videos here to add more",
                                              "%1 videos · drag to reorder or onto another pane, drop videos here to add more",
                                              total));
        // Moving is defined on the whole list, so it needs an unfiltered view.
        const bool movable = !selected.isEmpty() && filter->text().isEmpty();
        activate->setEnabled(selected.size() == 1);
        remove->setEnabled(!selected.isEmpty());
        moveTo->setEnabled(!selected.isEmpty());
        // A block already resting against an end has nowhere left to go.
        moveUp->setEnabled(movable && selected.last() != selected.size() - 1);
        moveDown->setEnabled(movable && selected.first() != mPlaylist.size() - selected.size());
    };
    const auto applyFilter = [list, filter, updateSelection] {
        for (int row = 0; row < list->count(); ++row) {
            auto item = list->item(row);
            const bool matches = item->toolTip().contains(filter->text(), Qt::CaseInsensitive);
            item->setHidden(!matches);
            if (!matches)
                item->setSelected(false);
        }
        updateSelection();
    };
    // The playlist as this window last drew it.
    auto shownRevision = std::make_shared<quint64>(mPlaylistRevision);
    const auto refresh = [this, panel, list, current, previous, next, loop, repeat, shuffle, applyFilter, pendingSelection, hasPendingSelection, shownRevision] {
        const int scroll = list->verticalScrollBar()->value();
        int focusedRow = list->currentRow();
        QList<int> selected;
        if (*hasPendingSelection) {
            selected = *pendingSelection;
        } else {
            // The selection stays with its videos: those that changed rows
            // keep it, those that left take it along. Kept by row number,
            // it would pass to whatever moved up into those rows.
            const bool same = *shownRevision == mPlaylistRevision;
            const bool followed = mPlaylistRevision == *shownRevision + 1 && !mRowsAfterChange.isEmpty();
            for (auto item : list->selectedItems()) {
                const int row = item->data(Qt::UserRole).toInt();
                const int now = same ? row : followed ? mRowsAfterChange.value(row, -1) : -1;
                if (now >= 0)
                    selected.append(now);
            }
            if (followed && mRowsAfterChange.value(focusedRow, -1) >= 0)
                focusedRow = mRowsAfterChange.at(focusedRow);
        }
        *hasPendingSelection = false;
        *shownRevision = mPlaylistRevision;
        const QSignalBlocker blockList(list);
        list->clear();
        for (int index = 0; index < mPlaylist.size(); ++index) {
            const QUrl &url = mPlaylist[index];
            const QString name = url.fileName().isEmpty() ? url.toDisplayString() : url.fileName();
            auto item = new QListWidgetItem(i18n("%1. %2", index + 1, name), list);
            item->setData(Qt::UserRole, index);
            item->setToolTip(url.toDisplayString());
            // Rows move between each other; nothing is dropped onto a row.
            item->setFlags(item->flags() & ~Qt::ItemIsDropEnabled);
            if (index == mCurrentIndex) {
                item->setIcon(themeIcon({"media-playback-start"}));
                auto font = item->font();
                font.setBold(true);
                item->setFont(font);
                item->setData(Qt::AccessibleTextRole, i18n("Current video: %1", item->text()));
            }
        }
        if (focusedRow >= 0)
            list->setCurrentRow(qMin(focusedRow, list->count() - 1), QItemSelectionModel::NoUpdate);
        for (int row : std::as_const(selected))
            if (row >= 0 && row < list->count())
                list->item(row)->setSelected(true);
        applyFilter();
        list->verticalScrollBar()->setValue(scroll);
        panel->setWindowTitle(i18n("Pane %1 playlist", mPaneNumber));
        const QString description = i18n("Now playing %1 of %2 — %3", mCurrentIndex + 1, mPlaylist.size(), mUrl.fileName());
        current->setText(description);
        current->setToolTip(mUrl.toDisplayString());
        current->setAccessibleName(description);
        previous->setEnabled(canGoPrevious());
        next->setEnabled(canGoNext());
        loop->setChecked(mRepeatMode == RepeatOne);
        repeat->setChecked(mRepeatMode == RepeatPlaylist);
        shuffle->setChecked(mShuffle);
    };
    const auto locateCurrent = [this, list, filter] {
        filter->clear();
        list->setCurrentRow(mCurrentIndex, QItemSelectionModel::ClearAndSelect);
        list->scrollToItem(list->currentItem(), QAbstractItemView::PositionAtCenter);
        list->setFocus();
    };
    const auto activateSelected = [this, visibleSelection] {
        const QList<int> selected = visibleSelection();
        if (selected.size() == 1)
            selectTrack(selected.first());
    };
    const auto removeSelected = [this, visibleSelection, pendingSelection, hasPendingSelection] {
        // Removing the last video closes the pane and this window with it.
        const auto pending = hasPendingSelection;
        *pendingSelection = {};
        *pending = true;
        removeTracks(visibleSelection());
        *pending = false;
    };
    // Shift the selected rows one place, keeping their relative order.
    const auto moveSelected = [this, list, filter, visibleSelection, pendingSelection, hasPendingSelection](int direction) {
        const QList<int> selected = visibleSelection();
        if (selected.isEmpty() || !filter->text().isEmpty())
            return;
        QList<int> order;
        for (int index = 0; index < mPlaylist.size(); ++index)
            order.append(index);
        const int count = order.size();
        for (int step = 0; step < count; ++step) {
            const int position = direction < 0 ? step : count - 1 - step;
            const int target = position + direction;
            if (!selected.contains(order.at(position)) || target < 0 || target >= count || selected.contains(order.at(target)))
                continue;
            order.swapItemsAt(position, target);
        }
        QList<int> moved;
        for (int position = 0; position < count; ++position)
            if (selected.contains(order.at(position)))
                moved.append(position);
        *pendingSelection = moved;
        *hasPendingSelection = true;
        reorderPlaylist(order);
        *hasPendingSelection = false;
        if (!moved.isEmpty()) {
            list->setCurrentRow(direction < 0 ? moved.first() : moved.last(), QItemSelectionModel::NoUpdate);
            list->scrollToItem(list->currentItem());
        }
    };
    list->reordered = [this, list, refresh, pendingSelection, hasPendingSelection] {
        QList<int> order;
        QList<int> moved;
        for (int row = 0; row < list->count(); ++row) {
            order.append(list->item(row)->data(Qt::UserRole).toInt());
            if (list->item(row)->isSelected())
                moved.append(row);
        }
        *pendingSelection = moved;
        *hasPendingSelection = true;
        const quint64 before = mPlaylistRevision;
        reorderPlaylist(order);
        // Two entries of the same video changing places leave the playlist
        // as it was, and the list with its numbers out of order.
        if (mPlaylistRevision == before)
            refresh();
        *hasPendingSelection = false;
    };
    list->urlsDropped = [this](int position, const QList<QUrl> &urls) {
        Q_EMIT urlsDropped(urls, position);
    };
    list->entriesDropped = [this](const WallEntries &entries, int position) {
        Q_EMIT entriesDropped(entries, position);
    };
    list->describeRows = [this](QMimeData *data, const QList<int> &rows) {
        WallDrag::setEntries(data, this, rows);
    };
    list->canReorder = [filter] {
        return filter->text().isEmpty();
    };
    connect(moveTo->menu(), &QMenu::aboutToShow, panel, [this, moveTo, visibleSelection] {
        moveTo->menu()->clear();
        if (fillMoveMenu)
            fillMoveMenu(moveTo->menu(), visibleSelection());
    });
    list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(list, &QWidget::customContextMenuRequested, panel, [this, panel, list, visibleSelection, activateSelected, removeSelected](const QPoint &position) {
        const QList<int> selected = visibleSelection();
        if (selected.isEmpty() || !list->itemAt(position))
            return;
        // Shown without an event loop of its own: what it starts can close
        // this window.
        auto menu = new QMenu(panel);
        menu->setObjectName(QStringLiteral("playlistRowMenu"));
        menu->setAttribute(Qt::WA_DeleteOnClose);
        if (selected.size() == 1)
            menu->addAction(themeIcon({"media-playback-start"}), i18n("Switch to This Video"), panel, activateSelected);
        QMenu *targets = menu->addMenu(themeIcon({"go-jump", "edit-move", "go-next"}), i18n("Move to Pane"));
        if (fillMoveMenu)
            fillMoveMenu(targets, selected);
        menu->addAction(themeIcon({"list-remove", "edit-delete"}), i18n("Remove from Playlist"), panel, [panel, removeSelected] {
            QMetaObject::invokeMethod(panel, removeSelected, Qt::QueuedConnection);
        });
        menu->popup(list->viewport()->mapToGlobal(position));
    });
    connect(filter, &QLineEdit::textChanged, panel, [applyFilter, list] {
        applyFilter();
        list->scrollToTop();
    });
    connect(filter, &QLineEdit::returnPressed, list, [list] {
        for (int row = 0; row < list->count(); ++row)
            if (!list->item(row)->isHidden()) {
                list->setCurrentRow(row);
                list->setFocus();
                return;
            }
    });
    connect(list, &QListWidget::itemSelectionChanged, panel, updateSelection);
    connect(list, &QListWidget::itemDoubleClicked, panel, [this](QListWidgetItem *item) {
        selectTrack(item->data(Qt::UserRole).toInt());
    });
    // As in Sort mode, Alt and a digit send the selection to that pane.
    panel->moveKey = [this, visibleSelection](QKeyEvent *event) {
        const auto modifiers = event->modifiers() & ~Qt::KeypadModifier;
        if ((modifiers != Qt::AltModifier && modifiers != (Qt::ControlModifier | Qt::AltModifier)) || event->key() < Qt::Key_1 || event->key() > Qt::Key_9)
            return false;
        const QList<int> selected = visibleSelection();
        const int number = event->key() - Qt::Key_0;
        // Once per press, never by holding the key.
        if (!selected.isEmpty() && !event->isAutoRepeat())
            // Moving the last video closes this window: finish the key first.
            QMetaObject::invokeMethod(
                this,
                [this, selected, number, revision = mPlaylistRevision] {
                    // The rows are those of the playlist the key was pressed on.
                    if (revision == mPlaylistRevision)
                        Q_EMIT moveRequested(selected, number);
                },
                Qt::QueuedConnection);
        return true;
    };
    filter->installEventFilter(panel);
    panel->deferClose = [panel, list, waiting = std::make_shared<bool>(false)] {
        if (!list->dragging)
            return false;
        if (!*waiting) {
            *waiting = true;
            list->afterDrag = [panel, waiting, earlier = list->afterDrag] {
                *waiting = false;
                if (earlier)
                    earlier();
                panel->close();
            };
        }
        return true;
    };
    list->keyHandler = [this, panel, activateSelected, removeSelected, moveSelected](QKeyEvent *event) {
        const auto modifiers = event->modifiers() & ~Qt::KeypadModifier;
        if (panel->moveKey(event))
            return true;
        if (modifiers == Qt::AltModifier && (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down)) {
            moveSelected(event->key() == Qt::Key_Up ? -1 : 1);
            return true;
        }
        if (modifiers != Qt::NoModifier)
            return false;
        switch (event->key()) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            activateSelected();
            return true;
        case Qt::Key_Delete:
            // Removing the last video closes this window: finish the key first.
            QMetaObject::invokeMethod(panel, removeSelected, Qt::QueuedConnection);
            return true;
        case Qt::Key_L:
            setRepeatMode(mRepeatMode == RepeatOne ? NoRepeat : RepeatOne);
            return true;
        case Qt::Key_R:
            setRepeatMode(mRepeatMode == RepeatPlaylist ? NoRepeat : RepeatPlaylist);
            return true;
        case Qt::Key_S:
            setShuffle(!mShuffle);
            return true;
        case Qt::Key_N:
            nextTrack();
            return true;
        case Qt::Key_P:
            previousTrack();
            return true;
        case Qt::Key_Space:
            togglePlayback();
            return true;
        default:
            return false;
        }
    };
    connect(activate, &QPushButton::clicked, panel, activateSelected);
    connect(remove, &QPushButton::clicked, panel, removeSelected);
    connect(moveUp, &QToolButton::clicked, panel, [moveSelected] {
        moveSelected(-1);
    });
    connect(moveDown, &QToolButton::clicked, panel, [moveSelected] {
        moveSelected(1);
    });
    connect(locate, &QPushButton::clicked, panel, locateCurrent);
    connect(previous, &QToolButton::clicked, this, &VideoPane::previousTrack);
    connect(next, &QToolButton::clicked, this, &VideoPane::nextTrack);
    connect(loop, &QToolButton::clicked, this, [this](bool checked) {
        setRepeatMode(checked ? RepeatOne : NoRepeat);
    });
    connect(repeat, &QToolButton::clicked, this, [this](bool checked) {
        setRepeatMode(checked ? RepeatPlaylist : NoRepeat);
    });
    connect(shuffle, &QToolButton::clicked, this, &VideoPane::setShuffle);
    connect(close, &QDialogButtonBox::rejected, panel, &QDialog::close);
    connect(this, &VideoPane::playlistChanged, panel, refresh);
    connect(this, &VideoPane::currentTrackChanged, panel, refresh);
    panel->findTarget = filter;
    refresh();
    locateCurrent();
    panel->show();
    panel->raise();
    panel->activateWindow();
    filter->setFocus();
}
bool VideoPane::dragsRows() const
{
    const auto list = mPlaylistPanel ? static_cast<PlaylistList *>(mPlaylistPanel->findChild<QListWidget *>(QStringLiteral("playlistTracks"))) : nullptr;
    return list && list->dragging;
}
bool VideoPane::afterRowDrag(const std::function<void()> &run)
{
    auto list = mPlaylistPanel ? static_cast<PlaylistList *>(mPlaylistPanel->findChild<QListWidget *>(QStringLiteral("playlistTracks"))) : nullptr;
    if (!list || !list->dragging)
        return false;
    list->afterDrag = [earlier = list->afterDrag, run] {
        if (earlier)
            earlier();
        run();
    };
    return true;
}
void VideoPane::retire()
{
    stop();
    hide();
    auto list = mPlaylistPanel ? static_cast<PlaylistList *>(mPlaylistPanel->findChild<QListWidget *>(QStringLiteral("playlistTracks"))) : nullptr;
    if (list && list->dragging) {
        mPlaylistPanel->hide();
        // Deleting later is not late enough: the drag's own event loop
        // would do it, with the list's startDrag() still to return.
        list->afterDrag = [this, earlier = list->afterDrag] {
            if (earlier)
                earlier();
            deleteLater();
        };
        return;
    }
    deleteLater();
}
void VideoPane::setPaneNumber(int number)
{
    mPaneNumber = number;
    if (mPlaylistPanel)
        mPlaylistPanel->setWindowTitle(i18n("Pane %1 playlist", mPaneNumber));
    updateState();
}
void VideoPane::setAudible(bool audible)
{
    setAudioState(audible, false);
}
void VideoPane::setAudioState(bool selected, bool wallMuted)
{
    mSelected = selected;
    mWallMuted = wallMuted;
    mAudio->setMuted(!selected || wallMuted);
    setProperty("audible", selected && !wallMuted);
    updateState();
    update();
}
void VideoPane::setVolume(qreal linear)
{
    mAudio->setVolume(qBound<qreal>(0, linear, 1));
}
QString VideoPane::stateDescription() const
{
    if (mFailed)
        return i18n("Failed");
    const auto status = mPlayer->mediaStatus();
    if (status == QMediaPlayer::NoMedia || status == QMediaPlayer::LoadingMedia)
        return i18n("Loading");
    if (status == QMediaPlayer::EndOfMedia)
        return i18n("Ended");
    QString state = mSuspended && mIntent ? i18n("Will resume") : mPlayer->playbackState() == QMediaPlayer::PlayingState ? i18n("Playing") : i18n("Paused");
    if (!mPlayer->hasAudio() && status != QMediaPlayer::InvalidMedia)
        state += i18n(" · No audio");
    if (mSelected)
        state += mWallMuted ? i18n(" · Source muted") : i18n(" · Audio source");
    return state;
}
void VideoPane::updateTitle()
{
    const QString name = mUrl.fileName().isEmpty() ? mUrl.toDisplayString() : mUrl.fileName();
    mTitle->setText(mTitle->fontMetrics().elidedText(name, Qt::ElideMiddle, mTitle->width()));
    mNumber->setText(mPaneNumber > 0 ? QString::number(mPaneNumber) : QString());
    // Narrow panes keep transport and loop; the pane menu holds the rest.
    const int available = width();
    const bool queue = mPlaylist.size() > 1;
    mPreviousButton->setVisible(queue && available >= 400);
    mNextButton->setVisible(queue && available >= 400);
    mRepeatButton->setVisible(available >= 300);
    mShuffleButton->setVisible(available >= 300);
    mEnlargeButton->setVisible(available >= 250);
    mPlaylistButton->setToolButtonStyle(!queue || mPlaylistButton->icon().isNull() ? (mPlaylistButton->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly)
                                                                                 : Qt::ToolButtonTextBesideIcon);
    const int timeMode = available >= 460 ? 2 : available >= 340 ? 1 : 0;
    if (mTime->property("timeMode").toInt() != timeMode || !mTime->property("timeMode").isValid()) {
        mTime->setProperty("timeMode", timeMode);
        mTime->setVisible(timeMode > 0);
        mTime->setMinimumWidth(mTime->fontMetrics().horizontalAdvance(timeMode == 2 ? QStringLiteral("0:00:00 / 0:00:00") : QStringLiteral("0:00:00")));
        updateTime();
    }
}
void VideoPane::updateState()
{
    const QString identity = i18n("Pane %1: %2", mPaneNumber, mUrl.fileName());
    const QString state = stateDescription();
    const QString repeat = mRepeatMode == RepeatOne ? i18n("Loop current video") : mRepeatMode == RepeatPlaylist ? i18n("Loop playlist") : i18n("No repeat");
    const auto describe = [&identity](QToolButton *button, const QString &tip) {
        button->setToolTip(tip);
        button->setAccessibleName(tip + QStringLiteral(" — ") + identity);
    };
    mPlaylistButton->setText(QStringLiteral("%1/%2").arg(mCurrentIndex + 1).arg(mPlaylist.size()));
    mPlaylistButton->setToolTip(mPlaylist.size() > 1 ? i18n("Playlist — video %1 of %2 (Q)\nReorder, search, add or remove videos", mCurrentIndex + 1, mPlaylist.size())
                                                     : i18n("Playlist (Q)\nDrop videos onto this pane to queue them"));
    mPlaylistButton->setAccessibleName(i18n("Playlist — %1 — Video %2 of %3 — %4", identity, mCurrentIndex + 1, mPlaylist.size(), repeat));
    describe(mPreviousButton, i18n("Previous video (P)"));
    describe(mNextButton, i18n("Next video (N)"));
    mPreviousButton->setEnabled(canGoPrevious());
    mNextButton->setEnabled(canGoNext());
    mLoopButton->setChecked(mRepeatMode == RepeatOne);
    describe(mLoopButton, mRepeatMode == RepeatOne ? i18n("Looping this video — click to stop (L)") : i18n("Loop this video (L)"));
    mRepeatButton->setChecked(mRepeatMode == RepeatPlaylist);
    describe(mRepeatButton, mRepeatMode == RepeatPlaylist ? i18n("Repeating the playlist — click to stop (R)") : i18n("Repeat the playlist (R)"));
    mShuffleButton->setChecked(mShuffle);
    describe(mShuffleButton, mShuffle ? i18n("Shuffling the playlist — click to stop (S)") : i18n("Shuffle the playlist (S)"));
    mEnlargeButton->setIcon(mEnlarged ? themeIcon({"view-restore", "window-restore"}) : themeIcon({"view-fullscreen", "window-maximize"}));
    mEnlargeButton->setText(mEnlarged ? i18n("Grid") : i18n("Max"));
    mEnlargeButton->setToolButtonStyle(mEnlargeButton->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
    describe(mEnlargeButton, mEnlarged ? i18n("Back to the grid (F or double-click)") : i18n("Maximize this pane (F or double-click)"));
    describe(mMenuButton, i18n("Speed, fill, move and more (right-click)"));

    const bool playing = mPlayer->playbackState() == QMediaPlayer::PlayingState;
    const bool ended = mPlayer->mediaStatus() == QMediaPlayer::EndOfMedia;
    const QString action = playing ? i18n("Pause") : ended ? i18n("Replay") : i18n("Play");
    mPlayButton->setIcon(playing ? themeIcon({"media-playback-pause"}) : ended ? themeIcon({"media-seek-backward", "view-refresh", "media-playback-start"}) : themeIcon({"media-playback-start"}));
    mPlayButton->setText(action);
    mPlayButton->setToolButtonStyle(mPlayButton->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
    mPlayButton->setToolTip(mSuspended ? i18n("%1 now — the wall is paused (Space)", action) : i18n("%1 (Space)", action));
    mPlayButton->setAccessibleName(identity + QStringLiteral(" — ") + action);
    mPlayButton->setEnabled(!mFailed);
    mAudioButton->setChecked(mSelected);
    mAudioButton->setText(mSelected ? i18n("Source") : i18n("Listen"));
    mAudioButton->setIcon(mSelected && !mWallMuted ? themeIcon({"audio-volume-high", "player-volume"}) : themeIcon({"audio-volume-muted", "player-volume-muted"}));
    mAudioButton->setToolButtonStyle(mAudioButton->icon().isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
    mAudioButton->setToolTip(mSelected ? (mWallMuted ? i18n("This pane is the sound source, but the wall is muted") : i18n("You hear this pane"))
                                       : i18n("Listen to this pane (M or click the video)"));
    mAudioButton->setAccessibleName(i18n("Choose audio source — %1 — %2", identity, state));
    mCloseButton->setToolTip(i18n("Close this pane — Undo brings it back"));
    mCloseButton->setAccessibleName(i18n("Close %1", identity));
    mSeekSlider->setAccessibleName(i18n("Position — %1", identity));
    mSeekSlider->setEnabled(!mFailed && mPlayer->isSeekable() && mPlayer->duration() > 0);
    mSurface->setCurrentIndex(mFailed ? 1 : 0);
    QString details = mUrl.toDisplayString() + QStringLiteral("\n") + state;
    const auto metadata = mPlayer->metaData();
    for (const auto key :
         {QMediaMetaData::Resolution, QMediaMetaData::VideoFrameRate, QMediaMetaData::FileFormat, QMediaMetaData::VideoCodec, QMediaMetaData::AudioCodec}) {
        const QString value = metadata.stringValue(key);
        if (!value.isEmpty())
            details += QStringLiteral("\n") + QMediaMetaData::metaDataKeyToString(key) + QStringLiteral(": ") + value;
    }
    if (!qFuzzyCompare(mPlayer->playbackRate(), qreal(1)))
        details += i18n("\nSpeed: %1×", mPlayer->playbackRate());
    mTitle->setToolTip(details);
    setAccessibleName(identity);
    setAccessibleDescription(state);
    updateTitle();
    updateTime();
    Q_EMIT stateChanged();
}
void VideoPane::setPlaybackIntent(bool playing)
{
    const bool changed = mIntent != playing;
    mIntent = playing;
    if (playing && !mSuspended && !mFailed && mRestorePosition < 0) {
        if (mPlayer->mediaStatus() == QMediaPlayer::EndOfMedia)
            mPlayer->setPosition(0);
        mPlayer->play();
    } else if (mPlayer->mediaStatus() != QMediaPlayer::EndOfMedia) {
        // The backend already stopped at the end. Calling pause() here can
        // clear EndOfMedia and lose the pane's replay/ended state.
        mPlayer->pause();
    }
    if (changed)
        Q_EMIT playbackIntentChanged(playing);
    updateState();
}
bool VideoPane::playbackIntent() const
{
    return mIntent;
}
void VideoPane::setSuspended(bool suspended)
{
    if (mSuspended == suspended)
        return;
    mSuspended = suspended;
    if (!suspended && mIntent && mPlayer->mediaStatus() == QMediaPlayer::EndOfMedia) {
        // A late end notification during suspension still belongs to this
        // queue entry. Finish its normal transition when the wall resumes.
        handleEndOfMedia();
        updateState();
    } else {
        setPlaybackIntent(mIntent);
    }
}
bool VideoPane::isSuspended() const
{
    return mSuspended;
}
void VideoPane::restorePlayback(qint64 position, bool intent, int loops, qreal rate)
{
    mPlayer->pause();
    setRepeatMode(loops == QMediaPlayer::Infinite ? RepeatOne : NoRepeat);
    mPlayer->setPlaybackRate(rate);
    mRestorePosition = qMax<qint64>(0, position);
    const bool changed = mIntent != intent;
    mIntent = intent;
    if (changed)
        Q_EMIT playbackIntentChanged(intent);
    applyRestore();
}
void VideoPane::applyRestore(bool allowNonSeekable)
{
    if (mRestorePosition < 0 || mFailed)
        return;
    const auto status = mPlayer->mediaStatus();
    if (status == QMediaPlayer::NoMedia || status == QMediaPlayer::LoadingMedia || status == QMediaPlayer::InvalidMedia)
        return;
    if (mRestorePosition > 0 && !allowNonSeekable && (!mPlayer->isSeekable() || mPlayer->duration() <= 0)) {
        // Some backends announce LoadedMedia before seekability. Retain the
        // snapshot briefly, then permit confirmed non-seekable media to play.
        if (!mRestoreFallbackScheduled) {
            mRestoreFallbackScheduled = true;
            const quint64 generation = mTrackGeneration;
            QTimer::singleShot(500, this, [this, generation] {
                if (generation != mTrackGeneration)
                    return;
                mRestoreFallbackScheduled = false;
                applyRestore(true);
            });
        }
        return;
    }
    if (mPlayer->isSeekable() && mRestorePosition > 0 && mPlayer->duration() <= 0)
        return;
    if (mPlayer->isSeekable())
        mPlayer->setPosition(qMin(mRestorePosition, mPlayer->duration()));
    mRestorePosition = -1;
    setPlaybackIntent(mIntent);
    // This runs from the player's own notifications. A pause asked for while
    // the video was still loading is carried out by the player after them,
    // and would stop what has just been started: say it once more then.
    const quint64 generation = mTrackGeneration;
    QTimer::singleShot(0, this, [this, generation] {
        if (generation == mTrackGeneration && mRestorePosition < 0 && mIntent && !mSuspended && !mFailed
            && mPlayer->playbackState() != QMediaPlayer::PlayingState && mPlayer->mediaStatus() != QMediaPlayer::EndOfMedia)
            mPlayer->play();
    });
}
void VideoPane::retry()
{
    ++mTrackGeneration;
    mRestoreFallbackScheduled = false;
    mFailed = false;
    mPlayer->setSource(QUrl());
    mPlayer->setSource(mUrl);
    updateState();
    setPlaybackIntent(mIntent);
}
void VideoPane::focusVideo()
{
    if (mFailed) {
        if (auto retryButton = findChild<QToolButton *>(QStringLiteral("retryButton")))
            retryButton->setFocus(Qt::ShortcutFocusReason);
    } else
        mVideo->setFocus(Qt::ShortcutFocusReason);
}
void VideoPane::pause()
{
    setPlaybackIntent(false);
}
void VideoPane::stop()
{
    mAudio->setMuted(true);
    mSeekTimer->stop();
    mPlayer->stop();
}
QMediaPlayer *VideoPane::player() const
{
    return mPlayer;
}
QAudioOutput *VideoPane::audioOutput() const
{
    return mAudio;
}
void VideoPane::togglePlayback()
{
    if (mSuspended) {
        // Starting one pane while the wall is paused leaves the others waiting.
        mSuspended = false;
        setPlaybackIntent(true);
        return;
    }
    setPlaybackIntent(mPlayer->playbackState() != QMediaPlayer::PlayingState);
}
void VideoPane::seekBy(qint64 milliseconds)
{
    if (!mSeekSlider->isEnabled())
        return;
    const qint64 target = qBound<qint64>(0, mPlayer->position() + milliseconds, mPlayer->duration());
    mPlayer->setPosition(target);
}
void VideoPane::setEnlarged(bool enlarged)
{
    if (mEnlarged == enlarged)
        return;
    mEnlarged = enlarged;
    updateState();
}
void VideoPane::setChromeVisible(bool visible)
{
    mTitleBar->setVisible(visible);
    mControlBar->setVisible(visible);
}
bool VideoPane::chromeVisible() const
{
    return !mControlBar->isHidden();
}
bool VideoPane::chromeHasFocus() const
{
    QWidget *focus = QApplication::focusWidget();
    return focus && (mTitleBar->isAncestorOf(focus) || mControlBar->isAncestorOf(focus));
}
bool VideoPane::chromeBusy() const
{
    // Controls stay for as long as they are pointed at or dragged.
    return mSeekSlider->isSliderDown() || mTitleBar->underMouse() || mControlBar->underMouse();
}
void VideoPane::seek()
{
    if (mSeekSlider->isEnabled())
        mPlayer->setPosition(qRound64(mPlayer->duration() * (mSeekSlider->value() / 10000.0)));
}
void VideoPane::updateTime()
{
    const bool loading = mPlayer->mediaStatus() == QMediaPlayer::NoMedia || mPlayer->mediaStatus() == QMediaPlayer::LoadingMedia;
    const bool full = mTime->property("timeMode").toInt() == 2;
    mTime->setText(mFailed                               ? i18n("Failed")
                       : loading                         ? i18n("Loading")
                       : full && mPlayer->duration() > 0 ? QStringLiteral("%1 / %2").arg(timestamp(mPlayer->position()), timestamp(mPlayer->duration()))
                                                         : timestamp(mPlayer->position()));
    mTime->setToolTip(stateDescription());
    if (!mSeekSlider->isSliderDown() && !mSeekTimer->isActive()) {
        const QSignalBlocker blocker(mSeekSlider);
        mSeekSlider->setValue(mPlayer->duration() > 0 ? qRound(mPlayer->position() * 10000.0 / mPlayer->duration()) : 0);
    }
}
void VideoPane::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    QColor background = palette().color(QPalette::Window);
    background.setAlpha(255);
    painter.fillRect(rect(), background);
    QColor border = palette().color(mSelected ? QPalette::Highlight : QPalette::Mid);
    border.setAlpha(255);
    painter.setPen(QPen(border, 2, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(rect().adjusted(1, 1, -1, -1));
    // Focus has its own shape cue; moving through controls never chooses sound.
    if (auto focus = QApplication::focusWidget(); focus && isAncestorOf(focus)) {
        QColor focusColor = palette().color(QPalette::WindowText);
        focusColor.setAlpha(255);
        painter.setPen(QPen(focusColor, 1, Qt::DashLine));
        painter.drawRect(rect().adjusted(0, 0, -1, -1));
    }
}
void VideoPane::resizeEvent(QResizeEvent *event)
{
    QFrame::resizeEvent(event);
    updateTitle();
}
bool VideoPane::acceptsDrop(const QMimeData *data) const
{
    // A pane's own entries dropped back on it would go nowhere.
    const WallEntries entries = WallDrag::entries(data);
    return entries.isValid() ? entries.pane != quintptr(this) : WallDrag::accepts(data);
}
void VideoPane::dragEnterEvent(QDragEnterEvent *event)
{
    event->ignore();
    if (acceptsDrop(event->mimeData()))
        WallDrag::take(event);
}
void VideoPane::dragMoveEvent(QDragMoveEvent *event)
{
    event->ignore();
    if (acceptsDrop(event->mimeData()))
        WallDrag::take(event);
}
void VideoPane::dropEvent(QDropEvent *event)
{
    event->ignore();
    if (!acceptsDrop(event->mimeData()) || !WallDrag::take(event))
        return;
    const WallEntries entries = WallDrag::entries(event->mimeData());
    if (entries.isValid())
        Q_EMIT entriesDropped(entries, -1);
    else
        Q_EMIT urlsDropped(event->mimeData()->urls(), -1);
}
// One line of the shortcut reference. Every key in a row runs the handler for
// its position, or the last one; the first `shown` keys are listed.
struct VideoPane::PaneKey {
    QList<int> keys;
    int shown;
    KLocalizedString action;
    QList<void (*)(VideoPane *)> run;
};
const QList<VideoPane::PaneKey> &VideoPane::paneKeys()
{
    static const QList<PaneKey> keys{
        {{Qt::Key_Space, Qt::Key_K},
         2,
         ki18n("Play or pause"),
         {[](VideoPane *pane) {
             if (!pane->mFailed)
                 pane->togglePlayback();
         }}},
        {{Qt::Key_Left, Qt::Key_Right},
         2,
         ki18n("Seek 5 seconds back / forward"),
         {[](VideoPane *pane) {
              pane->seekBy(-5000);
          },
          [](VideoPane *pane) {
              pane->seekBy(5000);
          }}},
        {{Qt::Key_Home},
         1,
         ki18n("Back to the start"),
         {[](VideoPane *pane) {
             pane->seekBy(-pane->mPlayer->position());
         }}},
        {{Qt::Key_L},
         1,
         ki18n("Loop this video"),
         {[](VideoPane *pane) {
             pane->setRepeatMode(pane->mRepeatMode == RepeatOne ? NoRepeat : RepeatOne);
         }}},
        {{Qt::Key_R},
         1,
         ki18n("Repeat the playlist"),
         {[](VideoPane *pane) {
             pane->setRepeatMode(pane->mRepeatMode == RepeatPlaylist ? NoRepeat : RepeatPlaylist);
         }}},
        {{Qt::Key_S},
         1,
         ki18n("Shuffle the playlist"),
         {[](VideoPane *pane) {
             pane->setShuffle(!pane->mShuffle);
         }}},
        {{Qt::Key_N, Qt::Key_P},
         2,
         ki18n("Next / previous video"),
         {[](VideoPane *pane) {
              pane->nextTrack();
          },
          [](VideoPane *pane) {
              pane->previousTrack();
          }}},
        {{Qt::Key_Q},
         1,
         ki18n("Open the playlist"),
         {[](VideoPane *pane) {
             pane->showPlaylist();
         }}},
        {{Qt::Key_M},
         1,
         ki18n("Listen to this pane"),
         {[](VideoPane *pane) {
             Q_EMIT pane->audioRequested();
         }}},
        {{Qt::Key_F, Qt::Key_Return, Qt::Key_Enter},
         2,
         ki18n("Maximize, or back to the grid"),
         {[](VideoPane *pane) {
             Q_EMIT pane->enlargeRequested();
         }}},
        // VideoWallPage handles Escape for the whole wall; listed here so the
        // reference keeps the README's order.
        {{Qt::Key_Escape}, 1, ki18n("Leave fullscreen, then the maximized pane; twice: browse"), {}},
    };
    return keys;
}
const VideoPane::PaneKey *VideoPane::paneKey(int key)
{
    for (const auto &row : paneKeys())
        if (!row.run.isEmpty() && row.keys.contains(key))
            return &row;
    return nullptr;
}
QList<VideoPane::KeyReference> VideoPane::keyReference()
{
    QList<KeyReference> result;
    for (const auto &row : paneKeys()) {
        QStringList keys;
        for (int i = 0; i < row.shown; ++i)
            keys.append(QKeySequence(row.keys[i]).toString(QKeySequence::NativeText));
        result.append({keys.join(QStringLiteral(" / ")), row.action.toString()});
    }
    return result;
}
bool VideoPane::handleKey(int key)
{
    const auto row = paneKey(key);
    if (!row)
        return false;
    row->run.value(row->keys.indexOf(key), row->run.last())(this);
    return true;
}
bool VideoPane::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::DragEnter) {
        dragEnterEvent(static_cast<QDragEnterEvent *>(event));
        return event->isAccepted();
    }
    if (event->type() == QEvent::DragMove) {
        dragMoveEvent(static_cast<QDragMoveEvent *>(event));
        return event->isAccepted();
    }
    if (event->type() == QEvent::Drop) {
        dropEvent(static_cast<QDropEvent *>(event));
        return event->isAccepted();
    }
    if (event->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Delete) {
        // Delete on a pane must not trash the file selected in the browser.
        event->accept();
        return true;
    }
    if (watched == mVideo) {
        if (event->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
            Q_EMIT audioRequested();
        else if (event->type() == QEvent::MouseButtonDblClick && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
            Q_EMIT enlargeRequested();
            return true;
        } else if (event->type() == QEvent::ContextMenu) {
            auto context = static_cast<QContextMenuEvent *>(event);
            Q_EMIT contextMenuRequested(context->globalPos());
            return true;
        } else if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress) {
            // Plain keys on a focused video belong to that pane, ahead of
            // any single-key shortcut of the surrounding window.
            const auto keyEvent = static_cast<QKeyEvent *>(event);
            if (keyEvent->modifiers() & ~Qt::KeypadModifier)
                return QFrame::eventFilter(watched, event);
            if (event->type() == QEvent::KeyPress)
                return handleKey(keyEvent->key());
            if (paneKey(keyEvent->key())) {
                event->accept();
                return true;
            }
        }
    }
    if (watched == mSeekSlider) {
        if (event->type() == QEvent::Wheel) {
            if (!mSeekSlider->hasFocus()) {
                event->ignore();
                return true;
            }
            if (mSeekSlider->isEnabled()) {
                const int delta = static_cast<QWheelEvent *>(event)->angleDelta().y();
                if (delta != 0)
                    mPlayer->setPosition(qBound<qint64>(0, mPlayer->position() + (delta > 0 ? 5000 : -5000), mPlayer->duration()));
            }
            return true;
        }
        if (event->type() == QEvent::KeyPress && mSeekSlider->isEnabled()) {
            const auto keyEvent = static_cast<QKeyEvent *>(event);
            const int key = keyEvent->key();
            if (keyEvent->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
                // A disabled wall shortcut must not become a local seek in
                // whichever pane happened to retain keyboard focus.
                if (key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down || key == Qt::Key_PageUp || key == Qt::Key_PageDown
                    || key == Qt::Key_Home || key == Qt::Key_End)
                    return true;
            }
            qint64 target = mPlayer->position();
            if (key == Qt::Key_Left || key == Qt::Key_Down)
                target -= 5000;
            else if (key == Qt::Key_Right || key == Qt::Key_Up)
                target += 5000;
            else if (key == Qt::Key_PageDown)
                target -= 30000;
            else if (key == Qt::Key_PageUp)
                target += 30000;
            else if (key == Qt::Key_Home)
                target = 0;
            else if (key == Qt::Key_End)
                target = mPlayer->duration();
            else
                return QFrame::eventFilter(watched, event);
            mPlayer->setPosition(qBound<qint64>(0, target, mPlayer->duration()));
            QToolTip::showText(mSeekSlider->mapToGlobal(mSeekSlider->rect().center()), timestamp(target), mSeekSlider);
            return true;
        }
        if (event->type() == QEvent::MouseMove && mSeekSlider->isEnabled()) {
            auto mouse = static_cast<QMouseEvent *>(event);
            const int handle = mSeekSlider->style()->pixelMetric(QStyle::PM_SliderLength, nullptr, mSeekSlider);
            const int value = QStyle::sliderValueFromPosition(0,
                                                              10000,
                                                              qRound(mouse->position().x()) - handle / 2,
                                                              qMax(1, mSeekSlider->width() - handle),
                                                              mSeekSlider->invertedAppearance());
            QToolTip::showText(mouse->globalPosition().toPoint(), timestamp(qRound64(mPlayer->duration() * value / 10000.0)), mSeekSlider);
        }
    }
    return QFrame::eventFilter(watched, event);
}
}
#include "moc_videopane.cpp"
