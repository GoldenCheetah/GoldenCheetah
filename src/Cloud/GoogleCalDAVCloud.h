/*
 * Copyright (c) 2026 Joachim Kohlhammer (joachim.kohlhammer@gmx.de)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation; either version 2 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc., 51
 * Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 */

#ifndef GC_GoogleCalDAVCloud_h
#define GC_GoogleCalDAVCloud_h

#include "CloudService.h"

class GoogleCalDAVCloud : public CloudService {
    Q_OBJECT

    public:
        GoogleCalDAVCloud(Context *context);
        ~GoogleCalDAVCloud();

        CloudService *clone(Context *context) override;

        int type() const override;
        int capabilities() const override;
        QString id() const override;
        QString uiName() const override;
        QString description() const override;

        QImage logo() const override;

        QString customAuthActionLabel() const override;
        bool doCustomAuthAction(QWidget *parent, QStringList &errors) override;

    private:
        Context *context;
};

#endif
