// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef GC_ChartEngine_DrawList_h
#define GC_ChartEngine_DrawList_h

#include "Dataset.h"

#include <QColor>
#include <QFont>
#include <QImage>
#include <QRectF>
#include <QString>
#include <memory>
#include <variant>

// What a back-end is asked to draw, in order. Positions are in logical pixels
// from the top left of the surface. Samples are referred to and never copied.
namespace ChartEngine {

// where a value is drawn: pixel + (value - at) * scale
struct Scale
{
    double at = 0, scale = 1, pixel = 0;
    double map(double v) const { return pixel + (v - at) * scale; }
    double invert(double p) const { return at + (p - pixel) / scale; }
};

struct Dash
{
    double on = 0, off = 0; // in pixels, and solid when off is 0
    double dot = 0;         // a dot this long in the gap after every two of its lengths, or 0 for none
};

// a line through samples, or the area between them and a level or other samples
struct Curve
{
    Column::Handle x, y, low;       // low is the bottom edge of a band
    Scale sx, sy;
    QRectF clip;
    bool fill = false;
    double base = 0;                // the level an area is filled to, in pixels
    double width = 1;
    Dash dash;                      // measured along x
    QColor color, bottom;           // a fill fades from color at the top of clip to bottom
    double opacity = 1;
    bool selecting = false;         // outside from..to it is drawn in the other colour
    double from = 0, to = 0;        // in pixels
    QColor unselected;
    int bucket = 0;                 // how much to thin it, or 0 to choose. For tests
};

enum class Symbol { Circle, Square, Triangle, Diamond, Cross, None };

struct Points
{
    Column::Handle x, y;
    Column::Handle colors;          // of each, as the number 0xRRGGBB, or none. One that is missing has the colour below
    Scale sx, sy;
    QRectF clip;
    Symbol symbol = Symbol::Circle;
    double size = 4;
    QColor color;
    double opacity = 1;
    bool selecting = false;
    QRectF selection;               // in pixels
    QColor unselected;
};

struct Shape
{
    enum Kind { Rect, Line, Ellipse, Slice, Card } kind = Rect;
    QPointF a, b;                   // corners, or ends. Of the whole circle for a slice
    QColor color, bottom;           // a rectangle fades from one to the other
    double width = 1;               // of a line
    Dash dash;                      // of a line, measured along it
    double start = 0, sweep = 0;    // of a slice, in radians clockwise from the right
    double hole = 0;                // radius of the hole in the middle of a slice
    double radius = 0;              // of the corners of a card
    double blur = 0;                // how far its edge fades each way, which makes it a shadow
    double ring = 0;                // how thick its edge is, inside it, when that is all there is of it
};

struct Text
{
    QString text;
    QFont font;
    QColor color;
    QPointF at;
    Qt::Alignment align = Qt::AlignLeft | Qt::AlignTop; // which part of the text is at that point
    double angle = 0;               // degrees clockwise, about that point
    double opacity = 1;
    double scale = 1;               // as if on a surface zoomed by this. Not the same as a larger font, whose spacing differs
};

// Something painted by QPainter, premultiplied. It is sent to the GPU once, so to change
// what is shown make another. Sharp when it has as many pixels as where it goes
struct Picture
{
    std::shared_ptr<const QImage> image;
    QRectF rect;
    double opacity = 1;
};

struct Clip { QRectF rect; };       // for all that follow, as well as any they have of their own. Empty is no clip

using DrawList = std::vector<std::variant<Curve, Points, Shape, Text, Picture, Clip>>;

// Moves everything from the given one on to another place, and makes it larger or smaller about
// the top left of the surface first. For a chart that was laid out by itself and is part of a page
void place(DrawList &list, size_t first, QPointF to, double scale);

// Keeps everything from the given one on inside an area. It has to begin with a clip
void within(DrawList &list, size_t first, const QRectF &area);

Dash dash(Qt::PenStyle style, double width); // of a line this wide
QColor faded(QColor color, double by);

// the samples a line should be drawn from, which depends on how close together they are
struct CurveSamples
{
    int bucket = 1;
    int first = 0, count = 0;       // into thinned(bucket), or into the columns
};
CurveSamples curveSamples(const Curve &curve, double pixelRatio, bool everything = false);

// A font measured at a pixel ratio of 1 is not quite what is drawn at 2, so both
// back-ends place text with this. Relative to the point it is drawn at, unrotated
QPointF textOffset(const Text &text);

}
#endif
