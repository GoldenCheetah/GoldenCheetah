// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_ChartRows_h
#define GC_ChartEngine_ChartRows_h

#include "ChartSpec.h"
#include <QList>

namespace ChartEngine {

// Can these be lanes? Every series is of one activity, in the order it was recorded, and they have an x axis in common
bool laned(const QList<ChartSpec> &plots);

// The same plots for each part of the x axis that is this long, in its units, and how many rows that made. They have the
// same samples. Only along time, unless it is said that any will do
QList<ChartSpec> inRows(const QList<ChartSpec> &plots, double each, int &rows, bool any = false);

}
#endif
