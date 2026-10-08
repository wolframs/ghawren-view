/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "videowallpage.h"
#include "videopane.h"

#include <QAction>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMimeData>
#include <QPainter>
#include <QSplitter>
#include <QToolButton>
#include <QVBoxLayout>

#include <KLocalizedString>
#include <lib/mimetypeutils.h>
#include <utility>

namespace Gwenview
{
namespace
{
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
    , mMessage(new QLabel(mWall))
    , mAddButton(new QToolButton(mWall))
    , mPauseButton(new QToolButton(mWall))
    , mClearButton(new QToolButton(mWall))
{
    setObjectName(QStringLiteral("videoWallPage"));
    setAcceptDrops(true);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(mSplitter);
    mSplitter->setChildrenCollapsible(false);
    auto wallLayout = new QVBoxLayout(mWall);
    wallLayout->setContentsMargins(8, 8, 8, 8);
    auto header = new QHBoxLayout;
    auto title = new QLabel(i18n("Video Wall"), mWall);
    QFont font = title->font();
    font.setBold(true);
    title->setFont(font);
    header->addWidget(title);
    header->addStretch();
    mAddButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    header->addWidget(mAddButton);
    mPauseButton->setText(i18n("Pause all"));
    mPauseButton->setObjectName(QStringLiteral("pauseAllButton"));
    mPauseButton->setIcon(QIcon::fromTheme(QStringLiteral("media-playback-pause")));
    mPauseButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(mPauseButton, &QToolButton::clicked, this, &VideoWallPage::pauseAll);
    header->addWidget(mPauseButton);
    mClearButton->setText(i18n("Clear"));
    mClearButton->setObjectName(QStringLiteral("clearWallButton"));
    mClearButton->setIcon(QIcon::fromTheme(QStringLiteral("edit-clear")));
    mClearButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    connect(mClearButton, &QToolButton::clicked, this, &VideoWallPage::clear);
    header->addWidget(mClearButton);
    wallLayout->addLayout(header);
    mMessage->setWordWrap(true);
    mMessage->setAlignment(Qt::AlignCenter);
    mMessage->setTextFormat(Qt::PlainText);
    wallLayout->addWidget(mMessage);
    mGrid->setSpacing(8);
    wallLayout->addLayout(mGrid, 1);
    updateLayout();
}

void VideoWallPage::attachBrowser(QWidget *browser)
{
    mSplitter->insertWidget(0, browser);
    browser->show();
    mSplitter->setStretchFactor(0, 0);
    mSplitter->setStretchFactor(1, 1);
    mSplitter->setSizes({350, 850});
}

void VideoWallPage::setAddAction(QAction *action)
{
    mAddButton->setDefaultAction(action);
}

void VideoWallPage::addUrls(const QList<QUrl> &urls)
{
    int skipped = 0;
    int overflow = 0;
    for (const QUrl &url : urls) {
        if (MimeTypeUtils::urlKind(url) != MimeTypeUtils::KIND_VIDEO) {
            ++skipped;
            continue;
        }
        if (mPanes.count() >= MaxPaneCount) {
            ++overflow;
            continue;
        }
        auto pane = new VideoPane(url, mWall);
        mPanes.append(pane);
        connect(pane, &VideoPane::audioRequested, this, [this, pane]() {
            selectAudio(pane);
        });
        connect(pane, &VideoPane::closeRequested, this, [this, pane]() {
            removePane(pane);
        });
        if (!mAudioPane) {
            selectAudio(pane);
        }
    }
    updateLayout();
    if (overflow > 0) {
        mMessage->setText(i18n("The wall holds up to %1 video panes. Close a pane to add another.", MaxPaneCount));
        mMessage->show();
    } else if (skipped > 0) {
        mMessage->setText(i18n("Only video files can be added to the wall. Open images with View."));
        mMessage->show();
    }
    Q_EMIT paneCountChanged(mPanes.count());
}

void VideoWallPage::selectAudio(VideoPane *pane)
{
    // Mute everyone first, so changing selection never briefly mixes audio.
    for (VideoPane *other : std::as_const(mPanes)) {
        other->setAudible(false);
    }
    mAudioPane = pane;
    if (pane) {
        pane->setAudible(true);
    }
}

void VideoWallPage::pauseAll()
{
    for (VideoPane *pane : std::as_const(mPanes)) {
        pane->pause();
    }
}

void VideoWallPage::clear()
{
    const auto panes = mPanes;
    mPanes.clear();
    mAudioPane = nullptr;
    for (VideoPane *pane : panes) {
        pane->stop();
        delete pane;
    }
    updateLayout();
    Q_EMIT paneCountChanged(0);
}

void VideoWallPage::removePane(VideoPane *pane)
{
    const bool wasAudible = pane == mAudioPane;
    mPanes.removeOne(pane);
    pane->stop();
    pane->hide();
    pane->deleteLater();
    if (wasAudible) {
        selectAudio(mPanes.isEmpty() ? nullptr : mPanes.first());
    }
    updateLayout();
    Q_EMIT paneCountChanged(mPanes.count());
}

int VideoWallPage::paneCount() const
{
    return mPanes.count();
}

QList<QUrl> VideoWallPage::urls() const
{
    QList<QUrl> result;
    for (VideoPane *pane : std::as_const(mPanes)) {
        result.append(pane->url());
    }
    return result;
}

void VideoWallPage::updateLayout()
{
    while (QLayoutItem *item = mGrid->takeAt(0)) {
        delete item;
    }
    const int columns = mPanes.count() <= 1 ? 1 : (mPanes.count() <= 4 ? 2 : 3);
    for (int i = 0; i < MaxPaneCount; ++i) {
        mGrid->setColumnStretch(i, i < columns ? 1 : 0);
        mGrid->setRowStretch(i, i < (mPanes.count() + columns - 1) / columns ? 1 : 0);
    }
    for (int i = 0; i < mPanes.count(); ++i) {
        mGrid->addWidget(mPanes[i], i / columns, i % columns);
        mPanes[i]->show();
    }
    mPauseButton->setEnabled(!mPanes.isEmpty());
    mClearButton->setEnabled(!mPanes.isEmpty());
    mMessage->setText(i18n("Select videos in the browser and click Add selected, double-click a video, or drop videos here.\n"
                         "Each pane plays independently. Click Listen to choose its sound."));
    mMessage->setVisible(mPanes.isEmpty());
}

void VideoWallPage::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void VideoWallPage::dropEvent(QDropEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        addUrls(event->mimeData()->urls());
        event->acceptProposedAction();
    }
}
}

#include "moc_videowallpage.cpp"
