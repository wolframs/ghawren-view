/*
    SPDX-License-Identifier: GPL-2.0-or-later
*/
#ifndef VIDEOWALLPAGE_H
#define VIDEOWALLPAGE_H

#include <QList>
#include <QUrl>
#include <QWidget>

class QAction;
class QGridLayout;
class QLabel;
class QSplitter;
class QToolButton;

namespace Gwenview
{
class VideoPane;

/** A persistent set of independent players alongside the folder browser. */
class VideoWallPage : public QWidget
{
    Q_OBJECT
public:
    static constexpr int MaxPaneCount = 6;

    explicit VideoWallPage(QWidget *parent = nullptr);
    void attachBrowser(QWidget *browser);
    void setAddAction(QAction *action);
    void addUrls(const QList<QUrl> &urls);
    void pauseAll();
    void clear();
    int paneCount() const;
    QList<QUrl> urls() const;

Q_SIGNALS:
    void paneCountChanged(int count);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void selectAudio(VideoPane *pane);
    void removePane(VideoPane *pane);
    void updateLayout();

    QSplitter *mSplitter;
    QWidget *mWall;
    QGridLayout *mGrid;
    QLabel *mMessage;
    QToolButton *mAddButton;
    QToolButton *mPauseButton;
    QToolButton *mClearButton;
    QList<VideoPane *> mPanes;
    VideoPane *mAudioPane = nullptr;
};
}

#endif
