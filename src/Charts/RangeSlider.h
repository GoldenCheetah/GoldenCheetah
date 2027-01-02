// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef _GC_RangeSlider_h
#define _GC_RangeSlider_h 1

#include "qxtspanslider.h"

// Picks the part of something that is shown, from 0 to how long it is
class RangeSlider : public QxtSpanSlider
{
    Q_OBJECT

    public:

        RangeSlider(QWidget *parent = nullptr);

        // It goes on to show all of it if it did, and if it is another length unless that is to be kept
        void setLength(int length, bool keep);
        void setAll() { setSpan(minimum(), maximum()); }
        void slide(int by);             // in twentieths of what is shown, or as far as there is
        bool isAll() const { return lowerValue() == minimum() && upperValue() == maximum(); }
};

#endif
