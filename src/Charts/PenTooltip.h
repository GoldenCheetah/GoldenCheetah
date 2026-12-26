/*
 * Copyright (c) 2006 Sean C. Rhea (srhea@srhea.net)
 *               2011 Mark Liversedge (liversedge@gmail.com)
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

#ifndef _GC_PenTooltip_h
#define _GC_PenTooltip_h 1

#include "GoldenCheetah.h"
#include "Colors.h"
#include "Settings.h"

#include <qwt_plot_zoomer.h>
#include <qwt_text.h>

class penTooltip: public QwtPlotZoomer
{
    public:
         penTooltip(QWidget *canvas): QwtPlotZoomer(canvas), tip("") {
             // With some versions of Qt/Qwt, setting this to AlwaysOn
             // causes an infinite recursion.
             //setTrackerMode(AlwaysOn);
             setTrackerMode(AlwaysOn);
         }

        virtual QRect trackerRect(const QFont &font) const
        {
            return QwtPlotPicker::trackerRect(font).adjusted(-3,-3,3,3);
        }

        virtual QwtText trackerText(const QPoint &/*pos*/) const {
            QwtText text(tip);

            QFont stGiles;
            stGiles.fromString(appsettings->value(this, GC_FONT_CHARTLABELS, QFont().toString()).toString());
            stGiles.setPointSize(appsettings->value(NULL, GC_FONT_CHARTLABELS_SIZE, 8).toInt());
            stGiles.setWeight(QFont::Bold);
            text.setFont(stGiles);

            text.setBackgroundBrush(QBrush( GColor(CPLOTMARKER)));
            text.setColor(GColor(CRIDEPLOTBACKGROUND));
            text.setBorderRadius(6);
            text.setRenderFlags(Qt::AlignCenter | Qt::AlignVCenter);
            return text;
        }

        void setFormat(QString fmt) { format = fmt; }
        void setText(QString txt) { tip = txt; }

    private:
        QString format;
        QString tip;
};

#endif
