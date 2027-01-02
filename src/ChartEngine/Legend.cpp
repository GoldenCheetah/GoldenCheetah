// SPDX-License-Identifier: GPL-2.0-or-later
#include "Legend.h"

#include <QFontMetricsF>
#include <algorithm>
#include <numeric>

namespace ChartEngine {

namespace {

// in pixels, at a scale of 1
constexpr double gl_least = 96, gl_most = 190, gl_apart = 28; // how wide entries are, and how far apart
constexpr double gl_lowapart = 18, gl_rowapart = 8;     // those of the low form
constexpr double gl_under = 6, gl_lowunder = 4;         // from the number to the gauge
constexpr double gl_thin = 3, gl_thick = 6, gl_lowthick = 5;
constexpr double gl_below = 16, gl_lowbelow = 10;       // from the gauges to the plot
constexpr double gl_leastplot = 240, gl_leastpart = 1 / 3.0; // for the full form, and of what there would be with no legend
constexpr double gl_mark = 20, gl_markthin = 2;                         // the line of a key
constexpr double gl_after = 6, gl_between = 8;           // from that to its name, and from a name to the number beside it
constexpr double gl_leastname = 2;                      // of a name, in the height of its line, unless it is alone
constexpr double gl_quiet = 0.72, gl_half = 0.5;        // how strong the words are, and all of what is hidden
constexpr double gl_behind = 0.25, gl_kept = 0.5, gl_pin = 0.5; // and a gauge that is behind, what is under one that is kept, and the tick of a pin
constexpr double gl_large = 1.55, gl_low = 1.15, gl_end = 1.25; // how much larger than the words the numbers are, those of the low form, and the right end

constexpr double gl_rest = 250, gl_next = 60, gl_pace = 80; // ms: to rest on an entry, on another after it, and between words

double advance(const QFont &f, const QString &text) { return text.isEmpty() ? 0 : QFontMetricsF(f).horizontalAdvance(text); }

// with figures that are as wide as each other, so that nothing moves as they change
QFont larger(const QFont &from, double by, QFont::Weight weight)
{
    QFont f = from;
    if (f.pointSizeF() > 0) f.setPointSizeF(f.pointSizeF() * by); else f.setPixelSize(std::max(1, int(std::lround(f.pixelSize() * by))));
    f.setWeight(weight);
    f.setFeature("tnum", 1);
    return f;
}

void card(DrawList &list, const QRectF &r, const QColor &color, double radius)
{
    if (r.isEmpty()) return;
    Shape s { Shape::Card, r.topLeft(), r.bottomRight(), color, QColor(), 1, {} };
    s.radius = std::min({ radius, r.width() / 2, r.height() / 2 });
    list.push_back(s);
}

}

void Legend::clear()
{
    entries_.clear();
    boxes_.clear();
    endRect_ = QRectF();
    height_ = 0;
    pending_ = false; // it will not be drawn
    over_ = target_ = active_ = -1;
    overEye_ = false;
}

double Legend::wide(const Entry &e) const { return advance(low_ ? small_ : number_, e.widest); }
double Legend::unit(const Entry &e) const { return e.unit.isEmpty() ? 0 : 4 * scale_ + advance(theme_.legend, e.unit); }
double Legend::key(const Entry &e) const { return std::min((gl_mark + gl_after) * scale_ + advance(theme_.legend, e.name) + line_ + 4 * scale_, gl_most * scale_); }
double Legend::endWide() const
{
    const double what = advance(theme_.legend, room_.widest.what), of = advance(low_ ? theme_.legend : end_, room_.widest.of);
    return std::min(low_ ? what + 4 * scale_ + of : std::max(what, of), gl_most * scale_);
}

// a chart that is lower than this is not worth having a legend instead of
int Legend::rowsThatFit() const
{
    int rows = 0;
    while (rows < (room_.tile ? 1 : 2) && room_.plot - (lowrow_ + gl_rowapart * scale_) * (rows + 1) >= room_.plot * gl_leastpart) rows++;
    return rows;
}

Legend::Box Legend::fullBox(int of, QPointF at, double wide) const
{
    const double k = scale_, h = line_;
    const Entry &e = entries_[of];
    Box b { of, {}, {}, {}, {}, {} };
    if (e.key) {
        b.rect = QRectF(at.x(), at.y() + h / 2, wide, h + 4 * k);
        b.eye = QRectF(b.rect.right() - h - 2 * k, b.rect.top() + 2 * k, h + 2 * k, h);
        b.name = QRectF(b.rect.left() + (gl_mark + gl_after) * k, b.rect.top() + 2 * k, 0, h);
        b.name.setRight(b.eye.left() - 2 * k);
        return b;
    }
    const double number = QFontMetricsF(number_).height();
    b.rect = QRectF(at, QSizeF(wide, h + number + (gl_under + gl_thick) * k));
    b.eye = QRectF(b.rect.right() - h - 2 * k, at.y(), h + 2 * k, h);
    b.name = QRectF(at, QSizeF(wide, h));
    b.number = at + QPointF(0, h);
    b.gauge = QRectF(at.x(), b.rect.bottom() - gl_thick * k, wide, gl_thick * k);
    return b;
}

Legend::Box Legend::lowBox(int of, QPointF at, double wide) const
{
    const double k = scale_, h = line_;
    Box b { of, QRectF(at, QSizeF(wide, lowrow_)), {}, {}, {}, {} };
    b.name = QRectF(at.x(), at.y() + down_, wide, h);
    if (of == Rest) return b;
    const Entry &e = entries_[of];
    if (e.key) { b.name.setLeft(at.x() + (gl_mark + gl_after) * k); return b; }
    const double left = wide - this->wide(e) - gl_between * k, with = left - unit(e);
    b.name.setWidth(std::max(0.0, std::min(advance(theme_.legend, e.name), with >= 2 * h ? with : left))); // or there is no room for the unit
    b.number = QPointF(b.name.right() + gl_between * k, at.y());
    b.gauge = QRectF(at.x(), b.rect.bottom() - gl_lowthick * k, wide, gl_lowthick * k);
    return b;
}

// The first that there is room for: as they are, narrower, without the right end, with the number beside the name, in two
// rows of those, and then as many as there is room for
void Legend::layout(const QVector<Entry> &entries, const Theme &theme, double scale, const Room &room)
{
    const auto shown = [this]() { QVector<int> l; for (const Box &b : boxes_) l << b.of; return l; };
    const QVector<int> before = shown();
    const int had = rowsThatFit();
    const bool alike = scale == scale_ && room.at.width() == room_.at.width();
    const bool same = entries.size() == entries_.size() && std::equal(entries.begin(), entries.end(), entries_.begin(), [](const Entry &a, const Entry &b) { return a.all == b.all && a.key == b.key; });
    entries_ = entries;
    theme_ = theme;
    scale_ = scale;
    room_ = room;
    number_ = larger(theme.legend, gl_large, QFont::DemiBold);
    small_ = larger(theme.legend, gl_low, QFont::DemiBold);
    end_ = larger(theme.legend, gl_end, theme.legend.weight());
    const QFontMetricsF words(theme_.legend), figures(small_);
    line_ = words.height();
    down_ = figures.ascent() - words.ascent();
    lowrow_ = std::max(line_, figures.height()) + (gl_lowunder + gl_lowthick) * scale_;
    height_ = 0;
    short_ = false;
    endRect_ = QRectF();
    if (!same) { ranks_.clear(); page_ = 0; boxes_.clear(); now(); }
    if (ranks_.size() != entries_.size()) ranks_.fill(2, entries_.size());

    const double k = scale_, h = line_;
    const auto place = [&]() {
        QVector<int> all(entries_.size());
        std::iota(all.begin(), all.end(), 0);
        const int with = int(std::count_if(entries_.begin(), entries_.end(), [](const Entry &e) { return !e.key; }));
        if (!with || room_.at.width() < 1) return false;

        low_ = false;
        const double high = h + QFontMetricsF(number_).height() + (gl_under + gl_thick) * k;
        if (!room_.tile && room_.plot - high - gl_below * k >= gl_leastplot * k) {
            double want = gl_least * k, least = want, keys = 0;
            for (const Entry &e : entries_) {
                if (e.key) { keys += key(e) + gl_apart / 2 * k; continue; }
                want = std::max({ want, advance(theme_.legend, e.name + (e.more.isEmpty() ? "" : ", " + e.more)) + h + 4 * k, wide(e) + unit(e) });
                least = std::max(least, wide(e));
            }
            want = std::max(std::min(want, gl_most * k), least);
            for (bool end : { true, false }) {
                if (!end && room_.widest.always) break;
                const double free = room_.at.width() - keys - (end && endWide() > 0 ? endWide() + gl_apart * k : 0) - gl_apart * k * (with - 1) - (keys > 0 ? gl_apart / 2 * k : 0);
                const double each = std::min(want, std::floor(free / with));
                if (each < least) continue;
                boxes_.clear();
                QPointF p = room_.at.topLeft();
                for (int i : all) if (!entries_[i].key) { boxes_ << fullBox(i, p, each); p.rx() += each + gl_apart * k; }
                for (int i : all) if (const Entry &e = entries_[i]; e.key) { boxes_ << fullBox(i, p, key(e)); p.rx() += key(e) + gl_apart / 2 * k; }
                if (end && endWide() > 0) endRect_ = QRectF(room_.at.right() - endWide(), room_.at.top(), endWide(), high);
                height_ = high + gl_below * k;
                return true;
            }
        }

        low_ = true;
        const int most = rowsThatFit();
        if (!most) return false;
        for (int rows = 1; rows <= most; rows++) for (bool end : { true, false }) for (double cap : { gl_most, gl_least }) {
            if (!end && room_.widest.always) continue;
            if (flow(all, rows, cap * k, false, end)) return true;
        }
        short_ = true;
        choose(!same || rowsThatFit() != had ? No : alike ? Yes : Full);
        return !boxes_.isEmpty();
    };
    if (!place()) { boxes_.clear(); endRect_ = QRectF(); height_ = 0; pending_ = false; }
    if (shown() != before) { over_ = target_ = active_ = -1; overEye_ = false; }
}

// Those of the low form, from left to right in as many rows as this at most. Each is as wide as it needs, but no name makes
// it wider than cap. False if they don't fit
bool Legend::flow(const QVector<int> &which, int rows, double cap, bool more, bool end)
{
    const double k = scale_, high = lowrow_;
    const QRectF &at = room_.at;
    const double ends = end ? endWide() : 0;
    QVector<Box> placed;
    QPointF p = at.topLeft();
    int row = 0;
    const auto put = [&](int of, double w) {
        const auto right = [&]() { return at.right() + 0.01 - (row == 0 && ends > 0 ? ends + gl_lowapart * k : 0); };
        while (p.x() + w > right()) {
            if (p.x() <= at.left() && !(row == 0 && ends > 0)) return false; // it is wider than all of it
            if (++row >= rows) return false;
            p = QPointF(at.left(), p.y() + high + gl_rowapart * k);
        }
        placed << lowBox(of, p, w);
        p.rx() += w + gl_lowapart * k;
        return true;
    };
    for (int i : which) {
        const Entry &e = entries_[i];
        const double name = advance(theme_.legend, e.name), figure = wide(e) + unit(e);
        const double least = wide(e) + (which.size() == 1 ? 0 : gl_between * k + std::min(name, gl_leastname * line_)); // a number alone does not say of what
        const double w = e.key ? std::min(key(e), std::max(cap, (gl_mark + gl_after) * k)) : std::max(least, std::min(name + gl_between * k + figure, cap));
        if (!put(i, w)) return false;
    }
    if (more && !put(Rest, advance(theme_.legend, restText(int(entries_.size()))))) return false;
    boxes_ = placed;
    endRect_ = ends > 0 ? QRectF(at.right() - ends, at.top(), ends, high) : QRectF();
    if (more) row = rows - 1; // so that the plot stays where it is, whichever are there
    height_ = (row + 1) * high + row * gl_rowapart * k + gl_lowbelow * k;
    return true;
}

// That in front, then those that are hidden, then the others, of which a click on what is after them shows the next. What is
// there stays, if it may, while it has those that have to be
void Legend::choose(Stay stay)
{
    const int rows = rowsThatFit();
    QVector<int> order(entries_.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [this](int a, int b) { return ranks_[a] < ranks_[b]; });
    QVector<int> had;
    for (const Box &b : boxes_) if (b.of >= 0 && b.of < entries_.size()) had << b.of;
    bool end = room_.widest.always;
    if (end && std::none_of(order.begin(), order.end(), [&](int i) { return flow({ i }, rows, gl_least * scale_, true, true); })) end = false; // rather than one at a time
    // one alone may be as narrow as it has to be, and goes without the right end when there is no room for both
    const double alone = std::min(gl_least * scale_, room_.at.width() - gl_lowapart * scale_ - advance(theme_.legend, restText(int(entries_.size()))));
    const auto fit = [&](QVector<int> some) {
        std::sort(some.begin(), some.end());
        return flow(some, rows, gl_least * scale_, true, end) || (some.size() == 1 && flow(some, rows, alone, true, false));
    };
    const bool stays = stay != No && !had.isEmpty() && had.size() < entries_.size() && std::all_of(order.begin(), order.end(), [&](int i) { return ranks_[i] >= 2 || had.contains(i); });
    // the plot is a little wider or narrower with other labels under it, which is no reason to change them
    const auto another = [&](int i) { return !had.contains(i) && had.size() + 1 < entries_.size() && fit(had + QVector<int> { i }); };
    if (stays && (stay == Yes || std::none_of(order.begin(), order.end(), another)) && fit(had)) return;

    // The first page has as many as fit, and those after it that in front and the next of the others, or only the next when
    // there is no room for both. One that is wider than all of it is passed over
    const auto from = [&](int first) {
        QVector<int> some;
        int next = first;
        for (bool front : { true, false }) {
            some.clear();
            if (first > 0 && front) some << order[0];
            const qsizetype had = some.size();
            for (int i = first; i < order.size(); i++) {
                some << order[i];
                if (some.size() < entries_.size() && fit(some)) next = i + 1;
                else {
                    some.removeLast();
                    if (!some.isEmpty()) break;
                }
            }
            if (some.size() > had) return std::pair(some, next);
        }
        return std::pair(QVector<int>(), int(order.size()));
    };
    auto [some, next] = from(0);
    for (int p = 1; p <= page_; p++) {
        std::tie(some, next) = from(next);
        if (some.isEmpty()) { page_ = 0; std::tie(some, next) = from(0); break; }
    }
    if (some.isEmpty() || !fit(some)) boxes_.clear();
}

void Legend::rank(const QVector<int> &ranks)
{
    if (ranks.size() != entries_.size() || ranks == ranks_) return;
    ranks_ = ranks;
    if (!short_ || boxes_.isEmpty()) return;
    const QVector<Box> was = boxes_;
    choose(Yes);
    if (was.size() != boxes_.size() || !std::equal(was.begin(), was.end(), boxes_.begin(), [](const Box &a, const Box &b) { return a.of == b.of; })) { over_ = target_ = active_ = -1; overEye_ = false; }
}

void Legend::translate(QPointF by)
{
    room_.at.translate(by);
    endRect_.translate(by);
    for (Box &b : boxes_) { for (QRectF *r : { &b.rect, &b.eye, &b.name, &b.gauge }) r->translate(by); b.number += by; }
}

const Legend::Box *Legend::box(const QString &id) const
{
    for (const Box &b : boxes_) if (b.of >= 0 && !entries_[b.of].key && entries_[b.of].all.contains(id)) return &b;
    return nullptr;
}

QRectF Legend::rect(const QString &id) const { const Box *b = id.isEmpty() ? nullptr : box(id); return id.isEmpty() ? endRect_ : b ? b->rect : QRectF(); }
QRectF Legend::eye(const QString &id) const { const Box *b = box(id); return b ? b->eye : QRectF(); }
QRectF Legend::key(const QString &name) const { for (const Box &b : boxes_) if (b.of >= 0 && entries_[b.of].key && entries_[b.of].name == name) return b.rect; return QRectF(); }
QRectF Legend::more() const { return !boxes_.isEmpty() && boxes_.last().of == Rest ? boxes_.last().rect : QRectF(); }

// ---- the mouse ---------------------------------------------------------------

int Legend::hit(QPointF p) const
{
    for (int i = 0; i < boxes_.size(); i++) if (boxes_[i].rect.contains(p)) return i;
    return -1;
}

void Legend::move(QPointF p)
{
    over_ = hit(p);
    overEye_ = over_ >= 0 && boxes_[over_].eye.contains(p);
    // on the way from one to another it stays as it is, and beyond the legend it is over
    const bool in = height_ > 0 && QRectF(room_.at.left(), room_.at.top(), room_.at.width(), height_).contains(p);
    if (!paced_ || !in) { active_ = target_ = over_; return; }
    if (over_ == target_) return;
    target_ = over_;
    rest_ = active_ >= 0 ? gl_next : gl_rest;
}

Legend::Hit Legend::press(QPointF p)
{
    move(p);
    if (over_ < 0) return Nothing;
    now();
    if (boxes_[over_].of == Rest) {
        page_++;
        const int most = page_;
        choose(No);
        if (page_ < most) page_ = 0;
        over_ = target_ = active_ = -1;
        return More;
    }
    active_ = target_ = over_;
    return overEye_ ? Eye : Name;
}

void Legend::leave()
{
    over_ = target_ = active_ = -1;
    overEye_ = false;
    now();
}

const Legend::Entry *Legend::over() const { return over_ >= 0 && boxes_[over_].of >= 0 ? &entries_[boxes_[over_].of] : nullptr; }
const Legend::Entry *Legend::pointed() const { return active_ >= 0 && boxes_[active_].of >= 0 ? &entries_[boxes_[active_].of] : nullptr; }

bool Legend::pass(double ms)
{
    if (target_ != active_ && (rest_ -= ms) <= 0) active_ = target_;
    wait_ = std::max(0.0, wait_ - ms);
    if (!pending_ || wait_ > 0) return false;
    pending_ = false; // it is said when it is next drawn, which may not be soon when it can't be seen
    return true;
}

// ---- drawing -----------------------------------------------------------------

double Legend::nameWide(const Box &b, bool eye) const
{
    return b.name.width() - (eye && !b.eye.isEmpty() && b.name.right() > b.eye.left() ? b.eye.width() + 2 * scale_ : 0);
}

bool Legend::says(int entry, const QStringList &more) const
{
    if (low_ || more.isEmpty()) return more.isEmpty();
    for (const Box &b : boxes_) if (b.of == entry) return advance(theme_.legend, entries_[entry].name) + advance(theme_.legend, ", " + more.join(", ")) <= nameWide(b, true) + 1;
    return false;
}

void Legend::drawEye(DrawList &list, const QRectF &at, const QColor &color, bool off) const
{
    const QPointF c = at.center();
    const double w = at.width() / 2 - 1;
    const auto oval = [&](double rx, double ry, const QColor &fill) { list.push_back(Shape { Shape::Ellipse, c - QPointF(rx, ry), c + QPointF(rx, ry), fill, QColor(), 1, {} }); };
    oval(w, w * 0.62, color);
    oval(w * 0.42, w * 0.42, theme_.background);
    if (off) list.push_back(Shape { Shape::Line, c + QPointF(-w, w * 0.8), c + QPointF(w, -w * 0.8), color, QColor(), 1.5 * scale_, {} });
}

// as the curve is
void Legend::drawMark(DrawList &list, const QRectF &r, const Value &v, const QColor &color) const
{
    if (r.width() <= 0) return;
    if (v.look == Dots) {
        const double d = std::min(5 * scale_, r.width()), y = r.center().y();
        for (double x = r.left(); x + d <= r.right() + 0.01; x += 2 * d) list.push_back(Shape { Shape::Ellipse, QPointF(x, y - d / 2), QPointF(x + d, y + d / 2), color, QColor(), 1, {} });
    } else if (v.look == Line && v.style != Qt::SolidLine && v.style != Qt::NoPen)
        list.push_back(Shape { Shape::Line, QPointF(r.left(), r.center().y()), QPointF(r.right(), r.center().y()), color, QColor(), r.height(), dash(v.style, r.height()) });
    else card(list, r, color, r.height() / 2);
}

void Legend::draw(DrawList &list, const Values &now) const
{
    if (now.all.size() != entries_.size()) return;
    const double k = scale_;
    const QFontMetricsF fm(theme_.legend);
    for (const Box &b : boxes_) {
        if (b.of == Rest) {
            list.push_back(Text { restText(int(entries_.size() - boxes_.size()) + 1), theme_.legend, faded(theme_.text, gl_quiet), b.name.topLeft(), Qt::AlignLeft | Qt::AlignTop });
            continue;
        }
        const Entry &e = entries_[b.of];
        const Value &v = now.all[b.of];
        const QColor quiet = faded(theme_.text, gl_quiet * (v.hidden || v.behind ? gl_half : 1));
        if (v.kept) card(list, b.rect.adjusted(-6 * k, -6 * k, 6 * k, 6 * k), faded(theme_.grid, gl_kept), 6 * k);
        list.push_back(Text { fm.elidedText(e.name, Qt::ElideRight, nameWide(b, v.hidden) + 1), theme_.legend, quiet, b.name.topLeft(), Qt::AlignLeft | Qt::AlignTop });
        if (e.key) {
            const double t = (v.look == Thick ? gl_thick : gl_markthin) * k;
            drawMark(list, QRectF(b.rect.left(), b.name.center().y() - t / 2, gl_mark * k, t), v, quiet);
            continue;
        }

        const QRectF gauge = lineOf(b, v);
        const bool full = !std::isfinite(v.level);
        if (v.look != Dots || !full || v.hidden) card(list, gauge, theme_.grid, gauge.height() / 2);
        if (v.hidden) continue;
        QRectF part = gauge;
        if (!full) part.setWidth(v.level <= 0 ? 0 : std::max(gauge.height(), gauge.width() * std::min(1.0, v.level)));
        drawMark(list, part, v, v.behind ? faded(theme_.text, gl_behind) : v.color);
    }
}

// as thick as what it is of, in the middle of the room for the thickest
QRectF Legend::lineOf(const Box &b, const Value &v) const
{
    const double less = v.look == Thick ? 0 : (b.gauge.height() - gl_thin * scale_) / 2;
    return b.gauge.adjusted(0, less, 0, -less);
}

void Legend::drawOverlay(DrawList &list, const Values &fresh) const
{
    if (fresh.all.size() != entries_.size()) return;

    // words that change with every frame can't be read
    const auto alike = [](const Values &a, const Values &b) {
        return a.end == b.end && a.all.size() == b.all.size() && std::equal(a.all.begin(), a.all.end(), b.all.begin(), [](const Value &x, const Value &y) { return x.number == y.number && x.unit == y.unit && x.more == y.more; });
    };
    pending_ = false;
    if (!alike(fresh, said_)) {
        if (paced_ && wait_ > 0 && said_.all.size() == fresh.all.size()) pending_ = true;
        else { said_ = fresh; spoken_++; wait_ = gl_pace; }
    }
    write(list, fresh, said_);
}

void Legend::drawWords(DrawList &list, const Values &now) const
{
    if (now.all.size() == entries_.size()) write(list, now, now);
}

// the words of one, and the ticks and what is pointed at of the other
void Legend::write(DrawList &list, const Values &fresh, const Values &said) const
{
    const double k = scale_;
    const QFontMetricsF fm(theme_.legend), figures(low_ ? small_ : number_);
    for (int i = 0; i < boxes_.size(); i++) {
        const Box &b = boxes_[i];
        if (b.of == Rest) continue;
        const Entry &e = entries_[b.of];
        const Value &v = fresh.all[b.of], &words = said.all[b.of];
        const double strong = v.hidden || v.behind ? gl_half : 1;
        // the name has all of the width until there is an eye, which is then over the end of it
        if (!b.eye.isEmpty() && i == over_ && !v.hidden && fm.horizontalAdvance(e.name) > nameWide(b, true) && nameWide(b, true) < b.name.width()) {
            Shape under { Shape::Rect, b.eye.topLeft() - QPointF(2 * k, 0), b.eye.bottomRight(), theme_.background, QColor(), 1, {} };
            list.push_back(under);
            under.color = faded(theme_.grid, gl_kept);
            if (v.kept) list.push_back(under);
        }
        if (!b.eye.isEmpty() && (i == over_ || v.hidden)) drawEye(list, b.eye, faded(theme_.text, i == over_ && overEye_ ? 1 : gl_quiet * strong), v.hidden);
        if (e.key) continue;

        // one that is not of what the right end says is only there with what it is of
        const bool tells = !words.apart || endRect_.isEmpty() || says(b.of, words.more);
        const QString number = tells ? words.number : QString();
        list.push_back(Text { number, low_ ? small_ : number_, faded(theme_.text, strong), b.number, Qt::AlignLeft | Qt::AlignTop });
        const QColor quiet = faded(theme_.text, gl_quiet * strong);
        if (const double x = b.number.x() + figures.horizontalAdvance(number) + 4 * k; !words.unit.isEmpty() && !number.isEmpty() && x + fm.horizontalAdvance(words.unit) <= b.rect.right() + 1)
            list.push_back(Text { words.unit, theme_.legend, quiet, QPointF(x, b.number.y() + figures.ascent() - fm.ascent()), Qt::AlignLeft | Qt::AlignTop });
        // after the name, as much of it as there is room for
        for (qsizetype n = words.more.size(); n > 0; n--) {
            const QStringList some = words.more.first(n);
            if (!says(b.of, some)) continue;
            list.push_back(Text { ", " + some.join(", "), theme_.legend, quiet, b.name.topLeft() + QPointF(fm.horizontalAdvance(e.name), 0), Qt::AlignLeft | Qt::AlignTop });
            break;
        }

        if (v.hidden || !std::isfinite(v.level)) continue;
        const QRectF gauge = lineOf(b, v);
        const auto tick = [&](double part, const QColor &color) {
            if (!std::isfinite(part)) return;
            const double x = std::clamp(gauge.left() + gauge.width() * std::clamp(part, 0.0, 1.0), gauge.left() + k, std::max(gauge.left() + k, gauge.right() - k));
            card(list, QRectF(QPointF(x - k, gauge.top() - 3 * k), QPointF(x + k, gauge.bottom() + 3 * k)), color, k);
        };
        tick(v.pin, faded(theme_.text, gl_pin));
        tick(v.tick, theme_.text);
    }

    if (endRect_.isEmpty()) return;
    const QColor quiet = faded(theme_.text, gl_quiet);
    const QRectF &r = endRect_;
    const End &end = said.end;
    if (low_) list.push_back(Text { fm.elidedText(end.of.isEmpty() ? end.what : end.what + " " + end.of, Qt::ElideRight, r.width() + 1), theme_.legend, quiet, r.topRight() + QPointF(0, down_), Qt::AlignRight | Qt::AlignTop });
    else {
        const QFontMetricsF large(end_);
        list.push_back(Text { fm.elidedText(end.what, Qt::ElideRight, r.width() + 1), theme_.legend, quiet, r.topRight(), Qt::AlignRight | Qt::AlignTop });
        list.push_back(Text { large.elidedText(end.of, Qt::ElideRight, r.width() + 1), end_, quiet, QPointF(r.right(), r.top() + fm.height() + figures.ascent() - large.ascent()), Qt::AlignRight | Qt::AlignTop });
    }
}

}
