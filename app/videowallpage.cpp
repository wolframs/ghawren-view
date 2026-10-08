/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "videowallpage.h"
#include "videopane.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <KSqueezedTextLabel>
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
#include <QLabel>
#include <QMediaPlayer>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStyle>
#include <QStyleOptionToolButton>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVideoWidget>
#include <algorithm>
#include <functional>

#include <KLocalizedString>
#include <lib/mimetypeutils.h>
#include <utility>

namespace Gwenview
{
namespace
{
bool canTryVideoUrl(const QUrl &url)
{
    const auto kind = MimeTypeUtils::urlKind(url);
    if (kind == MimeTypeUtils::KIND_VIDEO)
        return true;
    // Extensionless HTTP media cannot be classified reliably before loading.
    // Let the media backend report an error instead of guessing from the URL.
    if (url.scheme() != QLatin1String("https") && url.scheme() != QLatin1String("http"))
        return false;
    const auto extensionType = QMimeDatabase().mimeTypeForFile(url.path(), QMimeDatabase::MatchExtension);
    return extensionType.isDefault() || extensionType.name().startsWith(QLatin1String("video/"));
}

class WallDropTarget : public QWidget
{
public:
    std::function<int()> room;
    std::function<void(const QList<QUrl> &)> add;
    explicit WallDropTarget(QWidget *parent)
        : QWidget(parent)
    {
        setAcceptDrops(true);
    }

protected:
    void dragEnterEvent(QDragEnterEvent *event) override
    {
        if (!room || room() <= 0)
            return;
        for (const auto &url : event->mimeData()->urls())
            if (canTryVideoUrl(url)) {
                event->acceptProposedAction();
                return;
            }
    }
    void dropEvent(QDropEvent *event) override
    {
        if (!room || room() <= 0)
            return;
        for (const auto &url : event->mimeData()->urls())
            if (canTryVideoUrl(url)) {
                add(event->mimeData()->urls());
                event->acceptProposedAction();
                return;
            }
    }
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
}

VideoWallPage::VideoWallPage(QWidget *parent)
    : QWidget(parent)
    , mSplitter(new QSplitter(Qt::Horizontal, this))
    , mWall(new VideoWallBackground(mSplitter))
    , mGrid(new QGridLayout)
    , mMessage(new KSqueezedTextLabel(mWall))
    , mStatus(new KSqueezedTextLabel(mWall))
    , mAddButton(new QToolButton(mWall))
    , mPauseButton(new QToolButton(mWall))
    , mClearButton(new QToolButton(mWall))
    , mMuteButton(new QToolButton(mWall))
    , mUndoButton(new QToolButton(mWall))
    , mRestoreGridButton(new QToolButton(mWall))
    , mFocusButton(new QToolButton(mWall))
    , mWallMenu(new QMenu(this))
    , mVacant(new WallDropTarget(mWall))
    , mRestoreSessionButton(new QPushButton(mVacant))
    , mVolume(new QSlider(Qt::Horizontal, mWall))
    , mNoticeTimer(new QTimer(this))
    , mSaveTimer(new QTimer(this))
{
    setObjectName(QStringLiteral("videoWallPage"));
    setAcceptDrops(true);
    mWall->installEventFilter(this);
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
                                  entry.readEntry("Fill", false)});
    }
    mMuted = config.readEntry("Muted", false);
    mBrowserVisible = config.readEntry("BrowserVisible", true);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(mSplitter);
    mSplitter->setChildrenCollapsible(false);
    connect(mSplitter, &QSplitter::splitterMoved, this, [this] {
        saveSplitter();
    });
    auto wallLayout = new QVBoxLayout(mWall);
    wallLayout->setContentsMargins(8, 8, 8, 8);
    auto header = new QHBoxLayout;
    mStatus->setMinimumWidth(0);
    mStatus->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    mStatus->setTextFormat(Qt::PlainText);
    mStatus->setWordWrap(false);
    mStatus->setTextElideMode(Qt::ElideRight);
    header->addWidget(mStatus, 1);
    auto button = [header](QToolButton *b, const QString &text, const QString &icon) {
        b->setText(text);
        b->setIcon(QIcon::fromTheme(icon));
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        header->addWidget(b);
    };
    mAddButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    header->addWidget(mAddButton);
    button(mPauseButton, i18n("Pause all"), QStringLiteral("media-playback-pause"));
    mPauseButton->setObjectName(QStringLiteral("pauseAllButton"));
    connect(mPauseButton, &QToolButton::clicked, this, &VideoWallPage::togglePauseAll);
    button(mMuteButton, i18n("Mute wall"), QStringLiteral("audio-volume-muted"));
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
    button(mUndoButton, i18n("Undo"), QStringLiteral("edit-undo"));
    connect(mUndoButton, &QToolButton::clicked, this, &VideoWallPage::undo);
    // Destructive scope is deliberately separated from transport.
    auto more = new QToolButton(mWall);
    more->setIcon(QIcon::fromTheme(QStringLiteral("overflow-menu")));
    more->setText(i18n("More"));
    if (more->icon().isNull())
        more->setToolButtonStyle(Qt::ToolButtonTextOnly);
    more->setToolTip(i18n("Wall actions"));
    auto menu = mWallMenu;
    auto clearAction = menu->addAction(i18n("Clear wall"), this, &VideoWallPage::clear);
    mActions.insert(QStringLiteral("clearFallback"), clearAction);
    mDetailsAction = menu->addAction(i18n("Wall status and notice details"), this, [this] {
        QMessageBox::information(this, i18n("Wall details"), mStatus->toolTip() + QStringLiteral("\n\n") + mMessage->toolTip());
    });
    more->setMenu(menu);
    more->setPopupMode(QToolButton::InstantPopup);
    header->addWidget(more);
    button(mRestoreGridButton, i18n("Restore grid"), QStringLiteral("view-grid"));
    connect(mRestoreGridButton, &QToolButton::clicked, this, &VideoWallPage::restoreGrid);
    mRestoreGridButton->hide();
    header->addWidget(mFocusButton);
    mFocusButton->hide();
    connect(mFocusButton, &QToolButton::toggled, this, [this] {
        updateHeader();
    });
    mClearButton->hide();
    wallLayout->addLayout(header);
    // This row always occupies the same height, including when no notice is active.
    mMessage->setTextFormat(Qt::PlainText);
    mMessage->setWordWrap(false);
    mMessage->setTextElideMode(Qt::ElideRight);
    mMessage->setMinimumWidth(0);
    mMessage->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    mMessage->setFixedHeight(mMessage->fontMetrics().height() + 4);
    wallLayout->addWidget(mMessage);
    mNoticeTimer->setSingleShot(true);
    connect(mNoticeTimer, &QTimer::timeout, this, [this] {
        mMessage->clear();
        mMessage->setToolTip(QString());
        mMessage->setAccessibleName(QString());
    });
    auto vacantLayout = new QVBoxLayout(mVacant);
    auto hint = new QLabel(i18n("Drop videos here to create a playlist\nDrop onto a pane to append. Add selected creates separate panes."), mVacant);
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    vacantLayout->addStretch();
    vacantLayout->addWidget(hint);
    mRestoreSessionButton->setText(i18n("Restore last wall (paused)"));
    connect(mRestoreSessionButton, &QPushButton::clicked, this, &VideoWallPage::restoreSession);
    vacantLayout->addWidget(mRestoreSessionButton, 0, Qt::AlignCenter);
    vacantLayout->addStretch();
    auto dropTarget = static_cast<WallDropTarget *>(mVacant);
    dropTarget->room = [this] {
        return MaxPaneCount - int(mPanes.size());
    };
    dropTarget->add = [this](const QList<QUrl> &urls) {
        addPlaylist(urls);
    };
    mGrid->setSpacing(8);
    wallLayout->addLayout(mGrid, 1);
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
}
VideoWallPage::~VideoWallPage()
{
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
    mAddButton->setDefaultAction(action);
    const auto updateHint = [this, action] {
        if (auto hint = mVacant->findChild<QLabel *>()) {
            const QString shortcut = action->shortcut().toString(QKeySequence::NativeText);
            hint->setText(shortcut.isEmpty() ? i18n("Drop videos here to create a playlist\nDrop onto a pane to append. Add selected creates separate panes.")
                                             : i18n("Drop videos here to create a playlist\nDrop onto a pane to append. %1 adds separate panes.", shortcut));
        }
    };
    connect(action, &QAction::changed, this, updateHint);
    updateHint();
}
void VideoWallPage::setAction(const QString &key, QAction *action)
{
    mActions.insert(key, action);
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
        action->setToolTip(i18n("Undo last close, clear or replacement"));
        mUndoButton->setDefaultAction(action);
        connect(action, &QAction::triggered, this, &VideoWallPage::undo);
    } else if (key == QStringLiteral("wall_restore_session")) {
        mWallMenu->addAction(action);
        connect(action, &QAction::triggered, this, &VideoWallPage::restoreSession);
    }
    if (key == QStringLiteral("wall_focus_view")) {
        mFocusButton->setDefaultAction(action);
        mFocusButton->show();
        mWallMenu->addAction(action);
    } else if (key == QStringLiteral("wall_enlarge"))
        mWallMenu->addAction(action);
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
    connect(pane, &VideoPane::urlsDropped, this, [this, pane](const QList<QUrl> &urls) {
        appendToPane(pane, urls);
    });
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
void VideoWallPage::addPlaylist(const QList<QUrl> &urls)
{
    QList<QUrl> valid;
    for (const auto &url : urls)
        if (canTryVideoUrl(url))
            valid.append(url);
    if (valid.isEmpty()) {
        notice(i18n("No supported videos in this selection."));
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
    QString message = i18np("Created a playlist with %1 video.", "Created a playlist with %1 videos.", valid.size());
    const int skipped = int(urls.size() - valid.size());
    if (skipped)
        message += QLatin1Char(' ') + i18np("Skipped %1 unsupported file.", "Skipped %1 unsupported files.", skipped);
    notice(message);
    scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
}
void VideoWallPage::appendToPane(VideoPane *pane, const QList<QUrl> &urls)
{
    if (!pane || !mPanes.contains(pane))
        return;
    QList<QUrl> valid;
    for (const auto &url : urls)
        if (canTryVideoUrl(url))
            valid.append(url);
    if (valid.isEmpty()) {
        notice(i18n("No supported videos in this selection."));
        return;
    }
    pane->appendUrls(valid);
    QString message = i18np("Appended %1 video to pane %2.", "Appended %1 videos to pane %2.", valid.size(), mPanes.indexOf(pane) + 1);
    const int skipped = int(urls.size() - valid.size());
    if (skipped)
        message += QLatin1Char(' ') + i18np("Skipped %1 unsupported file.", "Skipped %1 unsupported files.", skipped);
    notice(message);
    scheduleSessionSave();
}
void VideoWallPage::addUrls(const QList<QUrl> &urls)
{
    int added = 0, skipped = 0, overflow = 0;
    for (const auto &url : urls) {
        if (!canTryVideoUrl(url)) {
            ++skipped;
            continue;
        }
        if (mPanes.size() >= MaxPaneCount) {
            ++overflow;
            continue;
        }
        auto pane = createPane(url, true);
        ++added;
        if (!mAudioPane)
            selectAudio(pane, false);
    }
    updateLayout();
    QStringList result;
    if (added)
        result << i18np("Added %1 video.", "Added %1 videos.", added);
    if (skipped)
        result << i18np("Skipped %1 unsupported file.", "Skipped %1 unsupported files.", skipped);
    if (overflow)
        result << i18np("No room for %1 video.", "No room for %1 videos.", overflow);
    result << i18np("%1 space left.", "%1 spaces left.", MaxPaneCount - mPanes.size());
    notice(result.join(QLatin1Char(' ')));
    if (added)
        scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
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
            pane->property("wallFill").toBool()};
}
void VideoWallPage::clear()
{
    if (mPanes.isEmpty())
        return;
    mUndoReplacement = nullptr;
    mUndo.clear();
    for (auto pane : std::as_const(mPanes))
        mUndo.append(snapshot(pane));
    mUndoAudioRevision = mAudioRevision;
    const auto panes = mPanes;
    mPanes.clear();
    mAudioPane = nullptr;
    Q_EMIT audioSourceChanged(nullptr);
    for (auto pane : panes) {
        pane->stop();
        delete pane;
    }
    updateLayout();
    notice(i18n("Wall cleared. Undo restores the videos."));
    scheduleSessionSave();
    Q_EMIT paneCountChanged(0);
}
void VideoWallPage::removePane(VideoPane *pane)
{
    int index = mPanes.indexOf(pane);
    if (index < 0)
        return;
    mUndoReplacement = nullptr;
    mUndo = {snapshot(pane)};
    mUndoAudioRevision = mAudioRevision;
    bool selected = pane == mAudioPane;
    mPanes.removeAt(index);
    if (selected) {
        mAudioPane = nullptr;
        Q_EMIT audioSourceChanged(nullptr);
    }
    pane->stop();
    delete pane;
    if (selected)
        selectAudio(mPanes.isEmpty() ? nullptr : mPanes[qMin(index, int(mPanes.size()) - 1)], false);
    updateLayout();
    notice(i18n("Pane closed. Undo restores it."));
    scheduleSessionSave();
    Q_EMIT paneCountChanged(mPanes.size());
}
void VideoWallPage::undo()
{
    if (mUndo.isEmpty())
        return;
    if (mPanes.size() + mUndo.size() - (mUndoReplacement ? 1 : 0) > MaxPaneCount) {
        notice(i18n("Undo needs %1 free spaces. Closing or clearing creates a new Undo snapshot.", mUndo.size()));
        return;
    }
    const auto entries = mUndo;
    mUndo.clear();
    VideoPane *source = nullptr;
    bool replacementWasSelected = false;
    if (mUndoReplacement) {
        VideoPane *replacement = mUndoReplacement;
        replacementWasSelected = replacement == mAudioPane;
        mPanes.removeOne(replacement);
        if (replacementWasSelected) {
            mAudioPane = nullptr;
            Q_EMIT audioSourceChanged(nullptr);
        }
        replacement->stop();
        delete replacement;
        mUndoReplacement = nullptr;
    }
    for (const auto &entry : entries) {
        auto pane = createPane(entry.playlist.at(entry.currentIndex), false);
        pane->setPlaylist(entry.playlist, entry.currentIndex);
        mPanes.removeOne(pane);
        mPanes.insert(qBound(0, entry.slot, int(mPanes.size())), pane);
        pane->restorePlayback(entry.position, entry.playing, entry.repeatMode == int(VideoPane::RepeatOne) ? QMediaPlayer::Infinite : 1, entry.rate);
        pane->setRepeatMode(static_cast<VideoPane::RepeatMode>(entry.repeatMode));
        setFill(pane, entry.fill);
        if (entry.selected || replacementWasSelected)
            source = pane;
    }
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
void VideoWallPage::notice(const QString &text)
{
    mMessage->setText(text);
    mMessage->setToolTip(text);
    mMessage->setAccessibleName(text);
    mNoticeTimer->start(8000);
}
void VideoWallPage::updateStatus()
{
    QString text = i18n("%1/%2 panes", mPanes.size(), MaxPaneCount);
    if (mAudioPane)
        text += i18n(" · Source %1: %2 · %3", mPanes.indexOf(mAudioPane) + 1, mAudioPane->url().fileName(), mAudioPane->stateDescription());
    if (mMuted)
        text += i18n(" · Wall muted");
    if (mSuspended)
        text += i18n(" · Resume available");
    mStatus->setText(text);
    mStatus->setToolTip(text);
    mStatus->setAccessibleName(text);
    auto pause = mActions.value(QStringLiteral("wall_pause_all"));
    const QString label = mSuspended ? i18n("Resume wall") : i18n("Pause all");
    if (pause) {
        pause->setText(label);
        pause->setEnabled(mActive && !mPanes.isEmpty());
        pause->setIcon(QIcon::fromTheme(mSuspended ? QStringLiteral("media-playback-start") : QStringLiteral("media-playback-pause")));
    } else {
        mPauseButton->setText(label);
        mPauseButton->setEnabled(mActive && !mPanes.isEmpty());
    }
    mUndoButton->setEnabled(mActive && !mUndo.isEmpty());
    if (auto a = mActions.value(QStringLiteral("wall_undo")))
        a->setEnabled(mActive && !mUndo.isEmpty());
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
void VideoWallPage::updateHeader()
{
    // Measure the expanded header, independently of its current style, so
    // fonts, translations and the user's widget theme set the compact point.
    // Reserve room for pane count/source text before optional button labels.
    int expandedWidth = 160 + 90 + 16;
    int spacing = mWall->style()->pixelMetric(QStyle::PM_LayoutHorizontalSpacing);
    if (spacing < 0)
        spacing = 6;
    int visibleControls = 1; // volume
    for (auto button : mWall->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (button->isHidden())
            continue;
        ++visibleControls;
        if (button != mAddButton && button != mPauseButton && button != mMuteButton && button != mUndoButton && button != mRestoreGridButton
            && button != mFocusButton) {
            expandedWidth += button->sizeHint().width();
            continue;
        }
        QStyleOptionToolButton option;
        option.initFrom(button);
        option.toolButtonStyle = Qt::ToolButtonTextBesideIcon;
        option.icon = button->icon();
        option.iconSize = button->iconSize();
        option.text = button->text();
        QString text = option.text;
        text.remove(QLatin1Char('&'));
        int width = button->fontMetrics().horizontalAdvance(text);
        if (!option.icon.isNull())
            width += option.iconSize.width() + 4;
        const QSize content(width, qMax(button->fontMetrics().height(), option.iconSize.height()));
        expandedWidth += button->style()->sizeFromContents(QStyle::CT_ToolButton, &option, content, button).width();
    }
    expandedWidth += visibleControls * spacing;
    const bool compact = mWall->width() < expandedWidth;
    for (auto button : {mPauseButton, mMuteButton, mUndoButton, mRestoreGridButton})
        button->setToolButtonStyle(compact && !button->icon().isNull() ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextBesideIcon);
    // Add stays named even when the user's theme has no corresponding icon.
    mAddButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    mVolume->setFixedWidth(compact ? 60 : 90);
    mFocusButton->setToolButtonStyle(mFocusButton->isChecked() || !compact || mFocusButton->icon().isNull() ? Qt::ToolButtonTextBesideIcon
                                                                                                            : Qt::ToolButtonIconOnly);
}
void VideoWallPage::dragEnterEvent(QDragEnterEvent *event)
{
    if (mPanes.size() >= MaxPaneCount)
        return;
    for (const auto &url : event->mimeData()->urls())
        if (canTryVideoUrl(url)) {
            event->acceptProposedAction();
            notice(i18n("Drop to create a playlist · %1 spaces left", MaxPaneCount - mPanes.size()));
            return;
        }
}
void VideoWallPage::dropEvent(QDropEvent *event)
{
    if (mPanes.size() >= MaxPaneCount)
        return;
    QList<QUrl> valid;
    for (const auto &url : event->mimeData()->urls())
        if (canTryVideoUrl(url))
            valid.append(url);
    if (!valid.isEmpty()) {
        addPlaylist(event->mimeData()->urls());
        event->acceptProposedAction();
    }
}
void VideoWallPage::showPaneMenu(VideoPane *pane, const QPoint &point)
{
    QPointer<VideoPane> target(pane);
    QMenu menu(this);
    auto folder = menu.addAction(pane->url().adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash).toDisplayString());
    folder->setEnabled(false);
    menu.addAction(i18n("Show in browser"), this, [this, target] {
        if (target)
            Q_EMIT showInBrowserRequested(target->url());
    });
    menu.addAction(i18n("Copy location"), this, [target] {
        if (target)
            QApplication::clipboard()->setText(target->url().isLocalFile() ? target->url().toLocalFile() : target->url().toString());
    });
    menu.addAction(i18n("Open in View (pauses wall)"), this, [this, target] {
        if (target)
            Q_EMIT openInViewRequested(target->url());
    });
    menu.addSeparator();
    menu.addAction(mEnlargedPane == pane ? i18n("Restore grid") : i18n("Enlarge this pane"), this, [this, target] {
        if (target)
            toggleEnlargedPane(mPanes.indexOf(target) + 1);
    });
    auto fill = menu.addAction(i18n("Fill pane (crops edges)"));
    fill->setCheckable(true);
    fill->setChecked(pane->property("wallFill").toBool());
    connect(fill, &QAction::toggled, this, [this, target](bool enabled) {
        if (target) {
            setFill(target, enabled);
            scheduleSessionSave();
        }
    });
    menu.addAction(i18n("Restart"), this, [target] {
        if (target) {
            target->player()->setPosition(0);
            target->setPlaybackIntent(true);
        }
    });
    menu.addAction(i18n("Playlist…"), this, [target] {
        if (target)
            target->showPlaylist();
    });
    auto previous = menu.addAction(i18n("Previous video"), this, [target] {
        if (target)
            target->previousTrack();
    });
    previous->setEnabled(pane->canGoPrevious());
    auto next = menu.addAction(i18n("Next video"), this, [target] {
        if (target)
            target->nextTrack();
    });
    next->setEnabled(pane->canGoNext());
    auto repeat = menu.addMenu(i18n("Repeat"));
    auto repeatGroup = new QActionGroup(repeat);
    repeatGroup->setExclusive(true);
    const QList<QPair<VideoPane::RepeatMode, QString>> repeatModes = {
        {VideoPane::NoRepeat, i18n("Don't loop")},
        {VideoPane::RepeatOne, i18n("Loop current video")},
        {VideoPane::RepeatPlaylist, i18n("Loop playlist")},
    };
    for (const auto &mode : repeatModes) {
        auto action = repeat->addAction(mode.second);
        action->setCheckable(true);
        action->setChecked(pane->repeatMode() == mode.first);
        repeatGroup->addAction(action);
        connect(action, &QAction::triggered, this, [target, value = mode.first] {
            if (target)
                target->setRepeatMode(value);
        });
    }
    auto speed = menu.addMenu(i18n("Playback speed"));
    for (qreal rate : {0.5, 1.0, 1.5, 2.0}) {
        auto action = speed->addAction(i18n("%1×", rate));
        action->setCheckable(true);
        action->setChecked(qFuzzyCompare(pane->player()->playbackRate(), rate));
        connect(action, &QAction::triggered, this, [this, target, rate] {
            if (target) {
                target->player()->setPlaybackRate(rate);
                scheduleSessionSave();
            }
        });
    }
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
        mUndoReplacement = nullptr;
        mUndo = {old};
        mUndoAudioRevision = mAudioRevision;
        bool chosen = target == mAudioPane;
        const bool enlarged = mEnlargedPane == target;
        mPanes.removeAt(index);
        if (chosen) {
            mAudioPane = nullptr;
            Q_EMIT audioSourceChanged(nullptr);
        }
        target->stop();
        delete target.data();
        auto replacement = createPane(replacementUrl, old.playing);
        mPanes.removeOne(replacement);
        mPanes.insert(index, replacement);
        mUndoReplacement = replacement;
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
    menu.addSeparator();
    auto closeOthers = menu.addAction(i18n("Close other panes"));
    closeOthers->setEnabled(mPanes.size() > 1);
    connect(closeOthers, &QAction::triggered, this, [this, target] {
        if (!target)
            return;
        mUndoReplacement = nullptr;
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
            if (p != target) {
                p->stop();
                delete p;
            }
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
bool VideoWallPage::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == mWall && event->type() == QEvent::Resize)
        updateHeader();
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
