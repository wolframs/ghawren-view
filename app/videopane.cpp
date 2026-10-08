/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "videopane.h"
#include <KLocalizedString>
#include <KSqueezedTextLabel>
#include <QApplication>
#include <QAudioOutput>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QMimeData>
#include <QMimeDatabase>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollBar>
#include <QShortcut>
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

protected:
    bool event(QEvent *event) override
    {
        // Escape belongs to this window, not the main window's Browse action.
        if (event->type() == QEvent::ShortcutOverride) {
            const auto key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier) {
                event->accept();
                return true;
            }
        }
        return QDialog::event(event);
    }
};
bool hasVideoUrls(const QMimeData *data)
{
    for (const auto &url : data->urls()) {
        if (MimeTypeUtils::urlKind(url) == MimeTypeUtils::KIND_VIDEO)
            return true;
        if (url.scheme() == QLatin1String("http") || url.scheme() == QLatin1String("https")) {
            const auto mime = QMimeDatabase().mimeTypeForFile(url.path(), QMimeDatabase::MatchExtension);
            if (mime.isDefault() || mime.name().startsWith(QLatin1String("video/")))
                return true;
        }
    }
    return false;
}
QString timestamp(qint64 milliseconds)
{
    const qint64 seconds = qMax<qint64>(0, milliseconds) / 1000;
    const QString minutes = QString::number((seconds / 60) % 60).rightJustified(2, QLatin1Char('0'));
    const QString remainder = QString::number(seconds % 60).rightJustified(2, QLatin1Char('0'));
    if (seconds >= 3600)
        return QStringLiteral("%1:%2:%3").arg(seconds / 3600).arg(minutes, remainder);
    return QStringLiteral("%1:%2").arg(seconds / 60).arg(remainder);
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
    setMinimumSize(220, 180);
    setContextMenuPolicy(Qt::CustomContextMenu);
    connect(this, &QWidget::customContextMenuRequested, this, [this](QPoint p) {
        Q_EMIT contextMenuRequested(mapToGlobal(p));
    });
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);
    auto header = new QHBoxLayout;
    mTitle->setTextFormat(Qt::PlainText);
    mTitle->setMinimumWidth(0);
    mTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    header->addWidget(mNumber);
    header->addWidget(mTitle, 1);
    mPreviousButton->setObjectName(QStringLiteral("previousTrackButton"));
    mPreviousButton->setIcon(QIcon::fromTheme(QStringLiteral("media-skip-backward")));
    connect(mPreviousButton, &QToolButton::clicked, this, &VideoPane::previousTrack);
    header->addWidget(mPreviousButton);
    mPlaylistButton->setObjectName(QStringLiteral("playlistButton"));
    mPlaylistButton->setIcon(QIcon::fromTheme(QStringLiteral("view-media-playlist")));
    mPlaylistButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(mPlaylistButton, &QToolButton::clicked, this, &VideoPane::showPlaylist);
    header->addWidget(mPlaylistButton);
    mNextButton->setObjectName(QStringLiteral("nextTrackButton"));
    mNextButton->setIcon(QIcon::fromTheme(QStringLiteral("media-skip-forward")));
    connect(mNextButton, &QToolButton::clicked, this, &VideoPane::nextTrack);
    header->addWidget(mNextButton);
    mAudioButton->setObjectName(QStringLiteral("listenButton"));
    mAudioButton->setCheckable(true);
    connect(mAudioButton, &QToolButton::clicked, this, &VideoPane::audioRequested);
    header->addWidget(mAudioButton);
    mCloseButton->setObjectName(QStringLiteral("closePaneButton"));
    mCloseButton->setIcon(QIcon::fromTheme(QStringLiteral("window-close")));
    connect(mCloseButton, &QToolButton::clicked, this, &VideoPane::closeRequested);
    header->addWidget(mCloseButton);
    layout->addLayout(header);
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
    retryButton->setIcon(QIcon::fromTheme(QStringLiteral("view-refresh")));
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
    auto controls = new QHBoxLayout;
    mPlayButton->setObjectName(QStringLiteral("playPauseButton"));
    connect(mPlayButton, &QToolButton::clicked, this, &VideoPane::togglePlayback);
    controls->addWidget(mPlayButton);
    mSeekSlider->setObjectName(QStringLiteral("seekSlider"));
    mSeekSlider->setRange(0, 10000);
    mSeekSlider->setEnabled(false);
    mSeekSlider->setFocusPolicy(Qt::StrongFocus);
    mSeekSlider->setMouseTracking(true);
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
    controls->addWidget(mSeekSlider, 1);
    mTime->setAlignment(Qt::AlignRight);
    mTime->setMinimumWidth(mTime->fontMetrics().horizontalAdvance(QStringLiteral("00:00 / 00:00")));
    controls->addWidget(mTime);
    layout->addLayout(controls);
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
void VideoPane::setPlaylist(const QList<QUrl> &urls, int index)
{
    if (urls.isEmpty())
        return;
    mPlaylist = urls;
    loadTrack(qBound(0, index, int(mPlaylist.size()) - 1));
    Q_EMIT playlistChanged();
}
void VideoPane::appendUrls(const QList<QUrl> &urls)
{
    if (urls.isEmpty())
        return;
    mPlaylist.append(urls);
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
    return mCurrentIndex > 0 || (mRepeatMode == RepeatPlaylist && !mPlaylist.isEmpty());
}
bool VideoPane::canGoNext() const
{
    return mCurrentIndex + 1 < mPlaylist.size() || (mRepeatMode == RepeatPlaylist && !mPlaylist.isEmpty());
}
void VideoPane::previousTrack()
{
    if (canGoPrevious())
        loadTrack(mCurrentIndex > 0 ? mCurrentIndex - 1 : int(mPlaylist.size()) - 1);
}
void VideoPane::nextTrack()
{
    if (canGoNext())
        loadTrack((mCurrentIndex + 1) % mPlaylist.size());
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
    if (mRepeatMode == mode)
        return;
    mRepeatMode = mode;
    updateState();
    Q_EMIT playlistChanged();
}
void VideoPane::cycleRepeatMode()
{
    setRepeatMode(mRepeatMode == NoRepeat ? RepeatOne : mRepeatMode == RepeatOne ? RepeatPlaylist : NoRepeat);
}
void VideoPane::handleEndOfMedia()
{
    if (!mIntent || mSuspended)
        return;
    if (mRepeatMode == RepeatOne)
        loadTrack(mCurrentIndex);
    else if (mCurrentIndex + 1 < mPlaylist.size())
        loadTrack(mCurrentIndex + 1);
    else if (mRepeatMode == RepeatPlaylist)
        loadTrack(0);
    else
        setPlaybackIntent(false);
}
void VideoPane::removeTrack(int index)
{
    if (index < 0 || index >= mPlaylist.size())
        return;
    if (mPlaylist.size() == 1) {
        Q_EMIT closeRequested();
        return;
    }
    mPlaylist.removeAt(index);
    if (index == mCurrentIndex)
        loadTrack(qMin(index, int(mPlaylist.size()) - 1));
    else {
        if (index < mCurrentIndex)
            --mCurrentIndex;
        updateState();
    }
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
    panel->setWindowTitle(i18n("Pane %1 playlist", mPaneNumber));
    panel->setSizeGripEnabled(true);
    const QSize available = screen()->availableGeometry().size();
    panel->setMinimumSize(qMin(360, available.width()), qMin(300, available.height()));
    panel->resize(qMin(620, available.width()), qMin(560, available.height()));
    auto layout = new QVBoxLayout(panel);
    auto current = new KSqueezedTextLabel(panel);
    current->setTextFormat(Qt::PlainText);
    current->setTextElideMode(Qt::ElideMiddle);
    current->setMinimumWidth(0);
    current->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(current);
    auto transport = new QHBoxLayout;
    auto previous = new QPushButton(QIcon::fromTheme(QStringLiteral("media-skip-backward")), i18n("Previous"), panel);
    previous->setObjectName(QStringLiteral("playlistPrevious"));
    auto next = new QPushButton(QIcon::fromTheme(QStringLiteral("media-skip-forward")), i18n("Next"), panel);
    next->setObjectName(QStringLiteral("playlistNext"));
    auto repeat = new QComboBox(panel);
    repeat->setObjectName(QStringLiteral("playlistRepeat"));
    repeat->setAccessibleName(i18n("Repeat mode"));
    repeat->addItem(i18n("Don't loop"), int(NoRepeat));
    repeat->addItem(i18n("Loop current video"), int(RepeatOne));
    repeat->addItem(i18n("Loop playlist"), int(RepeatPlaylist));
    transport->addWidget(previous);
    transport->addWidget(next);
    transport->addWidget(repeat, 1);
    layout->addLayout(transport);
    auto filter = new QLineEdit(panel);
    filter->setObjectName(QStringLiteral("playlistFilter"));
    filter->setPlaceholderText(i18n("Find in playlist…"));
    filter->setAccessibleName(i18n("Find in playlist"));
    filter->setClearButtonEnabled(true);
    layout->addWidget(filter);
    auto list = new QListWidget(panel);
    list->setObjectName(QStringLiteral("playlistTracks"));
    list->setAccessibleName(i18n("Playlist videos"));
    list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    list->setUniformItemSizes(true);
    list->setTextElideMode(Qt::ElideMiddle);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setMinimumSize(0, 0);
    layout->addWidget(list, 1);
    auto count = new QLabel(panel);
    count->setTextFormat(Qt::PlainText);
    layout->addWidget(count);
    auto commands = new QHBoxLayout;
    auto activate = new QPushButton(i18n("Switch to selected"), panel);
    activate->setObjectName(QStringLiteral("playlistActivate"));
    activate->setToolTip(i18n("Switch tracks, keeping this pane's playing or paused state. Double-click or press Enter in the list."));
    auto locate = new QPushButton(i18n("Show current"), panel);
    locate->setObjectName(QStringLiteral("playlistLocateCurrent"));
    commands->addWidget(activate);
    commands->addWidget(locate);
    commands->addStretch();
    layout->addLayout(commands);
    auto footer = new QHBoxLayout;
    auto remove = new QPushButton(QIcon::fromTheme(QStringLiteral("list-remove")), i18n("Remove selected"), panel);
    remove->setObjectName(QStringLiteral("playlistRemove"));
    remove->setToolTip(i18n("Remove selected queue entries. Files stay on disk. Removing the final entry closes this pane; wall Undo restores it."));
    footer->addWidget(remove);
    footer->addStretch();
    auto close = new QDialogButtonBox(QDialogButtonBox::Close, panel);
    footer->addWidget(close);
    layout->addLayout(footer);
    for (auto button : panel->findChildren<QPushButton *>())
        button->setAutoDefault(false);
    const auto updateSelection = [list, activate, remove] {
        int selected = 0;
        for (auto item : list->selectedItems())
            if (!item->isHidden())
                ++selected;
        activate->setEnabled(selected == 1);
        remove->setEnabled(selected > 0);
    };
    const auto applyFilter = [list, filter, count, updateSelection] {
        int visible = 0;
        for (int row = 0; row < list->count(); ++row) {
            auto item = list->item(row);
            const bool matches = item->toolTip().contains(filter->text(), Qt::CaseInsensitive);
            item->setHidden(!matches);
            if (!matches)
                item->setSelected(false);
            visible += matches;
        }
        count->setText(visible == 0 ? i18n("No matching videos") : i18n("%1 of %2 videos", visible, list->count()));
        updateSelection();
    };
    const auto refresh = [this, panel, list, current, previous, next, repeat, applyFilter] {
        const int scroll = list->verticalScrollBar()->value();
        const int focusedRow = list->currentRow();
        QList<int> selected;
        for (auto item : list->selectedItems())
            selected.append(item->data(Qt::UserRole).toInt());
        const QSignalBlocker blockList(list);
        list->clear();
        for (int index = 0; index < mPlaylist.size(); ++index) {
            const QUrl &url = mPlaylist[index];
            const QString name = url.fileName().isEmpty() ? url.toDisplayString() : url.fileName();
            auto item = new QListWidgetItem(i18n("%1. %2", index + 1, name), list);
            item->setData(Qt::UserRole, index);
            item->setToolTip(url.toDisplayString());
            if (index == mCurrentIndex) {
                item->setIcon(QIcon::fromTheme(QStringLiteral("media-playback-start")));
                auto font = item->font();
                font.setBold(true);
                item->setFont(font);
                item->setData(Qt::AccessibleTextRole, i18n("Current video: %1", item->text()));
            }
        }
        if (focusedRow >= 0)
            list->setCurrentRow(qMin(focusedRow, list->count() - 1), QItemSelectionModel::NoUpdate);
        for (int row : selected)
            if (row < list->count())
                list->item(row)->setSelected(true);
        applyFilter();
        list->verticalScrollBar()->setValue(scroll);
        panel->setWindowTitle(i18n("Pane %1 playlist", mPaneNumber));
        const QString description = i18n("Current: %1 of %2 — %3", mCurrentIndex + 1, mPlaylist.size(), mUrl.fileName());
        current->setText(description);
        current->setToolTip(mUrl.toDisplayString());
        current->setAccessibleName(description);
        previous->setEnabled(canGoPrevious());
        next->setEnabled(canGoNext());
        const QSignalBlocker blockRepeat(repeat);
        repeat->setCurrentIndex(repeat->findData(int(mRepeatMode)));
    };
    const auto locateCurrent = [this, list, filter] {
        filter->clear();
        list->setCurrentRow(mCurrentIndex, QItemSelectionModel::ClearAndSelect);
        list->scrollToItem(list->currentItem(), QAbstractItemView::PositionAtCenter);
        list->setFocus();
    };
    const auto activateSelected = [this, list] {
        auto selected = list->selectedItems();
        selected.removeIf([](QListWidgetItem *item) {
            return item->isHidden();
        });
        if (selected.size() == 1)
            selectTrack(selected.first()->data(Qt::UserRole).toInt());
    };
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
    for (const auto key : {Qt::Key_Return, Qt::Key_Enter}) {
        auto activateKey = new QShortcut(QKeySequence(key), list);
        activateKey->setContext(Qt::WidgetShortcut);
        connect(activateKey, &QShortcut::activated, panel, activateSelected);
    }
    connect(activate, &QPushButton::clicked, panel, activateSelected);
    connect(locate, &QPushButton::clicked, panel, locateCurrent);
    connect(previous, &QPushButton::clicked, this, &VideoPane::previousTrack);
    connect(next, &QPushButton::clicked, this, &VideoPane::nextTrack);
    connect(repeat, &QComboBox::activated, panel, [this, repeat](int index) {
        setRepeatMode(static_cast<RepeatMode>(repeat->itemData(index).toInt()));
    });
    connect(remove, &QPushButton::clicked, panel, [this, list] {
        QList<int> selected;
        for (auto item : list->selectedItems())
            if (!item->isHidden())
                selected.append(item->data(Qt::UserRole).toInt());
        if (selected.size() == mPlaylist.size()) {
            // Preserve the whole queue in the wall's close/Undo snapshot.
            Q_EMIT closeRequested();
            return;
        }
        std::sort(selected.begin(), selected.end(), std::greater<int>());
        QPointer<VideoPane> alive(this);
        for (int index : selected) {
            if (!alive)
                break;
            alive->removeTrack(index);
        }
    });
    connect(close, &QDialogButtonBox::rejected, panel, &QDialog::close);
    connect(this, &VideoPane::playlistChanged, panel, refresh);
    connect(this, &VideoPane::currentTrackChanged, panel, refresh);
    auto find = new QShortcut(QKeySequence::Find, panel);
    connect(find, &QShortcut::activated, filter, qOverload<>(&QWidget::setFocus));
    refresh();
    locateCurrent();
    panel->show();
    panel->raise();
    panel->activateWindow();
    filter->setFocus();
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
    mAudioButton->setToolButtonStyle(width() < 360 ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    mPlayButton->setToolButtonStyle(width() < 360 ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    // The playlist menu retains navigation at narrow widths.
    mPreviousButton->setVisible(width() >= 420 && mPlaylist.size() > 1);
    mNextButton->setVisible(width() >= 420 && mPlaylist.size() > 1);
    mPlaylistButton->setToolButtonStyle(width() < 320 ? Qt::ToolButtonTextOnly : Qt::ToolButtonTextBesideIcon);
}
void VideoPane::updateState()
{
    const QString identity = i18n("Pane %1: %2", mPaneNumber, mUrl.fileName());
    const QString state = stateDescription();
    const QString repeat = mRepeatMode == RepeatOne ? i18n("Loop current video") : mRepeatMode == RepeatPlaylist ? i18n("Loop playlist") : i18n("No repeat");
    mPlaylistButton->setText(QStringLiteral("%1/%2").arg(mCurrentIndex + 1).arg(mPlaylist.size()));
    mPlaylistButton->setIcon(QIcon::fromTheme(mRepeatMode == RepeatOne            ? QStringLiteral("media-playlist-repeat-song")
                                                  : mRepeatMode == RepeatPlaylist ? QStringLiteral("media-playlist-repeat")
                                                                                  : QStringLiteral("view-media-playlist")));
    mPlaylistButton->setToolTip(i18n("Playlist — %1 — Video %2 of %3 — %4", identity, mCurrentIndex + 1, mPlaylist.size(), repeat));
    mPlaylistButton->setAccessibleName(mPlaylistButton->toolTip());
    mPreviousButton->setToolTip(i18n("Previous video — %1", identity));
    mPreviousButton->setAccessibleName(mPreviousButton->toolTip());
    mNextButton->setToolTip(i18n("Next video — %1", identity));
    mNextButton->setAccessibleName(mNextButton->toolTip());
    mPreviousButton->setEnabled(canGoPrevious());
    mNextButton->setEnabled(canGoNext());
    const bool playing = mPlayer->playbackState() == QMediaPlayer::PlayingState;
    mPlayButton->setIcon(QIcon::fromTheme(playing ? QStringLiteral("media-playback-pause") : QStringLiteral("media-playback-start")));
    mPlayButton->setText(mFailed                                                                                                       ? i18n("Failed")
                             : mPlayer->mediaStatus() == QMediaPlayer::NoMedia || mPlayer->mediaStatus() == QMediaPlayer::LoadingMedia ? i18n("Loading")
                             : mSuspended && mIntent                                                                                   ? i18n("Will resume")
                             : playing                                                                                                 ? i18n("Pause")
                             : mPlayer->mediaStatus() == QMediaPlayer::EndOfMedia                                                      ? i18n("Replay")
                                                                                                                                       : i18n("Paused"));
    const QString action = mSuspended && mIntent ? i18n("Keep paused") : playing ? i18n("Pause") : i18n("Play");
    mPlayButton->setToolTip(identity + QStringLiteral(" — ") + state + QStringLiteral(" — ") + action);
    mPlayButton->setAccessibleName(identity + QStringLiteral(" — ") + action);
    mPlayButton->setEnabled(!mFailed);
    mAudioButton->setChecked(mSelected);
    mAudioButton->setText(mSelected ? i18n("Source") : i18n("Listen"));
    mAudioButton->setIcon(QIcon::fromTheme(mSelected && !mWallMuted ? QStringLiteral("audio-volume-high") : QStringLiteral("audio-volume-muted")));
    mAudioButton->setToolTip(i18n("Choose audio source — %1 — %2", identity, state));
    mAudioButton->setAccessibleName(mAudioButton->toolTip());
    mCloseButton->setToolTip(i18n("Close %1", identity));
    mCloseButton->setAccessibleName(mCloseButton->toolTip());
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
    setPlaybackIntent(mSuspended ? !mIntent : mPlayer->playbackState() != QMediaPlayer::PlayingState);
}
void VideoPane::seek()
{
    if (mSeekSlider->isEnabled())
        mPlayer->setPosition(qRound64(mPlayer->duration() * (mSeekSlider->value() / 10000.0)));
}
void VideoPane::updateTime()
{
    const bool loading = mPlayer->mediaStatus() == QMediaPlayer::NoMedia || mPlayer->mediaStatus() == QMediaPlayer::LoadingMedia;
    mTime->setText(mFailed                       ? i18n("Failed")
                       : loading                 ? i18n("Loading")
                       : mPlayer->duration() > 0 ? QStringLiteral("%1 / %2").arg(timestamp(mPlayer->position()), timestamp(mPlayer->duration()))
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
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(border, 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 3, 3);
    // Focus has its own shape cue; moving through controls never chooses sound.
    if (auto focus = QApplication::focusWidget(); focus && isAncestorOf(focus)) {
        QColor focusColor = palette().color(QPalette::WindowText);
        focusColor.setAlpha(255);
        painter.setPen(QPen(focusColor, 1, Qt::DashLine));
        painter.drawRect(QRectF(rect()).adjusted(3, 3, -3, -3));
    }
}
void VideoPane::resizeEvent(QResizeEvent *event)
{
    QFrame::resizeEvent(event);
    updateTitle();
}
void VideoPane::dragEnterEvent(QDragEnterEvent *event)
{
    event->ignore();
    if (hasVideoUrls(event->mimeData()))
        event->acceptProposedAction();
}
void VideoPane::dragMoveEvent(QDragMoveEvent *event)
{
    event->ignore();
    if (hasVideoUrls(event->mimeData()))
        event->acceptProposedAction();
}
void VideoPane::dropEvent(QDropEvent *event)
{
    event->ignore();
    if (hasVideoUrls(event->mimeData())) {
        Q_EMIT urlsDropped(event->mimeData()->urls());
        event->acceptProposedAction();
    }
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
    if (watched == mVideo) {
        if (event->type() == QEvent::MouseButtonPress && static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
            Q_EMIT audioRequested();
        else if (event->type() == QEvent::ContextMenu) {
            auto context = static_cast<QContextMenuEvent *>(event);
            Q_EMIT contextMenuRequested(context->globalPos());
            return true;
        } else if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Space
                   && static_cast<QKeyEvent *>(event)->modifiers() == Qt::NoModifier) {
            togglePlayback();
            return true;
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
