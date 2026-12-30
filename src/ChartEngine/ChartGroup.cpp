// SPDX-License-Identifier: GPL-2.0-or-later
#include "ChartGroup.h"

namespace ChartEngine {

ChartGroup::ChartGroup(QObject *parent) : QObject(parent)
{
    hold_.setSingleShot(true);
    hold_.setInterval(400);
    connect(&hold_, &QTimer::timeout, this, [this]() {
        if (!pressed_) return;
        tell(pressed_->hold());
        if (pressed_->panning()) emit holding(true); // and not on a legend
    });
}

ChartScene *ChartGroup::add()
{
    scenes_.push_back(std::make_unique<ChartScene>());
    ChartScene *s = scenes_.back().get();
    s->setAnimated(animated_);
    s->setGrain(grain_);
    return s;
}

void ChartGroup::setCount(int count)
{
    while (this->count() < count) add();
    if (this->count() == count) return;
    // the mouse may be over one of those that go
    hold_.stop();
    over_ = pressed_ = nullptr;
    from_ = chosen_ = nullptr;
    scenes_.resize(size_t(count));
    tell(ChartScene::Everything);
}

void ChartGroup::share(const QRectF &area, bool sideways)
{
    const int n = count();
    for (int i = 0; i < n; i++)
        scene(i)->setRect(sideways ? QRectF(area.left() + area.width() * i / n, area.top(), area.width() / n, area.height())
                                   : QRectF(area.left(), area.top() + area.height() * i / n, area.width(), area.height() / n));
    tell(ChartScene::Everything);
}

void ChartGroup::spread(const QRectF &area)
{
    const int n = count();
    int across = 1;
    double best = 0;
    for (int c = 1; c <= n; c++) {
        const double size = std::min(area.width() / c, area.height() / ((n + c - 1) / c));
        if (size > best) { best = size; across = c; }
    }
    const int down = (n + across - 1) / across;
    for (int i = 0; i < n; i++)
        scene(i)->setRect(QRectF(area.left() + area.width() * (i % across) / across, area.top() + area.height() * (i / across) / std::max(1, down),
                                 area.width() / across, area.height() / std::max(1, down)));
    tell(ChartScene::Everything);
}

void ChartGroup::setAnimated(bool on)
{
    animated_ = on;
    for (auto &s : scenes_) s->setAnimated(on);
}

void ChartGroup::setGrain(double grain)
{
    grain_ = grain;
    for (auto &s : scenes_) s->setGrain(grain);
}

bool ChartGroup::moving() const
{
    for (auto &s : scenes_) if (s->moving()) return true;
    return false;
}

bool ChartGroup::advance(double ms)
{
    bool more = false;
    for (auto &s : scenes_) if (s->moving()) more |= s->advance(ms);
    return more;
}

void ChartGroup::draw(DrawList &list, const QRectF &seen) const
{
    for (auto &s : scenes_) if (s->rect().intersects(seen)) s->draw(list);
}

void ChartGroup::drawOverlay(DrawList &list, const QRectF &seen) const
{
    for (auto &s : scenes_) if (s->rect().intersects(seen)) s->drawOverlay(list);
}

ChartScene *ChartGroup::under(QPointF at) const
{
    for (auto s = scenes_.rbegin(); s != scenes_.rend(); ++s) if ((*s)->rect().contains(at)) return s->get();
    return nullptr;
}

bool ChartGroup::move(QPointF at)
{
    // whatever took the press has the mouse until the button is let go
    ChartScene *s = pressed_ ? pressed_ : under(at);
    if (over_ && over_ != s) { tell(over_->leave()); link(over_); }
    over_ = s;
    if (s) { tell(s->move(at)); link(s); }
    return s;
}

bool ChartGroup::press(QPointF at)
{
    ChartScene *s = under(at);
    if (!s || !s->press(at)) return false;
    pressed_ = s;
    hold_.start();
    tell(ChartScene::Everything);
    return true;
}

bool ChartGroup::release(QPointF at)
{
    hold_.stop();
    emit holding(false);
    ChartScene *s = pressed_;
    pressed_ = nullptr;
    if (!s) return false;
    tell(s->release(at));
    link(s);
    const ChartScene::Pick pick = s->clicked();
    // last, because whoever hears it may delete the chart
    if (pick.sample >= 0) emit clicked(s, pick.series, pick.sample);
    return true;
}

void ChartGroup::doubleClick(QPointF at)
{
    hold_.stop();
    pressed_ = nullptr;
    if (ChartScene *s = under(at)) { tell(s->doubleClick(at)); link(s); }
}

bool ChartGroup::wheel(QPointF at, double steps, bool zoom)
{
    ChartScene *s = under(at);
    const auto wanted = s ? s->wheel(at, steps, zoom) : std::nullopt;
    if (wanted) { tell(*wanted); link(s); }
    return wanted.has_value();
}

void ChartGroup::leave()
{
    if (over_ && !pressed_) { tell(over_->leave()); link(over_); over_ = nullptr; }
}

void ChartGroup::link(const ChartScene *from)
{
    for (auto &s : scenes_) if (s.get() != from) tell(s->follow(*from));
    if (from->reselected() && (from == chosen_ || from->linked().stretch)) chosen_ = from; // a box on a scatter is no stretch
    for (auto &s : scenes_) s->settle();
    from_ = from;
    const ChartScene::Linked was = linked_;
    share();
    if (linked_ != was) emit linked(linked_);
}

void ChartGroup::setLinked(const ChartScene::Linked &from)
{
    outside_ = from;
    share();
}

// Each has what another in here says, and else what comes from outside. An interval that is pointed at comes first
void ChartGroup::share()
{
    linked_ = from_ ? from_->linked() : ChartScene::Linked();
    linked_.stretch = chosen_ ? chosen_->linked().stretch : std::nullopt; // the pointer may be over another
    for (auto &s : scenes_) {
        ChartScene::Linked l = outside_;
        if (linked_.moment && s.get() != from_ && !s->follows(*from_)) l.moment = linked_.moment;
        if (linked_.stretch && !l.pointed) l.stretch = linked_.stretch;
        tell(s->setLinked(l));
    }
}

void ChartGroup::setTraces(const QVector<ChartScene::Trace> &traces)
{
    for (auto &s : scenes_) tell(s->setTraces(traces));
}

void ChartGroup::forget()
{
    hold_.stop();
    if (pressed_) emit holding(false);
    pressed_ = nullptr;
    leave();
}

}
