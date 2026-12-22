/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "sortpage.h"
#include "duplicatesview.h"
#include "sortpane.h"
#include "sortplayer.h"
#include "videopane.h"
#include <KConfigGroup>
#include <KIO/Global>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenUrlJob>
#include <KIO/RenameFileDialog>
#include <KLocalizedString>
#include <KPropertiesDialog>
#include <KSharedConfig>
#include <KSqueezedTextLabel>
#include <KUrlNavigator>
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QFrame>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QProgressBar>
#include <QSlider>
#include <QSplitter>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>
#include <QTreeWidget>
#include <lib/mimetypeutils.h>
namespace Gwenview
{
namespace
{
constexpr int SeekStep = 5000;
constexpr int LongSeekStep = 30000;
constexpr int NoticeOverProgress = 4000;
KConfigGroup sortConfig()
{
    return KConfigGroup(KSharedConfig::openConfig(), QStringLiteral("Sort"));
}
QToolButton *headerButton(QWidget *parent, const char *icon, const QString &text, const QString &tip)
{
    auto button = new QToolButton(parent);
    button->setAutoRaise(true);
    if (icon)
        button->setIcon(wallIcon({icon}));
    button->setText(text);
    button->setToolTip(tip);
    button->setToolButtonStyle(icon && !text.isEmpty() ? Qt::ToolButtonTextBesideIcon : icon ? Qt::ToolButtonIconOnly : Qt::ToolButtonTextOnly);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}
bool isTextField(const QWidget *widget)
{
    return qobject_cast<const QLineEdit *>(widget) != nullptr;
}
bool covers(const QUrl &outer, const QUrl &url)
{
    return outer.matches(url, QUrl::StripTrailingSlash) || outer.isParentOf(url);
}
}
QList<SortPage::KeyHint> SortPage::keyHints()
{
    return {
        {i18n("Click, ↑ ↓"), i18n("play a file")},
        {i18n("Space"), i18n("play or pause")},
        {i18n("← →"), i18n("seek (Shift: further)")},
        {i18n("[ ]"), i18n("slower, faster")},
        {i18n("Shift+Enter"), i18n("big player")},
        {i18n("Alt+1…4"), i18n("move to that pane")},
        {i18n("Ctrl+Alt+1…4"), i18n("copy there")},
        {i18n("Del"), i18n("trash")},
        {i18n("F2"), i18n("rename")},
        {i18n("F10"), i18n("new folder")},
        {i18n("Ctrl+Z"), i18n("undo")},
        {i18n("Ctrl+Shift+Z"), i18n("redo")},
        {i18n("Tab, Ctrl+1…4"), i18n("other pane")},
        {i18n("Enter, Backspace"), i18n("open folder, go up")},
        {i18n("Ctrl+F"), i18n("filter")},
        {i18n("Ctrl+D"), i18n("find duplicates")},
        {i18n("Ctrl+Enter"), i18n("play on the wall")},
        {i18n("Esc Esc"), i18n("back to browsing")},
        {i18n("?"), i18n("hide these hints")},
    };
}
SortPage::SortPage(QWidget *parent)
    : QWidget(parent)
{
    mOperations = new SortOperations(this);

    auto header = new QWidget(this);
    auto headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(4, 2, 4, 2);
    headerLayout->setSpacing(2);
    auto panesLabel = new QLabel(i18n("Panes"), header);
    headerLayout->addWidget(panesLabel);
    mPaneCountGroup = new QButtonGroup(this);
    for (int count = MinPanes; count <= MaxPanes; ++count) {
        auto button = headerButton(header, nullptr, QString::number(count), i18n("Show %1 folders side by side", count));
        button->setCheckable(true);
        mPaneCountGroup->addButton(button, count);
        headerLayout->addWidget(button);
    }
    headerLayout->addSpacing(8);
    mVideosOnlyButton = headerButton(header, "video-x-generic", i18n("Videos only"), i18n("Hide files that are not videos; folders stay"));
    mVideosOnlyButton->setCheckable(true);
    headerLayout->addWidget(mVideosOnlyButton);
    mPlayAllButton = headerButton(header, "media-playback-start", i18n("All panes play"),
                                  i18n("Keep every pane playing; otherwise only the pane you work in plays and the others wait"));
    mPlayAllButton->setCheckable(true);
    mPlayAllButton->setObjectName(QStringLiteral("sortPlayAll"));
    headerLayout->addWidget(mPlayAllButton);
    mDuplicatesButton = headerButton(header, "edit-duplicate", i18n("Duplicates"), i18n("Find pictures and videos you have more than once in these folders (Ctrl+D)"));
    mDuplicatesButton->setCheckable(true);
    mDuplicatesButton->setObjectName(QStringLiteral("sortDuplicates"));
    headerLayout->addWidget(mDuplicatesButton);
    headerLayout->addSpacing(8);
    auto separator = new QFrame(header);
    separator->setFrameShape(QFrame::VLine);
    separator->setFrameShadow(QFrame::Sunken);
    headerLayout->addWidget(separator);
    headerLayout->addSpacing(4);
    mProgress = new QProgressBar(header);
    mProgress->setMaximumWidth(120);
    mProgress->setTextVisible(false);
    mProgress->setRange(0, 100);
    mProgress->hide();
    headerLayout->addWidget(mProgress);
    mStatus = new KSqueezedTextLabel(header);
    mStatus->setTextElideMode(Qt::ElideRight);
    mStatus->setMinimumWidth(80);
    headerLayout->addWidget(mStatus, 1);
    mCancelButton = headerButton(header, "process-stop", i18n("Stop"), i18n("Stop the running file operations; files not yet moved stay where they are"));
    mCancelButton->hide();
    headerLayout->addWidget(mCancelButton);
    mUndoButton = headerButton(header, "edit-undo", i18n("Undo"), QString());
    mRedoButton = headerButton(header, "edit-redo", QString(), QString());
    headerLayout->addWidget(mUndoButton);
    headerLayout->addWidget(mRedoButton);
    headerLayout->addSpacing(8);
    mMuteButton = headerButton(header, "audio-volume-high", QString(), i18n("Mute the players"));
    mMuteButton->setCheckable(true);
    headerLayout->addWidget(mMuteButton);
    mVolume = new QSlider(Qt::Horizontal, header);
    mVolume->setRange(0, 100);
    mVolume->setFixedWidth(90);
    mVolume->setFocusPolicy(Qt::NoFocus);
    mVolume->setToolTip(i18n("Volume of the pane you hear"));
    headerLayout->addWidget(mVolume);
    mKeysButton = headerButton(header, "input-keyboard", QString(), i18n("Show the keys of Sort mode (?)"));
    mKeysButton->setCheckable(true);
    headerLayout->addWidget(mKeysButton);

    mSplitter = new QSplitter(Qt::Horizontal, this);
    mSplitter->setChildrenCollapsible(false);
    mSplitter->setHandleWidth(4);
    mDuplicates = new DuplicatesView(mOperations, this);
    mDuplicates->hide();
    mKeyHints = new QLabel(this);
    mKeyHints->setWordWrap(true);
    mKeyHints->setTextFormat(Qt::RichText);
    mKeyHints->setContentsMargins(6, 2, 6, 4);
    mKeyHints->setForegroundRole(QPalette::PlaceholderText);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(header);
    layout->addWidget(mSplitter, 1);
    layout->addWidget(mDuplicates, 1);
    layout->addWidget(mKeyHints);

    mNoticeTimer = new QTimer(this);
    mNoticeTimer->setSingleShot(true);
    mNoticeTimer->setInterval(12000);
    connect(mNoticeTimer, &QTimer::timeout, this, [this] {
        mNotice.clear();
        updateProgress();
    });
    mEscapeTimer = new QTimer(this);
    mEscapeTimer->setSingleShot(true);
    mEscapeTimer->setInterval(3000);
    mSaveTimer = new QTimer(this);
    mSaveTimer->setSingleShot(true);
    mSaveTimer->setInterval(500);
    connect(mSaveTimer, &QTimer::timeout, this, &SortPage::saveConfig);

    connect(mPaneCountGroup, &QButtonGroup::idClicked, this, &SortPage::setPaneCount);
    connect(mVideosOnlyButton, &QToolButton::toggled, this, &SortPage::setVideosOnly);
    connect(mPlayAllButton, &QToolButton::toggled, this, [this](bool all) {
        mPlayAll = all;
        updateAudio();
        scheduleSave();
    });
    connect(mDuplicatesButton, &QToolButton::toggled, this, &SortPage::setDuplicatesVisible);
    connect(mDuplicates, &DuplicatesView::closeRequested, this, [this] {
        setDuplicatesVisible(false);
    });
    connect(mDuplicates, &DuplicatesView::notice, this, &SortPage::notice);
    connect(mDuplicates, &DuplicatesView::muteRequested, this, &SortPage::setMuted);
    connect(mDuplicates, &DuplicatesView::showInFolderRequested, this, [this](const QUrl &url) {
        setDuplicatesVisible(false);
        SortPane *pane = activePane() ? activePane() : mPanes.value(0);
        if (!pane || !url.isValid())
            return;
        pane->setUrl(url.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash));
        pane->select({url}, true);
    });
    connect(mDuplicates, &DuplicatesView::searchFinished, this, [this](int groups) {
        if (!isDuplicatesVisible())
            notice(groups > 0 ? i18np("Found %1 group of duplicates; Ctrl+D shows it", "Found %1 groups of duplicates; Ctrl+D shows them", groups) : i18n("No duplicates found"));
    });
    connect(mMuteButton, &QToolButton::toggled, this, &SortPage::setMuted);
    connect(mVolume, &QSlider::valueChanged, this, [this] {
        updateAudio();
        scheduleSave();
    });
    connect(mKeysButton, &QToolButton::toggled, this, &SortPage::setKeyHintsVisible);
    connect(mUndoButton, &QToolButton::clicked, mOperations, &SortOperations::undo);
    connect(mRedoButton, &QToolButton::clicked, mOperations, &SortOperations::redo);
    connect(mCancelButton, &QToolButton::clicked, mOperations, &SortOperations::cancelAll);
    connect(mOperations, &SortOperations::aboutToChange, this, [this](const QList<QUrl> &urls, bool leaving) {
        releaseFiles(urls);
        if (leaving)
            for (SortPane *pane : std::as_const(mPanes))
                pane->stepPast(urls);
    });
    connect(mOperations, &SortOperations::busyChanged, this, [this] {
        for (SortPane *pane : std::as_const(mPanes))
            pane->updateBusy();
    });
    connect(mOperations, &SortOperations::progressChanged, this, [this] {
        updateProgress();
        // Free space as it is after the last job.
        if (mOperations->runningCount() == 0)
            for (SortPane *pane : std::as_const(mPanes))
                pane->refreshFreeSpace();
    });
    connect(mOperations, &SortOperations::moved, this, [this](const UrlMoves &moves) {
        // A file that replaced another under its name (KIO asked first):
        // players showing the old one let go of it. Only this class's own
        // jobs say so; the same moves announced again later change nothing.
        QList<QUrl> replaced;
        for (const auto &move : moves)
            replaced.append(move.second);
        releaseFiles(replaced, false);
        filesMoved(moves);
    });
    connect(mOperations, &SortOperations::removed, this, &SortPage::filesRemoved);
    connect(mOperations, &SortOperations::created, this, &SortPage::selectCreated);
    connect(mOperations, &SortOperations::created, mDuplicates, &DuplicatesView::filesReturned);
    connect(mOperations, &SortOperations::notice, this, &SortPage::notice);
    connect(mOperations, &SortOperations::undoChanged, this, &SortPage::updateHeader);
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *now) {
        SortPane *pane = paneOf(now);
        if (!pane)
            return;
        setActivePane(pane);
        // A click on a path bar button or the player's details line would
        // otherwise leave the keys of Sort mode without a list to act on.
        if (!isTextField(now) && now != pane->view() && !pane->view()->isAncestorOf(now) && !qobject_cast<QComboBox *>(now) && !pane->isBigPlayer())
            QTimer::singleShot(0, pane, [pane] {
                QWidget *focus = QApplication::focusWidget();
                if (focus && pane->isAncestorOf(focus) && !QApplication::activePopupWidget() && !isTextField(focus) && !qobject_cast<QComboBox *>(focus)
                    && focus != pane->view() && !pane->view()->isAncestorOf(focus) && !pane->isBigPlayer())
                    pane->view()->setFocus(Qt::OtherFocusReason);
            });
    });
    qApp->installEventFilter(this);
    updateHeader();
    updateProgress();
}
SortPage::~SortPage()
{
    qApp->removeEventFilter(this);
}
void SortPage::loadConfig()
{
    if (mLoaded)
        return;
    mLoaded = true;
    const KConfigGroup group = sortConfig();
    mVideosOnly = group.readEntry("VideosOnly", false);
    mShowHidden = group.readEntry("ShowHidden", false);
    mPlayAll = group.readEntry("PlayAllPanes", false);
    {
        const QSignalBlocker blocker(mPlayAllButton);
        mPlayAllButton->setChecked(mPlayAll);
    }
    mMuted = group.readEntry("Muted", false);
    mLastBrowserFolder = group.readEntry("LastBrowserFolder", QUrl());
    {
        const QSignalBlocker blocker(mVolume);
        mVolume->setValue(group.readEntry("Volume", 70));
    }
    {
        const QSignalBlocker blocker(mVideosOnlyButton);
        mVideosOnlyButton->setChecked(mVideosOnly);
    }
    {
        const QSignalBlocker blocker(mMuteButton);
        mMuteButton->setChecked(mMuted);
    }
    setKeyHintsVisible(group.readEntry("KeyHints", true));
    const QStringList folders = group.readEntry("Folders", QStringList());
    setPaneCount(qBound(MinPanes, group.readEntry("PaneCount", MinPanes), MaxPanes));
    for (int i = 0; i < mPanes.size(); ++i) {
        const QUrl folder = QUrl(folders.value(i));
        // A folder that is gone, or on a disk not mounted now, is skipped.
        if (folder.isValid() && (!folder.isLocalFile() || QFileInfo(folder.toLocalFile()).isDir()))
            mPanes[i]->setUrl(folder);
        mPanes[i]->restoreState(group.readEntry(QStringLiteral("Pane%1").arg(i + 1), QByteArray()));
    }
    const QByteArray splitter = group.readEntry("Splitter", QByteArray());
    if (!splitter.isEmpty())
        mSplitter->restoreState(splitter);
    updateAudio();
}
void SortPage::saveConfig() const
{
    if (!mLoaded)
        return;
    KConfigGroup group = sortConfig();
    QStringList folders = group.readEntry("Folders", QStringList());
    while (folders.size() < MaxPanes)
        folders.append(QString());
    for (int i = 0; i < mPanes.size(); ++i) {
        folders[i] = mPanes[i]->url().toString();
        group.writeEntry(QStringLiteral("Pane%1").arg(i + 1), mPanes[i]->saveState());
    }
    group.writeEntry("Folders", folders);
    group.writeEntry("PaneCount", int(mPanes.size()));
    group.writeEntry("VideosOnly", mVideosOnly);
    group.writeEntry("ShowHidden", mShowHidden);
    group.writeEntry("PlayAllPanes", mPlayAll);
    group.writeEntry("Muted", mMuted);
    group.writeEntry("Volume", mVolume->value());
    group.writeEntry("KeyHints", !mKeyHints->isHidden());
    group.writeEntry("LastBrowserFolder", mLastBrowserFolder);
    group.writeEntry("Splitter", mSplitter->saveState());
    group.sync();
}
void SortPage::scheduleSave()
{
    if (mLoaded)
        mSaveTimer->start();
}
void SortPage::setActive(bool active)
{
    if (active)
        loadConfig();
    if (mActive == active)
        return;
    mActive = active;
    if (!active) {
        // Out of sight, nothing keeps decoding or holds a file open.
        for (SortPane *pane : std::as_const(mPanes))
            pane->player()->suspend();
        mDuplicates->setActive(false);
        mEscapeTimer->stop();
        saveConfig();
        return;
    }
    // Panes that know no folder yet, or whose disk is gone, start at home.
    for (SortPane *pane : std::as_const(mPanes))
        if (!pane->url().isValid())
            pane->setUrl(QUrl::fromLocalFile(QDir::homePath()));
    if (!mActivePane && !mPanes.isEmpty())
        setActivePane(mPanes.first());
    else
        syncFocusToActivePane();
    updateAudio();
    if (isDuplicatesVisible()) {
        mDuplicates->setActive(true);
        QTimer::singleShot(0, mDuplicates, &DuplicatesView::focusList);
    } else if (mActivePane)
        QTimer::singleShot(0, this, [this, pane = mActivePane] {
            if (pane && pane == mActivePane)
                syncFocusToActivePane();
        });
}
void SortPage::setBrowserFolder(const QUrl &folder)
{
    loadConfig();
    if (!folder.isValid() || folder.matches(mLastBrowserFolder, QUrl::StripTrailingSlash))
        return;
    mLastBrowserFolder = folder;
    SortPane *pane = activePane() ? activePane() : mPanes.value(0);
    if (!pane)
        return;
    const bool fresh = std::none_of(mPanes.cbegin(), mPanes.cend(), [](SortPane *pane) {
        return pane->url().isValid();
    });
    pane->setUrl(folder);
    // On a first visit, the other panes start beside it, one level up.
    if (fresh)
        for (SortPane *other : std::as_const(mPanes))
            if (other != pane)
                other->setUrl(KIO::upUrl(folder));
    scheduleSave();
}
void SortPage::openFolders(const QList<QUrl> &folders)
{
    loadConfig();
    if (folders.isEmpty())
        return;
    if (folders.size() > mPanes.size())
        setPaneCount(qMin<int>(folders.size(), MaxPanes));
    for (int i = 0; i < folders.size() && i < mPanes.size(); ++i)
        mPanes[i]->setUrl(folders[i]);
    // The browser's folder stays what it was: only browsing elsewhere later
    // sends the active pane there.
    setActivePane(mPanes.first());
    scheduleSave();
}
SortPane *SortPage::createPane()
{
    auto pane = new SortPane(mOperations);
    // Added, not just parented: a child of a splitter on screen would stay hidden.
    mSplitter->addWidget(pane);
    pane->setVideosOnly(mVideosOnly);
    pane->setShowHidden(mShowHidden);
    connect(pane, &SortPane::activated, this, [this, pane] {
        setActivePane(pane);
    });
    // The speaker: in the pane you hear it mutes, elsewhere it brings
    // that pane's sound.
    connect(pane->player(), &SortPlayer::soundRequested, this, [this, pane] {
        if (pane == mActivePane) {
            setMuted(!mMuted);
            syncFocusToActivePane();
        } else {
            setActivePane(pane);
            setMuted(false);
        }
    });
    connect(pane->player(), &SortPlayer::enlargeRequested, this, [this, pane] {
        setActivePane(pane);
        pane->toggleBigPlayer();
    });
    connect(pane, &SortPane::urlChanged, this, &SortPage::scheduleSave);
    connect(pane, &SortPane::contextMenuRequested, this, [this, pane](const QPoint &position) {
        showContextMenu(pane, position);
    });
    connect(pane, &SortPane::dropped, this, [this, pane](QDropEvent *event, const QUrl &folder) {
        mOrigin = pane;
        mOperations->drop(event, folder);
    });
    connect(pane, &SortPane::renameRequested, this, [this, pane](const QUrl &url, const QString &name) {
        mOrigin = pane;
        mOperations->rename(url, name);
    });
    return pane;
}
void SortPage::setPaneCount(int count)
{
    count = qBound(MinPanes, count, MaxPanes);
    if (count != mPanes.size()) {
        const QStringList saved = sortConfig().readEntry("Folders", QStringList());
        while (mPanes.size() < count) {
            SortPane *pane = createPane();
            mPanes.append(pane);
            pane->setNumber(mPanes.size());
            // A pane comes back at the folder it showed before, or beside its neighbour.
            const QUrl previous = QUrl(saved.value(mPanes.size() - 1));
            if (previous.isValid() && (!previous.isLocalFile() || QFileInfo(previous.toLocalFile()).isDir()))
                pane->setUrl(previous);
            else if (mPanes.size() > 1)
                pane->setUrl(mPanes[mPanes.size() - 2]->url());
        }
        if (mPanes.size() > count) {
            saveConfig();
            QWidget *focus = QApplication::focusWidget();
            bool activeRemoved = false;
            bool focusRemoved = false;
            QList<SortPane *> removed;
            while (mPanes.size() > count) {
                SortPane *pane = mPanes.takeLast();
                pane->player()->suspend();
                if (mActivePane == pane)
                    activeRemoved = true;
                if (focus && (pane == focus || pane->isAncestorOf(focus)))
                    focusRemoved = true;
                removed.append(pane);
            }
            if (activeRemoved && !mPanes.isEmpty())
                setActivePane(mPanes.last());
            if ((focusRemoved || (activeRemoved && mActive)) && mActivePane && !QApplication::activePopupWidget() && !QApplication::activeModalWidget())
                mActivePane->focusList();
            for (SortPane *pane : std::as_const(removed)) {
                pane->hide();
                pane->deleteLater();
            }
        }
        QList<int> sizes;
        for (int i = 0; i < count; ++i)
            sizes.append(1000);
        mSplitter->setSizes(sizes);
    }
    if (auto button = mPaneCountGroup->button(count))
        button->setChecked(true);
    updateAudio();
    updateKeyHints();
    scheduleSave();
}
SortPane *SortPage::activePane() const
{
    return mActivePane;
}
void SortPage::setActivePane(SortPane *pane)
{
    if (!pane)
        return;
    if (mActivePane != pane) {
        mActivePane = pane;
        for (SortPane *each : std::as_const(mPanes))
            each->setActive(each == pane);
        updateAudio();
    }
    syncFocusToActivePane();
}
void SortPage::syncFocusToActivePane()
{
    if (!mActive || !mActivePane || !isVisible() || isDuplicatesVisible() || QApplication::activePopupWidget() || QApplication::activeModalWidget())
        return;
    QWidget *focus = QApplication::focusWidget();
    if (focus && (paneOf(focus) == mActivePane || focus->window() != window()))
        return;
    mActivePane->focusList();
}
SortPane *SortPage::paneOf(const QWidget *widget) const
{
    for (SortPane *pane : mPanes)
        if (widget && (pane == widget || pane->isAncestorOf(widget)))
            return pane;
    return nullptr;
}
bool SortPage::isDuplicatesVisible() const
{
    return !mDuplicates->isHidden();
}
void SortPage::setDuplicatesVisible(bool visible)
{
    if (mDuplicatesButton->isChecked() != visible) {
        const QSignalBlocker blocker(mDuplicatesButton);
        mDuplicatesButton->setChecked(visible);
    }
    if (visible == isDuplicatesVisible())
        return;
    if (visible) {
        QList<QUrl> folders;
        for (SortPane *pane : std::as_const(mPanes))
            folders.append(pane->url());
        mDuplicates->setFolders(folders);
    }
    // What is about to hide hands the keyboard over first.
    mSplitter->setVisible(!visible);
    mDuplicates->setVisible(visible);
    // These are about the panes.
    for (QAbstractButton *button : mPaneCountGroup->buttons())
        button->setEnabled(!visible);
    mVideosOnlyButton->setEnabled(!visible);
    mPlayAllButton->setEnabled(!visible);
    mDuplicates->setActive(visible && mActive);
    updateAudio();
    updateKeyHints();
    updateProgress();
    if (visible)
        mDuplicates->focusList();
    else if (mActivePane && mActive)
        mActivePane->focusList();
}
void SortPage::updateAudio()
{
    const qreal volume = mVolume->value() / 100.0;
    const bool covered = isDuplicatesVisible();
    mDuplicates->setSound(mMuted, volume);
    for (SortPane *pane : std::as_const(mPanes)) {
        pane->player()->setAudible(pane == mActivePane && !covered);
        pane->player()->setMuted(mMuted);
        pane->player()->setVolume(volume);
        // Unless all panes play, the others wait where they are: one
        // decoder at a time, and nothing moving at the edge of sight.
        pane->player()->setBackground(((!mPlayAll && pane != mActivePane) || covered) && mActive);
    }
    mMuteButton->setIcon(wallIcon({mMuted ? "audio-volume-muted" : "audio-volume-high"}));
    mMuteButton->setToolTip(mMuted ? i18n("Unmute the players") : i18n("Mute the players. Only the pane you work in is heard."));
}
void SortPage::setMuted(bool muted)
{
    mMuted = muted;
    if (mMuteButton->isChecked() != muted) {
        const QSignalBlocker blocker(mMuteButton);
        mMuteButton->setChecked(muted);
    }
    updateAudio();
    scheduleSave();
}
void SortPage::setVideosOnly(bool videosOnly)
{
    mVideosOnly = videosOnly;
    if (mVideosOnlyButton->isChecked() != videosOnly) {
        const QSignalBlocker blocker(mVideosOnlyButton);
        mVideosOnlyButton->setChecked(videosOnly);
    }
    for (SortPane *pane : std::as_const(mPanes))
        pane->setVideosOnly(videosOnly);
    scheduleSave();
}
void SortPage::setShowHidden(bool show)
{
    mShowHidden = show;
    for (SortPane *pane : std::as_const(mPanes))
        pane->setShowHidden(show);
    notice(show ? i18n("Hidden files shown") : i18n("Hidden files hidden"));
    scheduleSave();
}
void SortPage::setKeyHintsVisible(bool visible)
{
    mKeyHints->setVisible(visible);
    if (mKeysButton->isChecked() != visible) {
        const QSignalBlocker blocker(mKeysButton);
        mKeysButton->setChecked(visible);
    }
    updateKeyHints();
    scheduleSave();
}
void SortPage::updateKeyHints()
{
    QStringList parts;
    const QList<KeyHint> hints = isDuplicatesVisible() ? DuplicatesView::keyHints() : keyHints();
    for (const KeyHint &hint : hints)
        parts << QStringLiteral("<b>%1</b>&nbsp;%2").arg(hint.keys.toHtmlEscaped(), hint.action.toHtmlEscaped());
    mKeyHints->setText(parts.join(QStringLiteral(" &nbsp;·&nbsp; ")));
}
void SortPage::updateHeader()
{
    const bool canUndo = mOperations->canUndo();
    const QString undo = KLocalizedString::removeAcceleratorMarker(mOperations->undoText());
    mUndoButton->setEnabled(canUndo);
    // KIO names the step: "Undo: Move".
    const QString undoLabel = canUndo && !undo.isEmpty() ? undo : i18n("Undo");
    mUndoButton->setText(undoLabel);
    mUndoButton->setToolTip(canUndo ? i18n("%1 (Ctrl+Z)", undoLabel) : i18n("Nothing to undo"));
    const bool canRedo = mOperations->canRedo();
    const QString redo = KLocalizedString::removeAcceleratorMarker(mOperations->redoText());
    mRedoButton->setEnabled(canRedo);
    mRedoButton->setToolTip(canRedo ? i18n("%1 (Ctrl+Shift+Z)", !redo.isEmpty() ? redo : i18n("Redo")) : i18n("Nothing to redo"));
}
QString SortPage::statusText() const
{
    return mStatus->fullText();
}
void SortPage::notice(const QString &text)
{
    mNotice = text;
    mNoticeTimer->start();
    mNoticeAge.start();
    // Over a running job's progress a notice stays a few seconds, long
    // enough to read why a key did nothing.
    QTimer::singleShot(NoticeOverProgress, this, &SortPage::updateProgress);
    updateProgress();
}
void SortPage::updateProgress()
{
    const bool running = mOperations->runningCount() > 0;
    mCancelButton->setVisible(mOperations->canCancel());
    mProgress->setVisible(running);
    if (running) {
        const int percent = mOperations->progressPercent();
        if (percent > 0) {
            mProgress->setRange(0, 100);
            mProgress->setValue(percent);
        } else {
            // Busy, size not known yet.
            mProgress->setRange(0, 0);
        }
        const bool fresh = !mNotice.isEmpty() && mNoticeAge.isValid() && mNoticeAge.elapsed() < NoticeOverProgress;
        mStatus->setText(fresh ? mNotice : mOperations->progressText());
        return;
    }
    if (mNotice.isEmpty() && isDuplicatesVisible()) {
        mStatus->setText(i18n("K keeps only the current file of a group; Ctrl+Enter trashes what is ticked."));
        return;
    }
    mStatus->setText(!mNotice.isEmpty() ? mNotice : i18n("Click a file to play it. Alt+1…%1 moves the selection to that pane.", mPanes.size()));
}
void SortPage::releaseFiles(const QList<QUrl> &urls, bool keepPosition)
{
    for (SortPane *pane : std::as_const(mPanes))
        pane->player()->release(urls, keepPosition);
    mDuplicates->release(urls, keepPosition);
}
void SortPage::filesMoved(const UrlMoves &moves)
{
    for (SortPane *pane : std::as_const(mPanes)) {
        pane->player()->follow(moves);
        // A pane inside a moved folder follows it.
        const QUrl folder = SortOperations::relocated(pane->url(), moves);
        if (!folder.matches(pane->url(), QUrl::StripTrailingSlash))
            pane->setUrl(folder);
    }
    mDuplicates->filesMoved(moves);
}
void SortPage::filesRemoved(const QList<QUrl> &urls)
{
    mDuplicates->filesRemoved(urls);
    for (SortPane *pane : std::as_const(mPanes)) {
        // A player still showing a file that is gone shows nothing instead.
        const QUrl shown = pane->player()->item().url();
        if (std::any_of(urls.cbegin(), urls.cend(), [&shown](const QUrl &url) {
                return covers(url, shown);
            }))
            pane->player()->clear();
        QUrl folder = pane->url();
        if (!std::any_of(urls.cbegin(), urls.cend(), [&folder](const QUrl &url) {
                return covers(url, folder);
            }))
            continue;
        while (std::any_of(urls.cbegin(), urls.cend(), [&folder](const QUrl &url) {
            return covers(url, folder);
        })) {
            const QUrl up = KIO::upUrl(folder);
            if (up.matches(folder, QUrl::StripTrailingSlash))
                break;
            folder = up;
        }
        pane->setUrl(folder);
    }
}
void SortPage::selectCreated(const QList<QUrl> &urls)
{
    if (urls.isEmpty())
        return;
    const QUrl folder = urls.first().adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
    // Where the work started, else where the keyboard is, else any pane
    // showing that folder.
    QList<SortPane *> candidates;
    if (mOrigin)
        candidates << mOrigin;
    if (mActivePane)
        candidates << mActivePane;
    candidates << mPanes;
    for (SortPane *pane : std::as_const(candidates)) {
        if (pane->url().matches(folder, QUrl::StripTrailingSlash)) {
            pane->select(urls, true);
            return;
        }
    }
}
void SortPage::focusPane(int index)
{
    SortPane *pane = mPanes.value(index);
    if (!pane) {
        notice(i18n("There is no pane %1", index + 1));
        return;
    }
    setActivePane(pane);
    pane->focusList();
}
void SortPage::moveSelection(SortPane *from, int target, bool copy)
{
    SortPane *to = mPanes.value(target);
    if (!to) {
        notice(i18n("There is no pane %1", target + 1));
        return;
    }
    const QList<QUrl> urls = from->selectedUrls();
    if (urls.isEmpty()) {
        notice(copy ? i18n("Select something to copy first") : i18n("Select something to move first"));
        return;
    }
    if (to->url().matches(from->url(), QUrl::StripTrailingSlash) && !copy) {
        notice(i18n("Pane %1 shows this same folder", target + 1));
        return;
    }
    mOrigin = from;
    if (copy)
        mOperations->copy(urls, to->url());
    else
        mOperations->move(urls, to->url());
}
void SortPage::chooseFolder(SortPane *from, bool copy)
{
    const QList<QUrl> urls = from->selectedUrls();
    if (urls.isEmpty())
        return;
    const QUrl folder = QFileDialog::getExistingDirectoryUrl(window(), copy ? i18n("Copy to") : i18n("Move to"), from->url());
    if (!folder.isValid())
        return;
    mOrigin = from;
    if (copy)
        mOperations->copy(urls, folder);
    else
        mOperations->move(urls, folder);
}
void SortPage::trashSelection(SortPane *pane, bool permanently)
{
    const QList<QUrl> urls = pane->selectedUrls();
    if (urls.isEmpty()) {
        notice(i18n("Select something first"));
        return;
    }
    mOrigin = pane;
    if (permanently)
        mOperations->deletePermanently(urls);
    else
        mOperations->trash(urls);
}
void SortPage::renameSelection(SortPane *pane)
{
    const KFileItemList items = pane->selectedItems();
    if (items.size() <= 1) {
        pane->startRename();
        return;
    }
    for (const KFileItem &item : items)
        if (mOperations->touchesRunningWork(item.url())) {
            notice(i18n("Wait until the files are moved"));
            return;
        }
    releaseFiles(items.urlList());
    auto dialog = new KIO::RenameFileDialog(items, window());
    connect(dialog, &KIO::RenameFileDialog::renamingFinished, this, [this, pane](const QList<QUrl> &urls) {
        if (mPanes.contains(pane))
            pane->select(urls, true);
        notice(i18np("Renamed %1 file", "Renamed %1 files", urls.size()));
    });
    dialog->open();
}
void SortPage::showContextMenu(SortPane *pane, const QPoint &globalPos)
{
    const KFileItemList items = pane->selectedItems();
    const QList<QUrl> urls = items.urlList();
    // With one entry selected, the menu is about that entry.
    const KFileItem current = items.size() == 1 ? items.first() : pane->currentItem();
    QMenu menu(this);
    const auto add = [&menu](QMenu *into, const char *icon, const QString &text, const QKeySequence &keys, const std::function<void()> &run) {
        QAction *action = into->addAction(wallIcon({icon}), text);
        if (!keys.isEmpty()) {
            action->setShortcut(keys);
            action->setShortcutContext(Qt::WidgetShortcut);
        }
        QObject::connect(action, &QAction::triggered, &menu, run);
        return action;
    };
    if (!items.isEmpty()) {
        if (items.size() == 1 && current.isDir())
            add(&menu, "folder-open", i18n("Open"), QKeySequence(Qt::Key_Return), [pane, current] {
                pane->setUrl(current.url());
            });
        else if (pane->player()->isPlayable() && pane->player()->item().url() == current.url())
            add(&menu, pane->player()->isPlaying() ? "media-playback-pause" : "media-playback-start",
                pane->player()->isPlaying() ? i18n("Pause") : i18n("Play"),
                QKeySequence(Qt::Key_Space),
                [pane] {
                    pane->player()->togglePlayback();
                });
        menu.addSeparator();
        for (const bool copy : {false, true}) {
            QMenu *targets = menu.addMenu((copy ? wallIcon({"edit-copy"}) : wallIcon({"edit-move", "go-jump"})), copy ? i18n("Copy to") : i18n("Move to"));
            for (int i = 0; i < mPanes.size(); ++i) {
                SortPane *other = mPanes[i];
                QAction *action = add(targets,
                                      "folder",
                                      i18nc("@action:inmenu pane number and folder", "&%1  %2", i + 1, other->folderName().replace(QLatin1Char('&'), QStringLiteral("&&"))),
                                      QKeySequence(QKeyCombination(copy ? Qt::ControlModifier | Qt::AltModifier : Qt::KeyboardModifiers(Qt::AltModifier),
                                                                   Qt::Key(Qt::Key_1 + i))),
                                      [this, pane, i, copy] {
                                          moveSelection(pane, i, copy);
                                      });
                action->setEnabled(copy || other->url() != pane->url());
            }
            targets->addSeparator();
            add(targets, "folder-open", i18n("Choose folder…"), {}, [this, pane, copy] {
                chooseFolder(pane, copy);
            });
        }
        menu.addSeparator();
        add(&menu, "edit-rename", items.size() > 1 ? i18n("Rename %1 files…", items.size()) : i18n("Rename"), QKeySequence(Qt::Key_F2), [this, pane] {
            renameSelection(pane);
        });
        add(&menu, "user-trash", i18n("Move to Trash"), QKeySequence(Qt::Key_Delete), [this, pane] {
            trashSelection(pane, false);
        });
        add(&menu, "edit-delete", i18n("Delete Permanently…"), QKeySequence(Qt::SHIFT | Qt::Key_Delete), [this, pane] {
            trashSelection(pane, true);
        });
        menu.addSeparator();
        add(&menu, "edit-cut", i18n("Cut"), QKeySequence::Cut, [this, urls] {
            mOperations->putOnClipboard(urls, true);
        });
        add(&menu, "edit-copy", i18n("Copy"), QKeySequence::Copy, [this, urls] {
            mOperations->putOnClipboard(urls, false);
        });
    }
    if (mOperations->canPaste())
        add(&menu, "edit-paste", i18n("Paste"), QKeySequence::Paste, [this, pane] {
            mOrigin = pane;
            mOperations->paste(pane->url());
        });
    add(&menu, "folder-new", i18n("New Folder…"), QKeySequence(Qt::Key_F10), [this, pane] {
        mOrigin = pane;
        mOperations->createFolder(pane->url());
    });
    if (!items.isEmpty()) {
        menu.addSeparator();
        QList<QUrl> videos;
        for (const KFileItem &item : items)
            if (!item.isDir() && MimeTypeUtils::fileItemKind(item) == MimeTypeUtils::KIND_VIDEO)
                videos.append(item.url());
        if (!videos.isEmpty())
            add(&menu, "view-grid", i18n("Play on the Video Wall"), QKeySequence(Qt::CTRL | Qt::Key_Return), [this, videos] {
                Q_EMIT playOnWallRequested(videos);
            });
        if (items.size() == 1 && !current.isDir())
            add(&menu, "system-run", i18n("Open in Default Application"), {}, [this, current] {
                auto job = new KIO::OpenUrlJob(current.url(), current.mimetype());
                job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, window()));
                job->start();
            });
        add(&menu, "document-properties", i18n("Properties"), QKeySequence(Qt::ALT | Qt::Key_Return), [this, items] {
            KPropertiesDialog::showDialog(items, window(), false);
        });
    }
    menu.addSeparator();
    add(&menu, "edit-duplicate", i18n("Find Duplicates…"), QKeySequence(Qt::CTRL | Qt::Key_D), [this] {
        setDuplicatesVisible(true);
    });
    QAction *hidden = add(&menu, "view-hidden", i18n("Show Hidden Files"), QKeySequence(Qt::CTRL | Qt::Key_H), [this] {
        setShowHidden(!mShowHidden);
    });
    hidden->setCheckable(true);
    hidden->setChecked(mShowHidden);
    menu.exec(globalPos);
}
std::function<void()> SortPage::sortKey(QWidget *focus, const QKeyEvent *event)
{
    if (isDuplicatesVisible()) {
        if (!mDuplicates->isAncestorOf(focus))
            return {};
        if (event->key() == Qt::Key_D && event->modifiers() == Qt::ControlModifier)
            return [this] {
                setDuplicatesVisible(false);
            };
        if (event->key() == Qt::Key_Question)
            return [this] {
                setKeyHintsVisible(mKeyHints->isHidden());
            };
        return mDuplicates->actionFor(event);
    }
    SortPane *pane = paneOf(focus);
    if (!pane)
        return {};
    const int key = event->key();
    const Qt::KeyboardModifiers modifiers = event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    const int digit = key >= Qt::Key_1 && key <= Qt::Key_9 ? key - Qt::Key_1 : -1;
    // Coming back to the list from a text field.
    if (digit >= 0 && modifiers == Qt::ControlModifier)
        return [this, digit] {
            focusPane(digit);
        };
    if (key == Qt::Key_Escape && modifiers == Qt::NoModifier && pane->navigator()->isAncestorOf(focus) && pane->navigator()->isUrlEditable())
        return [pane] {
            pane->navigator()->setUrlEditable(false);
            pane->focusList();
        };
    if (focus != pane->view() && !(pane->isBigPlayer() && focus == pane->player()))
        return {};
    // Keys that move or remove files act once per press, never by holding.
    const auto once = [event](std::function<void()> run) -> std::function<void()> {
        if (!event->isAutoRepeat())
            return run;
        return [] { };
    };
    if (digit >= 0 && (modifiers == Qt::AltModifier || modifiers == (Qt::ControlModifier | Qt::AltModifier))) {
        const bool copy = modifiers & Qt::ControlModifier;
        return once([this, pane, digit, copy] {
            moveSelection(pane, digit, copy);
        });
    }
    const auto run = [](auto function) {
        return std::function<void()>(function);
    };
    const bool plain = modifiers == Qt::NoModifier;
    const bool control = modifiers == Qt::ControlModifier;
    switch (key) {
    case Qt::Key_Space:
        if (plain)
            return run([this, pane] {
                setActivePane(pane);
                if (mOperations->isBusy(pane->player()->item().url()))
                    notice(i18n("This file is on its way; it plays once it has arrived"));
                else
                    pane->player()->togglePlayback();
            });
        break;
    case Qt::Key_Left:
    case Qt::Key_Right:
        if (plain || modifiers == Qt::ShiftModifier) {
            const int step = (modifiers == Qt::ShiftModifier ? LongSeekStep : SeekStep) * (key == Qt::Key_Left ? -1 : 1);
            return run([pane, step] {
                pane->player()->seekBy(step);
            });
        }
        if (modifiers == Qt::AltModifier)
            return run([pane, key] {
                key == Qt::Key_Left ? pane->goBack() : pane->goForward();
            });
        break;
    case Qt::Key_Up:
        if (modifiers == Qt::AltModifier)
            return run([pane] {
                pane->goUp();
            });
        break;
    case Qt::Key_Backspace:
        if (plain)
            return run([pane] {
                pane->goUp();
            });
        break;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (modifiers == Qt::ShiftModifier)
            return run([this, pane] {
                setActivePane(pane);
                pane->toggleBigPlayer();
            });
        if (plain)
            return run([pane] {
                pane->openCurrent();
            });
        if (control)
            return run([this, pane] {
                QList<QUrl> videos;
                for (const KFileItem &item : pane->selectedItems())
                    if (!item.isDir() && MimeTypeUtils::fileItemKind(item) == MimeTypeUtils::KIND_VIDEO)
                        videos.append(item.url());
                if (videos.isEmpty())
                    notice(i18n("Select videos to play them on the wall"));
                else
                    Q_EMIT playOnWallRequested(videos);
            });
        if (modifiers == Qt::AltModifier)
            return run([this, pane] {
                const KFileItemList items = pane->selectedItems();
                if (!items.isEmpty())
                    KPropertiesDialog::showDialog(items, window(), false);
            });
        break;
    case Qt::Key_Delete:
        if (plain || modifiers == Qt::ShiftModifier)
            return once([this, pane, plain] {
                trashSelection(pane, !plain);
            });
        break;
    case Qt::Key_F2:
        if (plain)
            return run([this, pane] {
                renameSelection(pane);
            });
        break;
    case Qt::Key_F10:
    case Qt::Key_N:
        if ((key == Qt::Key_F10 && plain) || (key == Qt::Key_N && modifiers == (Qt::ControlModifier | Qt::ShiftModifier)))
            return run([this, pane] {
                mOrigin = pane;
                mOperations->createFolder(pane->url());
            });
        break;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
        if (plain || modifiers == Qt::ShiftModifier) {
            const int step = key == Qt::Key_Backtab || modifiers == Qt::ShiftModifier ? -1 : 1;
            return run([this, pane, step] {
                focusPane((mPanes.indexOf(pane) + step + mPanes.size()) % mPanes.size());
            });
        }
        break;
    case Qt::Key_Z:
        if (control)
            return run([this] {
                mOperations->undo();
            });
        if (modifiers == (Qt::ControlModifier | Qt::ShiftModifier))
            return run([this] {
                mOperations->redo();
            });
        break;
    case Qt::Key_Y:
        if (control)
            return run([this] {
                mOperations->redo();
            });
        break;
    case Qt::Key_C:
    case Qt::Key_X:
        if (control)
            return run([this, pane, key] {
                const QList<QUrl> urls = pane->selectedUrls();
                if (urls.isEmpty())
                    notice(i18n("Select something first"));
                else
                    mOperations->putOnClipboard(urls, key == Qt::Key_X);
            });
        break;
    case Qt::Key_V:
        if (control)
            return run([this, pane] {
                mOrigin = pane;
                mOperations->paste(pane->url());
            });
        break;
    case Qt::Key_L:
        if (control)
            return run([pane] {
                pane->editLocation();
            });
        break;
    case Qt::Key_F:
        if (control)
            return run([pane] {
                pane->focusFilter();
            });
        break;
    case Qt::Key_D:
        if (control)
            return run([this] {
                setDuplicatesVisible(true);
            });
        break;
    case Qt::Key_H:
        if (control)
            return run([this] {
                setShowHidden(!mShowHidden);
            });
        break;
    case Qt::Key_Period:
        if (modifiers == Qt::AltModifier)
            return run([this] {
                setShowHidden(!mShowHidden);
            });
        break;
    case Qt::Key_BracketLeft:
    case Qt::Key_BracketRight:
        if (!(modifiers & (Qt::ControlModifier | Qt::MetaModifier)))
            return run([pane, key] {
                pane->player()->stepSpeed(key == Qt::Key_BracketLeft ? -1 : 1);
            });
        break;
    case Qt::Key_A:
        if (control)
            return run([this, pane] {
                const int files = pane->selectFilesOrAll();
                if (files >= 0)
                    notice(i18np("Selected 1 file; Ctrl+A again adds the folders", "Selected %1 files; Ctrl+A again adds the folders", files));
            });
        break;
    case Qt::Key_Question:
        if (plain || modifiers == Qt::ShiftModifier)
            return run([this] {
                setKeyHintsVisible(mKeyHints->isHidden());
            });
        break;
    default:
        break;
    }
    return {};
}
bool SortPage::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() != QEvent::ShortcutOverride && event->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, event);
    if (!mActive || !isVisible())
        return QWidget::eventFilter(watched, event);
    QWidget *focus = QApplication::focusWidget();
    // Each key once, at the widget that has the keyboard.
    if (!focus || watched != focus || !isAncestorOf(focus) || QApplication::activePopupWidget())
        return QWidget::eventFilter(watched, event);
    const auto key = static_cast<QKeyEvent *>(event);
    if (const auto run = sortKey(focus, key)) {
        if (event->type() == QEvent::KeyPress) {
            mEscapeTimer->stop();
            run();
        }
        event->accept();
        return true;
    }
    if (event->type() != QEvent::ShortcutOverride)
        return QWidget::eventFilter(watched, event);
    const Qt::KeyboardModifiers modifiers = key->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    if (key->key() == Qt::Key_Escape && modifiers == Qt::NoModifier) {
        // Text fields and the rename editor take Escape themselves, ahead
        // of the window's Escape.
        if (isTextField(focus)) {
            event->accept();
            return false;
        }
        // A player filling its pane gives the list back first.
        if (SortPane *pane = paneOf(focus); pane && pane->isBigPlayer()) {
            QMetaObject::invokeMethod(pane, &SortPane::toggleBigPlayer, Qt::QueuedConnection);
            event->accept();
            return true;
        }
        if (isDuplicatesVisible()) {
            if (!key->isAutoRepeat())
                QMetaObject::invokeMethod(this, [this] {
                    setDuplicatesVisible(false);
                }, Qt::QueuedConnection);
            event->accept();
            return true;
        }
        // Leaving stops the players, so one stray Escape only asks.
        if (mEscapeTimer->isActive() && !key->isAutoRepeat()) {
            mEscapeTimer->stop();
            mNotice.clear();
            QMetaObject::invokeMethod(this, &SortPage::leaveRequested, Qt::QueuedConnection);
        } else if (!key->isAutoRepeat()) {
            notice(i18n("Press Esc again to return to browsing"));
            mEscapeTimer->start();
        }
        event->accept();
        return true;
    }
    // The list's own keys: moving through it, selecting, type-ahead search.
    // They come before the window's single-key shortcuts for the hidden
    // browser, such as Home and End.
    if ((paneOf(focus) && focus == paneOf(focus)->view()) || focus == mDuplicates->list()) {
        const int code = key->key();
        const bool navigation = code == Qt::Key_Up || code == Qt::Key_Down || code == Qt::Key_PageUp || code == Qt::Key_PageDown || code == Qt::Key_Home
            || code == Qt::Key_End;
        const bool typing = !(modifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) && !key->text().isEmpty() && key->text().at(0).isPrint();
        if (navigation || typing || key->matches(QKeySequence::SelectAll)) {
            event->accept();
            return false;
        }
    }
    return QWidget::eventFilter(watched, event);
}
}
#include "moc_sortpage.cpp"
