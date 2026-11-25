// vim: set tabstop=4 shiftwidth=4 expandtab:
/*
Gwenview: an image viewer
Copyright 2007 Aurélien Gâteau <agateau@kde.org>

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.

*/
#ifndef THUMBNAILVIEWHELPER_H
#define THUMBNAILVIEWHELPER_H

// Qt

// KF

// Local
#include <lib/thumbnailview/abstractthumbnailviewhelper.h>

class KActionCollection;
class QMenu;

namespace Gwenview
{
struct ThumbnailViewHelperPrivate;
class ThumbnailViewHelper : public AbstractThumbnailViewHelper
{
    Q_OBJECT
public:
    ThumbnailViewHelper(QObject *parent, KActionCollection *);
    ~ThumbnailViewHelper() override;

    void showContextMenu(QWidget *parent) override;

    void showMenuForUrlDroppedOnViewport(QWidget *parent, const QList<QUrl> &) override;

    void showMenuForUrlDroppedOnDir(QWidget *parent, const QList<QUrl> &, const QUrl &) override;

public Q_SLOTS:
    void setCurrentDirUrl(const QUrl &);

Q_SIGNALS:
    // Lets the window add entries that need more than an action, such as the
    // wall's folder split, at their place in the menu.
    void contextMenuExtending(QMenu *menu, QWidget *view);

private:
    ThumbnailViewHelperPrivate *const d;
};

} // namespace

#endif /* THUMBNAILVIEWHELPER_H */
