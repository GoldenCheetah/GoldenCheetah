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
    s->setActions(actions_);
    return s;
}

void ChartGroup::setCount(int count)
{
    while (this->count() < count) add();
    if (this->count() == count) return;
    // the mouse may be over one of those that go
    hold_.stop();
    over_ = pressed_ = keyed_ = nullptr;
    from_ = chosen_ = nullptr;
    scenes_.resize(size_t(count));
    tell(ChartScene::Everything);
}

void ChartGroup::share(const QRectF &area, bool sideways)
{
    const bool sized = area.size() != area_.size();
    sideways_ = sideways;
    area_ = area;
    place();
    if (sized && (lanes_ || rows_ > 1)) arrange(); // what is written on an axis may take more room now
    tell(ChartScene::Everything);
}

void ChartGroup::place()
{
    const int n = count(), each = n / rows_;
    if (!n) return;
    if (!lanes_ && rows_ == 1) {
        for (int i = 0; i < n; i++)
            scene(i)->setRect(sideways_ ? QRectF(area_.left() + area_.width() * i / n, area_.top(), area_.width() / n, area_.height())
                                        : QRectF(area_.left(), area_.top() + area_.height() * i / n, area_.width(), area_.height() / n));
        return;
    }
    // a lane with nothing in it only needs room for its name, and others may have more in them than their plot
    const double high = area_.height() / rows_;
    for (int r = 0; r < rows_; r++) {
        const auto lane = [&](int k) { return scene(r * each + k); };
        const auto blank = [&](int k) { return each > 1 && lane(k)->blank(); };
        double taken = 0;
        int full = 0;
        for (int k = 0; k < each; k++) { if (each > 1) taken += lane(k)->needs(); full += !blank(k); }
        const double share = full ? std::max(1.0, (high - taken) / full) : 0;
        double top = area_.top() + high * r;
        for (int k = 0; k < each; k++) {
            const double h = (blank(k) ? 0 : share) + (each > 1 ? lane(k)->needs() : 0);
            lane(k)->setRect(QRectF(area_.left(), top, area_.width(), h));
            top += h;
        }
    }
}

void ChartGroup::setShape(int rows, bool lanes)
{
    rows_ = std::max(1, rows);
    lanes_ = lanes;
    run_.reset();
    picking_ = false;
}

// their plots begin and end at the same place across
void ChartGroup::line()
{
    double left = 0, right = 0;
    const bool lined = lanes_ || rows_ > 1;
    if (lined) for (auto &s : scenes_) { left = std::max(left, s->sides().first); right = std::max(right, s->sides().second); }
    for (auto &s : scenes_) tell(s->setSides(left, right));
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
    sideways_ = true;
    for (int i = 0; i < n; i++)
        scene(i)->setRect(QRectF(area.left() + area.width() * (i % across) / across, area.top() + area.height() * (i / across) / std::max(1, down),
                                 area.width() / across, area.height() / std::max(1, down)));
    tell(ChartScene::Everything);
}

void ChartGroup::arrange()
{
    const int each = std::max(1, count() / rows_);
    // whether it is the first and the last of those with the same x axis that have something in them, or of them all when none has
    const auto ends = [&](int i) {
        QVector<int> with;
        if (rows_ > 1) for (int k = i - i % each; k < i - i % each + each; k++) with << k;
        else for (int k = 0; k < count(); k++) if (k == i || (!sideways_ && scene(i)->follows(*scene(k)))) with << k;
        QVector<int> some = with;
        some.removeIf([&](int k) { return scene(k)->blank(); });
        if (some.isEmpty()) some = with;
        return std::pair(some.first() == i, some.last() == i);
    };
    if (rows_ > 1) {
        // the bar is over the first row that has some of what is selected
        int top = -1;
        for (int i = 0; i < count(); i++) {
            scene(i)->setZooms(false);
            if (i >= each) tell(scene(i)->mirror(*scene(i % each)));
            if (top < 0 && scene(i)->selecting() && ends(i).first) top = i;
        }
        for (int i = 0; i < count(); i++) tell(scene(i)->setEdges(i == top, ends(i).second, each > 1));
    } else for (int i = 0; i < count(); i++) {
        const auto [first, last] = ends(i);
        scene(i)->setZooms(true);
        tell(scene(i)->setEdges(first, last, lanes_));
    }
    if (lanes_ || rows_ > 1) place();
    line();
    needs_ = needs();
}

QVector<double> ChartGroup::needs() const
{
    QVector<double> all;
    for (auto &s : scenes_) all << s->needs();
    return all;
}

void ChartGroup::run(double from, double to)
{
    run_ = Range { std::min(from, to), std::max(from, to) };
    // no further than there is
    const double by = std::max(0.0, scene()->whole().from - run_->from) - std::max(0.0, run_->to - scene(count() - 1)->whole().to);
    run_ = Range { run_->from + by, run_->to + by };
    for (auto &s : scenes_) tell(s->pick(run_));
}

void ChartGroup::stopRun()
{
    run_.reset();
    picking_ = false; // the keyboard starts another
    for (auto &s : scenes_) tell(s->pick(std::nullopt));
    arrange();
}

// the keyboard goes on to another, if there is one so many further on
bool ChartGroup::keyOn(int by)
{
    const int to = int(std::find_if(scenes_.begin(), scenes_.end(), [this](const auto &s) { return s.get() == keyed_; }) - scenes_.begin()) + by;
    if (to < 0 || to >= count()) return false;
    tell(keyed_->leave());
    keyed_ = scene(to);
    emit reached(keyed_->rect());
    return true;
}

// Left and right go on from one row to the next. Nothing if the key is not for that
std::optional<bool> ChartGroup::keyRow(int key, bool shift)
{
    const int each = count() / rows_;
    if (key == Qt::Key_Escape) {
        if (keyed_->pinned() || !run_) return std::nullopt;
        stopRun();
        link(keyed_);
        return true;
    }
    if (key != Qt::Key_Left && key != Qt::Key_Right) return std::nullopt;
    const std::optional<double> was = keyed_->pointerX();
    tell(keyed_->key(key, false).value_or(ChartScene::Nothing));
    if (was && keyed_->pointerX() == was) {
        if (!keyOn(key == Qt::Key_Left ? -each : each)) return true;
        tell(keyed_->pointTo(key == Qt::Key_Left ? keyed_->whole().to : keyed_->whole().from));
    }
    const std::optional<double> now = keyed_->pointerX();
    if (shift && now) {
        if (!picking_) runStart_ = was.value_or(*now);
        run(runStart_, *now);
        arrange();
    }
    picking_ = shift;
    link(keyed_);
    return true;
}

void ChartGroup::setActions(const QVector<ChartScene::Action> &actions)
{
    actions_ = actions;
    for (auto &s : scenes_) tell(s->setActions(actions));
}

void ChartGroup::deselect()
{
    if (rows_ > 1) { const bool some = run_.has_value(); stopRun(); if (some) link(scene()); return; }
    for (auto &s : scenes_) {
        if (!s->selecting()) continue;
        tell(s->deselect());
        link(s.get());
    }
}

// last, because whoever hears it may delete the chart
void ChartGroup::act(ChartScene *s)
{
    if (const QString what = s->takeAction(); !what.isEmpty()) emit acted(what);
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

void ChartGroup::enter(ChartScene *s)
{
    if (over_ && over_ != s) { tell(over_->leave()); link(over_); }
    over_ = s;
    if (!s || s == keyed_ || (rows_ == 1 && !lanes_)) return;
    // they are one chart, so the keyboard goes on from the mouse
    if (keyed_) tell(keyed_->leave());
    keyed_ = s;
}

bool ChartGroup::move(QPointF at)
{
    // whatever took the press has the mouse until the button is let go
    ChartScene *s = pressed_ ? pressed_ : under(at);
    enter(s);
    if (s) {
        picking_ = false;
        tell(s->move(at));
        if (rows_ > 1 && s == pressed_ && s->sizing()) {
            // it goes on into whichever row the mouse is in, or is nearest to
            ChartScene *row = s;
            double least = 1e99;
            for (auto &o : scenes_) if (const double away = std::max({ 0.0, o->rect().top() - at.y(), at.y() - o->rect().bottom() }); away < least) { least = away; row = o.get(); }
            const double x = row->xAt(at);
            if (s->shifting() && runWas_) run(runWas_->from + x - runStart_, runWas_->to + x - runStart_);
            else run(runStart_, x);
        }
        link(s);
    }
    return s;
}

bool ChartGroup::press(QPointF at)
{
    ChartScene *s = under(at);
    enter(s); // it may have come here without moving
    if (!s || !s->press(at)) return false;
    pressed_ = keyed_ = s;
    picking_ = false;
    runWas_ = run_;
    runStart_ = s->xAt(at);
    hold_.start();
    tell(ChartScene::Everything);
    link(s);
    return true;
}

bool ChartGroup::release(QPointF at)
{
    hold_.stop();
    emit holding(false);
    ChartScene *s = pressed_;
    if (!s) return false;
    const bool sized = rows_ > 1 && s->sizing();
    if (sized) move(at);
    pressed_ = nullptr;
    tell(s->release(at));
    if (sized && run_) for (auto &o : scenes_) tell(o->pick(run_));
    if (sized) arrange();
    link(s);
    const ChartScene::Pick pick = s->clicked();
    // last, because whoever hears it may delete the chart
    if (pick.sample >= 0) emit clicked(s, pick.series, pick.sample);
    else act(s);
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
    if (!pressed_) enter(nullptr);
}

bool ChartGroup::key(int key, bool shift)
{
    if (pressed_ && key == Qt::Key_Escape) { drop(true); return true; }
    if (!count() || pressed_) return false;
    if (!keyed_) keyed_ = scene();
    if (rows_ > 1) if (const auto done = keyRow(key, shift)) return *done;
    // what is selected may be in other rows than the pointer, or in a lane that has something in it when this has not
    if (!keyed_->linked().stretch) for (const ChartScene::Action &a : actions_) if (a.key == key) for (auto &s : scenes_) if (s->linked().stretch && (rows_ > 1 || s->follows(*keyed_))) { s->key(key, false); act(s.get()); return true; }
    auto wanted = keyed_->key(key, shift);
    // up and down go on to the next chart
    if (!wanted && (key == Qt::Key_Up || key == Qt::Key_Down)) {
        if (!keyOn(key == Qt::Key_Down ? 1 : -1)) return false;
        wanted = ChartScene::Everything;
    }
    if (!wanted) return false;
    tell(*wanted);
    link(keyed_);
    act(keyed_);
    return true;
}

QString ChartGroup::sentence() const
{
    const ChartScene *s = keyed_ ? keyed_ : count() ? scene() : nullptr;
    if (!s) return QString();
    const QString what = s->sentence();
    return s->spec().panel.isEmpty() ? what : s->spec().panel + ". " + what;
}

void ChartGroup::link(const ChartScene *from)
{
    for (auto &s : scenes_) if (s.get() != from) tell(s->follow(*from));
    if (from->reselected() && (from == chosen_ || from->linked().stretch)) chosen_ = from; // a box on a scatter is no stretch
    for (auto &s : scenes_) s->settle();
    from_ = from;
    if (lanes_ || rows_ > 1) {
        if (rows_ > 1) for (auto &s : scenes_) if (s.get() != from) tell(s->mirror(*from));
        if (!pressed_ && needs() != needs_) { arrange(); tell(ChartScene::Everything); }
    }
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
    if (chosen_ && !linked_.stretch) for (auto &s : scenes_) if (s->selecting() && s->follows(*chosen_)) if ((linked_.stretch = s->linked().stretch)) break; // what it was of may be hidden now
    if (rows_ > 1) {
        linked_.stretch.reset();
        if (run_) for (auto &s : scenes_) if (const auto some = s->linked().stretch) linked_.stretch = linked_.stretch ? Range { std::min(linked_.stretch->from, some->from), std::max(linked_.stretch->to, some->to) } : *some;
    }
    for (auto &s : scenes_) {
        ChartScene::Linked l = outside_;
        if (linked_.moment && s.get() != from_ && !s->follows(*from_)) l.moment = linked_.moment;
        if (linked_.stretch && !l.pointed) l.stretch = linked_.stretch;
        tell(s->setLinked(l));
    }
}

void ChartGroup::setOver(const QVector<SeriesSpec> &series)
{
    for (auto &s : scenes_) tell(s->setOver(series));
}

void ChartGroup::forget()
{
    drop(false);
    leave();
}

void ChartGroup::drop(bool undo)
{
    hold_.stop();
    ChartScene *s = std::exchange(pressed_, nullptr);
    if (!s) return;
    emit holding(false);
    const bool sized = rows_ > 1 && s->sizing();
    tell(s->drop(undo));
    if (sized && undo) run_ = runWas_;
    if (sized) { for (auto &o : scenes_) tell(o->pick(run_)); arrange(); }
    link(s);
}

}
