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
    pace_.setSingleShot(true);
    pace_.setInterval(16);
    connect(&pace_, &QTimer::timeout, this, [this]() { pass(double(clock_.nsecsElapsed()) / 1e6); });
}

void ChartGroup::setPaced(bool on)
{
    paced_ = on;
    legend_.setPaced(on);
    for (auto &s : scenes_) s->setPaced(on);
}

void ChartGroup::pass(double ms)
{
    clock_.start();
    int what = joined() && legend_.pass(ms) ? ChartScene::Overlay : ChartScene::Nothing;
    what |= pointed();
    for (auto &s : scenes_) what |= s->pass(ms);
    tell(what);
    wind();
}

// for as long as something in a legend waits
void ChartGroup::wind()
{
    if (!paced_ || pace_.isActive()) return;
    if (!(joined() && legend_.busy()) && std::none_of(scenes_.begin(), scenes_.end(), [](const auto &s) { return s->busy(); })) return;
    startClock();
}

void ChartGroup::startClock()
{
    clock_.start();
    pace_.start();
}

void ChartGroup::tell(int what)
{
    if (what == ChartScene::Nothing) return;
    emit changed(what);
    // whether anything waits is only known once it has been drawn
    if (paced_ && !pace_.isActive()) startClock();
}

ChartScene *ChartGroup::add()
{
    scenes_.push_back(std::make_unique<ChartScene>());
    ChartScene *s = scenes_.back().get();
    s->setAnimated(animated_);
    s->setGrain(grain_);
    s->setActions(actions_);
    s->setPaced(paced_);
    s->setNamed(!joined());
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

void ChartGroup::share(const QRectF &area, bool sideways, double seen)
{
    const bool sized = area.size() != area_.size() || seen != seen_;
    sideways_ = sideways;
    area_ = area;
    seen_ = seen;
    place();
    if (sized && joined()) arrange(); // what is written on an axis may take more room now
    tell(ChartScene::Everything);
}

void ChartGroup::place()
{
    const int n = count(), each = this->each();
    if (!n) return;
    for (auto &s : scenes_) tell(s->setNamed(!joined()));
    if (!joined()) {
        for (int i = 0; i < n; i++)
            scene(i)->setRect(sideways_ ? QRectF(area_.left() + area_.width() * i / n, area_.top(), area_.width() / n, area_.height())
                                        : QRectF(area_.left(), area_.top() + area_.height() * i / n, area_.width(), area_.height() / n));
        return;
    }
    // a lane with nothing in it is not there, and others may have more in them than their plot
    const double under = legendHeight(), high = (seen_ > 0 ? std::max(seen_ - under, area_.height()) : std::max(1.0, area_.height() - under)) / rows_;
    for (int r = 0; r < rows_; r++) {
        const auto lane = [&](int k) { return scene(r * each + k); };
        int all = 0;
        for (int k = 0; k < each; k++) all += lane(k)->blank();
        const auto blank = [&](int k) { return all < each && lane(k)->blank(); }; // unless they all are
        const auto needs = [&](int k) { return each > 1 ? std::max(0.0, lane(k)->needs()) : 0; };
        double taken = 0;
        int full = 0;
        for (int k = 0; k < each; k++) if (!blank(k)) { taken += needs(k); full++; }
        const double share = std::max(1.0, (high - taken) / full);
        double top = area_.top() + under + high * r;
        for (int k = 0; k < each; k++) {
            const double h = blank(k) ? 0 : share + needs(k);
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
    for (auto &s : scenes_) s->setNamed(!joined());
}

// Which each series is when there are several plots of their own, as they have the same ones when they are of intervals that are
// compared. Two intervals can have the same name
static QStringList plotsOf(const std::vector<std::unique_ptr<ChartScene>> &scenes)
{
    QStringList all;
    for (const auto &s : scenes) {
        QString name = s->spec().panel;
        while (all.contains(name)) name += "+";
        all << name;
    }
    return all;
}

ChartGroup::Toggled ChartGroup::toggled() const
{
    Toggled all;
    if (!count()) return all;
    all.chart = scene()->spec().chart;
    all.apart = !joined() && count() > 1;
    const QStringList plots = all.apart ? plotsOf(scenes_) : QStringList();
    for (int i = 0; i < count(); i++) {
        all.hidden[plots.value(i)].insert(scene(i)->toggled());
        if (!all.apart && scene(i)->spec().find(scene(i)->front())) all.front << scene(i)->front();
    }
    return all;
}

void ChartGroup::setToggled(const Toggled &was)
{
    if (was.hidden.isEmpty() || !count() || scene()->spec().chart != was.chart) return;
    const bool apart = !joined() && count() > 1;
    if (was.apart && !apart) return;
    const QStringList plots = was.apart ? plotsOf(scenes_) : QStringList();
    for (int i = 0; i < count(); i++) {
        ChartScene *s = scene(i);
        s->setToggled(was.hidden.value(plots.value(i)));
        if (apart) continue;
        QString front;
        for (const QString &id : was.front) if (s->spec().find(id)) front = id;
        if (s->front() != front) s->setFront(front);
    }
}

// their plots begin and end at the same place across
void ChartGroup::line()
{
    double left = 0, right = 0;
    if (joined()) for (auto &s : scenes_) { left = std::max(left, s->sides().first); right = std::max(right, s->sides().second); }
    for (auto &s : scenes_) tell(s->setSides(left, right));
    sides_ = { left, right };
}

// ---- one legend for all of them ----------------------------------------------

double ChartGroup::legendHeight() const { return joined() && legend_.height() > 0 ? legend_.height() + gl_margin : 0; }

// where what is under it can be seen
QRectF ChartGroup::window() const
{
    const double top = seen_ > 0 ? 0 : area_.top(), under = legendHeight();
    return QRectF(area_.left(), top + under, area_.width(), (seen_ > 0 ? seen_ : area_.height()) - under);
}

QRectF ChartGroup::legendRect() const { return QRectF(area_.left(), window().top() - legendHeight(), area_.width(), legendHeight()); }

std::vector<const ChartScene *> ChartGroup::row(int r) const
{
    std::vector<const ChartScene *> all;
    for (int k = 0; k < each() && r * each() + k < count(); k++) all.push_back(scene(r * each() + k));
    return all;
}

bool ChartGroup::layoutLegend()
{
    const double was = legendHeight();
    if (!joined() || !count()) { legend_.clear(); return was != 0; }
    const ChartSpec &spec = scene()->spec();
    const double top = seen_ > 0 ? 0 : area_.top(), high = seen_ > 0 ? seen_ : area_.height();
    const QRectF at(QPointF(area_.left() + sides_.first, top + gl_margin), QPointF(std::max(area_.right() - sides_.second, area_.left() + sides_.first + 1), top + high));
    legend_.layout(ChartScene::entries(row()), spec.theme, spec.scale, { at, at.height(), spec.tile, scene()->widestEnd() });
    rankLegend();
    return legendHeight() != was;
}

void ChartGroup::rankLegend() { legend_.rank(ChartScene::ranks(row(), legend_)); }

// what is pointed at in it is in front in all of them, and the others are grey
int ChartGroup::pointed()
{
    if (!joined()) return ChartScene::Nothing;
    const QStringList all = ChartScene::pointed(row(), legend_);
    int what = ChartScene::Nothing;
    for (auto &s : scenes_) what |= s->setPointed(all);
    return what;
}

// The values are of the row that the pointer is in, and the averages are of them all
Legend::Values ChartGroup::values() const
{
    const auto in = std::find_if(scenes_.begin(), scenes_.end(), [](const auto &s) { return s->pointing(); });
    return ChartScene::values(row(), row(in == scenes_.end() ? 0 : int(in - scenes_.begin()) / each()), legend_);
}

bool ChartGroup::overLegend(QPointF at) const
{
    const QRectF r = legendRect();
    return r.height() > 0 && at.y() >= r.top() && at.y() < r.bottom();
}

bool ChartGroup::pressLegend(QPointF at)
{
    const Legend::Hit hit = legend_.press(at);
    if (hit == Legend::Nothing) return false;
    std::vector<ChartScene *> all;
    for (auto &s : scenes_) all.push_back(s.get());
    const bool one = hit == Legend::Name && legend_.over() && !legend_.over()->key;
    tell(ChartScene::act(all, row(), legend_, hit));
    // the keyboard goes on from there
    if (one && !(keyed_ && keyed_->keepsAny())) for (int k = 0; k < each(); k++) if (scene(k)->keepsAny()) {
        if (keyed_) tell(keyed_->leave());
        keyed_ = scene(k);
        break;
    }
    if (hit != Legend::More) {
        rankLegend();
        arrange();
        link(keyed_ ? keyed_ : scene());
    }
    pointed();
    tell(ChartScene::Everything);
    return true;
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
    const int each = this->each();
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
    if (joined()) place();
    line();
    // which is as wide as the plots, and as high as it needs, and they are as high as it leaves them
    for (int i = 0; layoutLegend() && joined() && i < 3; i++) { place(); line(); }
    needs_ = needs();
    keepKeys();
}

// the keyboard is in one that can be seen: the nearest, when that it was in has been hidden
void ChartGroup::keepKeys()
{
    if (!keyed_ || !keyed_->rect().isEmpty()) return;
    const int was = int(std::find_if(scenes_.begin(), scenes_.end(), [this](const auto &s) { return s.get() == keyed_; }) - scenes_.begin());
    for (int by = 1; by < count(); by++) for (int to : { was + by, was - by }) {
        if (to < 0 || to >= count() || scene(to)->rect().isEmpty()) continue;
        tell(keyed_->leave());
        keyed_ = scene(to);
        return;
    }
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
    int to = int(std::find_if(scenes_.begin(), scenes_.end(), [this](const auto &s) { return s.get() == keyed_; }) - scenes_.begin()) + by;
    while (to >= 0 && to < count() && scene(to)->rect().isEmpty()) to += by; // it is hidden
    if (to < 0 || to >= count()) return false;
    tell(keyed_->leave());
    keyed_ = scene(to);
    emit reached(keyed_->rect());
    return true;
}

// Left and right go on from one row to the next. Nothing if the key is not for that
std::optional<bool> ChartGroup::keyRow(int key, bool shift)
{
    const int each = this->each();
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
    const QString what = s->takeAction();
    if (const auto line = s->takePlaced()) emit placed(line->axis, line->at, line->change);
    else if (!what.isEmpty()) emit acted(what);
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

// those that scroll do so under the legend
void ChartGroup::drawScenes(DrawList &list, const QRectF &seen, void (ChartScene::*draw)(DrawList &) const) const
{
    const QRectF in = legendHeight() > 0 ? seen.intersected(window()) : seen;
    const size_t first = list.size();
    for (auto &s : scenes_) if (s->rect().intersects(in)) (s.get()->*draw)(list);
    if (legendHeight() > 0) within(list, first, window());
}

void ChartGroup::draw(DrawList &list, const QRectF &seen) const
{
    drawScenes(list, seen, &ChartScene::draw);
    if (const QRectF at = legendRect(); legendHeight() > 0) {
        list.push_back(Clip { at });
        list.push_back(Shape { Shape::Rect, at.topLeft(), at.bottomRight(), scene()->spec().theme.background, QColor(), 1, {} });
    }
    drawLegend(list, &Legend::draw);
}

void ChartGroup::drawLegend(DrawList &list, void (Legend::*draw)(DrawList &, const Legend::Values &) const) const
{
    if (legendHeight() <= 0) return;
    list.push_back(Clip { legendRect() });
    (legend_.*draw)(list, values());
    list.push_back(Clip {});
}

void ChartGroup::drawOverlay(DrawList &list, const QRectF &seen) const
{
    drawScenes(list, seen, &ChartScene::drawOverlay);
    drawLegend(list, &Legend::drawOverlay);
}

void ChartGroup::drawWords(DrawList &list, const QRectF &seen) const
{
    drawScenes(list, seen, &ChartScene::drawWords);
    drawLegend(list, &Legend::drawWords);
}

ChartScene *ChartGroup::under(QPointF at) const
{
    if (overLegend(at)) return nullptr;
    for (auto s = scenes_.rbegin(); s != scenes_.rend(); ++s) if ((*s)->rect().contains(at)) return s->get();
    return nullptr;
}

void ChartGroup::enter(ChartScene *s)
{
    if (over_ && over_ != s) { tell(over_->leave()); link(over_); }
    over_ = s;
    if (!s || s == keyed_ || !joined()) return;
    // they are one chart, so the keyboard goes on from the mouse
    if (keyed_) tell(keyed_->leave());
    keyed_ = s;
}

bool ChartGroup::move(QPointF at)
{
    // whatever took the press has the mouse until the button is let go
    ChartScene *s = pressed_ ? pressed_ : under(at);
    enter(s);
    if (joined()) {
        const bool on = !pressed_ && overLegend(at), was = legend_.within();
        if (on) legend_.move(at); else if (was) legend_.leave();
        tell(pointed() | (on || was ? ChartScene::Overlay : ChartScene::Nothing));
        if (on) return true;
    }
    if (s) {
        picking_ = false;
        tell(s->move(at));
        if (rows_ > 1 && s == pressed_ && s->sizing()) {
            // it goes on into whichever row the mouse is in, or is nearest to
            ChartScene *row = s;
            double least = 1e99;
            for (auto &o : scenes_) if (const double away = std::max({ 0.0, o->rect().top() - at.y(), at.y() - o->rect().bottom() }); away < least && !o->rect().isEmpty()) { least = away; row = o.get(); }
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
    if (overLegend(at)) return pressLegend(at);
    if (still_ || !s || !s->press(at)) return false;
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
    // a line stays only where there is something for it to be on
    if (std::none_of(scenes_.begin(), scenes_.end(), [at](const auto &o) { return o->plot().contains(at); })) s->takePlaced();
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
    if (overLegend(at)) { pressLegend(at); return; } // it was two clicks
    if (ChartScene *s = still_ ? nullptr : under(at)) { tell(s->doubleClick(at)); link(s); act(s); }
}

bool ChartGroup::wheel(QPointF at, double steps, bool zoom)
{
    ChartScene *s = still_ ? nullptr : under(at);
    const auto wanted = s ? s->wheel(at, steps, zoom) : std::nullopt;
    if (wanted) { tell(*wanted); link(s); }
    return wanted.has_value();
}

void ChartGroup::leave()
{
    if (pressed_) return;
    enter(nullptr);
    if (!joined() || !legend_.within()) return;
    legend_.leave();
    tell(pointed() | ChartScene::Overlay);
}

bool ChartGroup::key(int key, bool shift)
{
    if (pressed_ && key == Qt::Key_Escape) { drop(true); return true; }
    if (!count() || pressed_ || still_) return false;
    if (!keyed_) keyed_ = scene();
    keepKeys();
    if (rows_ > 1) if (const auto done = keyRow(key, shift)) return *done;
    // what is selected may be in other rows than the pointer, or in a lane that has something in it when this has not
    if (!keyed_->linked().stretch) for (const ChartScene::Action &a : actions_) if (a.key == key) for (auto &s : scenes_) if (s->linked().stretch && (rows_ > 1 || s->follows(*keyed_))) { s->key(key, false); act(s.get()); return true; }
    // what is kept in front is so in all of them
    if (joined() && key == Qt::Key_Escape && keyed_->letsKept() && std::any_of(scenes_.begin(), scenes_.end(), [](const auto &s) { return s->keepsAny(); })) {
        for (auto &s : scenes_) tell(s->letKept());
        link(keyed_);
        return true;
    }
    auto wanted = keyed_->key(key, shift);
    // what is hidden may be in other lanes
    if (joined() && shift && key == Qt::Key_H) for (auto &s : scenes_) if (const auto one = s->key(key, shift)) wanted = one;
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
    if (joined()) {
        if (rows_ > 1) for (auto &s : scenes_) if (s.get() != from) tell(s->mirror(*from));
        rankLegend();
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
