// SPDX-License-Identifier: GPL-2.0-or-later

#include "RangeSlider.h"

#include <QSignalBlocker>
#include <QStyle>
#include <QStyleFactory>

RangeSlider::RangeSlider(QWidget *parent) : QxtSpanSlider(Qt::Horizontal, parent)
{
    setFocusPolicy(Qt::NoFocus);
    setHandleMovementMode(QxtSpanSlider::NoOverlapping);
#ifdef Q_OS_MACOS
    // it is not drawn right in the style of the system
    QStyle *plain = QStyleFactory::create("fusion");
    plain->setParent(this);
    setStyle(plain);
#endif
    setAll();
}

void
RangeSlider::setLength(int length, bool keep)
{
    const QSignalBlocker quiet(this);
    const bool all = isAll();
    const int from = lowerValue(), to = upperValue();
    setRange(0, length);
    if (all || !keep) setAll();
    else setSpan(from, to);
}

void
RangeSlider::slide(int by)
{
    const int span = upperValue() - lowerValue();
    const int to = qBound(minimum(), lowerValue() + by * qMax(1, span / 20), maximum() - span);
    setSpan(to, to + span);
}
