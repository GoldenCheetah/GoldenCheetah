// SPDX-License-Identifier: GPL-2.0-or-later
//
// Saved charts must still load, and be saved again without losing anything. Takes every
// layout and chart in the repository, and LTM settings in each older format.
// Included by baseline.cpp, and run by baseline.py --test

#include "LTMSettings.h"
#include "LTMChartParser.h"
#include "LTMConvert.h"

#include <QBuffer>
#include <QDirIterator>
#include <QTemporaryDir>
#include <QXmlStreamReader>

#include <new>

//
// LTM settings
//
QByteArray encode(const LTMSettings &settings)
{
    QByteArray bytes;
    QDataStream s(&bytes, QIODevice::WriteOnly);
    s << settings;
    return bytes;
}

LTMSettings decode(QByteArray bytes)
{
    LTMSettings settings;
    QDataStream s(&bytes, QIODevice::ReadOnly);
    s >> settings;
    return settings;
}

// as each version wrote it. This is on purpose not shared with the application's own writer
QByteArray encodeAs(int version, const LTMSettings &settings)
{
    QByteArray bytes;
    QDataStream s(&bytes, QIODevice::WriteOnly);
    s.setVersion(QDataStream::Qt_4_6);
    s << settings.name << settings.title << settings.start << settings.end << settings.groupBy << settings.shadeZones
      << settings.legend << settings.field1 << settings.field2 << int(-1) << version << int(settings.metrics.count());
    foreach (MetricDetail m, settings.metrics) {
        s << m.type << m.stack << m.symbol << m.name << m.uname << m.uunits << m.smooth << false << m.topN << m.topOut << m.baseline
          << m.showOnPlot << m.filter << m.from << m.to << int(m.curveStyle-1) << int(m.symbolStyle) << m.penColor << m.penAlpha
          << m.penWidth << m.penStyle << m.brushColor << m.brushAlpha << m.fillCurve << m.duration << m.duration_units << m.bestSymbol
          << int(m.series) << m.trendtype << m.labels << m.lowestN << m.model << m.estimate << m.estimateDuration
          << m.estimateDuration_units << m.wpk;
        if (version >= 20) s << m.run;
        if (version >= 12) s << m.stressType;
        if (version >= 13) s << m.units;
        if (version >= 14) s << m.formula;
        if (version >= 15) s << int(m.formulaType);
        if (version >= 16) s << m.datafilter;
        if (version >= 17) s << m.measureGroup << m.measureField;
        if (version >= 18) s << m.tests << m.perfs;
        if (version >= 19) s << m.submax;
        if (version >= 21) s << m.perfSymbol;
        if (version >= 22) s << m.ignoreZeros;
    }
    s << settings.showData << settings.stack << settings.stackWidth;
    return bytes;
}

void testVersions()
{
    results.chart = "LTM settings";

    // nothing the reader leaves alone may depend on what was in memory before
    bool set = true;
    QByteArray first;
    for (int fill : { 0x00, 0x01 }) {
        alignas(MetricDetail) unsigned char memory[sizeof(MetricDetail)];
        memset(memory, fill, sizeof(memory));
        MetricDetail *m = new (memory) MetricDetail();
        LTMSettings one;
        one.groupBy = one.stackWidth = 0;
        one.shadeZones = one.showData = one.legend = one.stack = false;
        one.metrics << *m;
        QByteArray bytes = encode(one);
        if (fill) set = bytes == first; else first = bytes;
        m->~MetricDetail();
    }
    results.check("a new curve has every setting filled in", set);

    LTMSettings all;
    all.name = "Name"; all.title = "Title"; all.field1 = "One"; all.field2 = "Two";
    all.start = QDateTime(QDate(2020,1,2), QTime(3,4,5)); all.end = QDateTime(QDate(2021,2,3), QTime(4,5,6));
    all.groupBy = LTM_MONTH; all.shadeZones = true; all.showData = true; all.legend = true; all.stack = true; all.stackWidth = 7;
    MetricDetail m;
    m.type = METRIC_DB; m.stack = true; m.symbol = "average_power"; m.name = "Power"; m.uname = "Mine"; m.uunits = "W"; m.smooth = true;
    m.topN = 3; m.topOut = 4; m.baseline = 5.5; m.showOnPlot = true; m.filter = 2; m.from = 6.5; m.to = 7.5;
    m.curveStyle = QwtPlotCurve::Steps; m.symbolStyle = QwtSymbol::Diamond; m.penColor = QColor(1,2,3); m.penAlpha = 8; m.penWidth = 9.5;
    m.penStyle = 2; m.brushColor = QColor(4,5,6); m.brushAlpha = 10; m.fillCurve = true; m.duration = 11; m.duration_units = 60;
    m.bestSymbol = "best"; m.series = RideFile::hr; m.trendtype = 2; m.labels = true; m.lowestN = 12; m.model = "3 parm";
    m.estimate = ESTIMATE_PMAX; m.estimateDuration = 13; m.estimateDuration_units = 3600; m.wpk = true; m.run = true;
    m.stressType = STRESS_SB; m.units = "watts"; m.formula = "a+b"; m.formulaType = RideMetric::Peak; m.datafilter = "c>d";
    m.measureGroup = 1; m.measureField = 2; m.tests = false; m.perfs = false; m.submax = true; m.perfSymbol = "perf"; m.ignoreZeros = true;
    all.metrics << m << m; // two, as one read too short would spoil the next
    all.metrics[1].symbol = "average_hr";

    for (int version = 11; version <= LTM_VERSION_NUMBER; version++) {
        // what that version did not have should be off, or as it is for a new curve
        LTMSettings expected = all;
        const MetricDetail unset;
        for (MetricDetail &e : expected.metrics) {
            if (version < 12) e.stressType = unset.stressType;
            if (version < 13) e.units = unset.units;
            if (version < 14) e.formula = unset.formula;
            if (version < 15) e.formulaType = unset.formulaType;
            if (version < 16) e.datafilter = unset.datafilter;
            if (version < 17) { e.measureGroup = unset.measureGroup; e.measureField = unset.measureField; }
            if (version < 18) { e.tests = unset.tests; e.perfs = unset.perfs; }
            if (version < 19) e.submax = false;
            if (version < 20) e.run = false;
            if (version < 21) e.perfSymbol = unset.perfSymbol;
            if (version < 22) e.ignoreZeros = unset.ignoreZeros;
        }
        LTMSettings read = decode(encodeAs(version, all));
        results.check(QString("version %1 loads").arg(version), encode(read) == encode(expected), QString("%1 of 2 curves").arg(read.metrics.count()));
    }
    results.check("what is saved now has the format of version 22", LTM_VERSION_NUMBER == 22 && encode(all) == encodeAs(22, all));
}

// -1 if this is not a saved LTM chart, and otherwise how many curves it has
int countCurves(QByteArray bytes, int &version)
{
    QDataStream s(&bytes, QIODevice::ReadOnly);
    s.setVersion(QDataStream::Qt_4_6);
    QString text; QDateTime when; int number, count; bool flag;
    s >> text >> text >> when >> when >> number >> flag >> flag >> text >> text >> count;
    version = 0;
    if (count == -1) s >> version >> count;
    return s.status() == QDataStream::Ok ? count : -1;
}

// loading and saving must not change it, other than to bring it up to date
QString sameSettings(QByteArray saved)
{
    int version, curves = countCurves(saved, version);
    if (curves < 0) return "not readable";
    LTMSettings read = decode(saved);
    QByteArray again = encode(read);
    if (read.metrics.count() != curves) return QString("%1 of %2 curves").arg(read.metrics.count()).arg(curves);
    if (encode(decode(again)) != again) return "changes when loaded again";
    if (version == LTM_VERSION_NUMBER && again != saved) return "not saved as it was loaded";
    return "";
}

//
// Layouts and charts
//
QString textOf(QString filename)
{
    QFile file(filename);
    return file.open(QFile::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

typedef QMap<QString, QPair<QString, QString>> Properties; // name to type and value

// each chart in a layout, its properties, and the attributes of the layout itself first
QList<Properties> readLayout(QString xml, QString &error)
{
    QList<Properties> list;
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        if (reader.readNext() != QXmlStreamReader::StartElement) continue;
        QXmlStreamAttributes a = reader.attributes();
        if (reader.name() == QLatin1String("property")) {
            if (list.count() > 1) list.last().insert(a.value("name").toString(), { a.value("type").toString(), a.value("value").toString() });
            continue;
        }
        Properties p;
        for (auto &each : a) p.insert("(" + each.name().toString() + ")", { "", each.value().toString() });
        list << p;
    }
    if (reader.hasError()) error = "is not XML: " + reader.errorString();
    return list;
}

// the part of a long value where it changed
QString differs(QString name, QString was, QString now)
{
    int i = 0;
    while (i < was.length() && i < now.length() && was[i] == now[i]) i++;
    return QString("%1 was '%2' now '%3'").arg(name, was.mid(qMax(0,i-30), 60), now.mid(qMax(0,i-30), 60)).replace("\n", "\\n");
}

QJsonObject toJson(QString text)
{
    for (const QString &as : { text, Utils::unprotect(text), Utils::jsonunprotect(Utils::unprotect(text)) }) {
        const QJsonObject object = QJsonDocument::fromJson(as.toUtf8()).object();
        if (!object.isEmpty()) return object;
    }
    return QJsonObject();
}

// where something in the first is not the same in the second, or nothing if all of it is. There
// may be more in the second, as charts save settings added since
QString jsonDiffers(const QJsonValue &was, const QJsonValue &now, QString path)
{
    if (was.isObject() && now.isObject()) {
        QJsonObject a = was.toObject(), b = now.toObject();
        // a tile that had code of its own is now a User Chart of that kind, in the same place. What its settings become is in zonetiles.h
        // our layouts may name a kind and say no more than what is chosen in it, and give the first of its axes. All of it is there once saved
        if (a.contains("kind") && !a.contains("SERIES")) {
            if (b.value("SERIES").toArray().isEmpty()) return path + " has nothing of its kind";
            for (const QString &name : a.value("values").toObject().keys()) if (!b.value("parameters").toString().contains(name)) return path + " has a value for " + name + ", which its kind has not";
            const QJsonArray some = a.take("AXES").toArray(), all = b.value("AXES").toArray();
            for (int i=0; i<some.count(); i++) if (const QString found = jsonDiffers(some[i], all.at(i), QString("%1.AXES[%2]").arg(path).arg(i)); found != "") return found;
        }
        const int type = a.value("type").toInt();
        if (a.contains("span") && (type == OverviewItemType::ZONE || type == OverviewItemType::DONUT)) {
            const QString kind = toJson(b.value("settings").toString()).value("kind").toString().trimmed();
            if (b.value("type").toInt() != OverviewItemType::USERCHART || kind != (type == OverviewItemType::ZONE ? "zones" : "breakdown")) return path + " is not a User Chart of its kind but " + kind;
            for (const char *gone : { "type", "series", "polarized", "symbol", "meta", "color", "datafilter" }) a.remove(gone);
        }
        // a curve that could not be seen can be, once, and what says that it is an old one is not saved
        if (a.contains("opengl")) {
            if (b.contains("opengl")) return path + " still has opengl";
            a.remove("opengl");
            if (a["opacity"].toDouble() == 1) a["opacity"] = 100;
        }
        foreach (QString key, a.keys()) {
            // the x axis of a User Chart always has the colour of the theme
            if ((key == "axiscolor" || key == "labelcolor") && a["orientation"].toInt() == Qt::Horizontal) continue;
            QString found = b.contains(key) ? jsonDiffers(a[key], b[key], path + "." + key) : path + "." + key + " is gone";
            if (found != "") return found;
        }
        return "";
    }
    if (was.isArray() && now.isArray()) {
        QJsonArray a = was.toArray(), b = now.toArray();
        if (a.count() != b.count()) return QString("%1 had %2 items, now %3").arg(path).arg(a.count()).arg(b.count());
        for (int i=0; i<a.count(); i++) {
            QString found = jsonDiffers(a[i], b[i], QString("%1[%2]").arg(path).arg(i));
            if (found != "") return found;
        }
        return "";
    }
    // a tile keeps its settings as text. Space at the end of any text is dropped
    QString a = was.toVariant().toString(), b = now.toVariant().toString();
    auto parse = [](QString text) { return QJsonDocument::fromJson(text.replace("\n", " ").toUtf8()).object(); };
    QJsonObject inner = parse(a);
    if (!inner.isEmpty()) return jsonDiffers(inner, parse(b), path);
    // new lines and quotes in a program may or may not be coded
    a = Utils::jsonunprotect2(a); b = Utils::jsonunprotect2(b);
    return a.trimmed() == b.trimmed() ? "" : differs(path, a, b);
}

// settings that charts no longer have. Any other that goes missing is a fault
const QStringList retired = { "secondaryMetric", "showInterval", "view", "showIntervalNavigator", "hovering", "showHelp" };

// what was in the first that is not in the second
QStringList lost(const Properties &from, const Properties &to)
{
    QStringList list;
    foreach (QString name, from.keys()) {
        QString type = from[name].first, was = from[name].second, now = to.value(name).second;
        QJsonObject json = toJson(was);
        if (!to.contains(name) && retired.contains(name)) continue;
        if (name == "videoLayout") continue; // a position in the athlete's own list of them, which may be shorter
        if (name == "userData") for (QString *text : { &was, &now }) text->remove(QRegularExpression(" zstring=\\\\?\"\\\\?\"")); // written since, when empty too
        if (name == "config" && !was.contains(QRegularExpression("\\\\?\"row\\\\?\":[0-9]"))) now.remove(QRegularExpression("\\\\?\"row\\\\?\":[0-9]+,")); // of a tile, saved since
        if (!to.contains(name)) list << name + " is gone";
        else if (type == "LTMSettings") {
            QString problem = sameSettings(QByteArray::fromBase64(was.toLatin1()));
            if (problem != "") list << name + " " + problem;
            else {
                // the title and dates are filled in each time the chart is drawn
                LTMSettings a = decode(QByteArray::fromBase64(was.toLatin1())), b = decode(QByteArray::fromBase64(now.toLatin1()));
                a.title = b.title; a.start = b.start; a.end = b.end;
                if (encode(a) != encode(b)) list << differs(name, encode(a).toHex(), encode(b).toHex());
            }
        } else if (!json.isEmpty()) {
            QString found = jsonDiffers(json, toJson(now), name);
            if (found != "") list << found;
        } else if (type == "double" ? was.toDouble() != now.toDouble() : was != now)
            list << differs(name, was, now);
    }
    return list;
}

// An LTM chart is now a User Chart, with all that it was saved with. What its curves become is in ltm.h. Those settings are
// taken out of what it was, so that all others are still compared
QStringList becameTrend(Properties &was, const Properties &now, const QString &id)
{
    QStringList wrong;
    const auto had = [&](const char *name) { return was.value(name).second; };
    const QJsonObject is = toJson(now.value("settings").second);
    const LTMSettings curves = decode(QByteArray::fromBase64(had("settings").toLatin1()));
    if (id != "45" || is["kind"].toString().trimmed() != "trend") wrong << "is not a User Chart of its kind";
    QStringList names;
    for (const QJsonValue &v : is["SERIES"].toArray()) names << v.toObject()["name"].toString().trimmed();
    if (names.isEmpty() || names.count() != curves.metrics.count()) wrong << QString("has %1 curves of %2").arg(names.count()).arg(curves.metrics.count());
    const QString group = is["values"].toObject()["$group"].toString("week").trimmed();
    if (was.contains("bin") && group != LTMConvert::period(had("bin").toInt() + 1)) wrong << "is grouped by " + group;
    if (was.contains("legend") && (is["legendpos"].toInt() == ChartEngine::ChartSpec::Nowhere) != (had("legend") == "0")) wrong << "legend";
    for (const char *name : { "events", "preset", "stack" }) if (was.contains(name) && is[name].toBool() != (had(name) == "1")) wrong << name;
    if (is["zones"].toBool() != (had("shade") == "1") || is["table"].toBool() != (had("data") == "1")) wrong << "zones or table";
    const QJsonObject dates = is["dates"].toObject();
    if (was.contains("useSelected") && dates["mode"].toInt() != had("useSelected").toInt()) wrong << "dates";
    if (SearchFilterBox::isNull(had("filter")) ? is["filter"].toString().trimmed() != "" : is["filter"].toString().trimmed() != had("filter").trimmed()) wrong << "filter";
    for (const char *gone : { "settings", "preset", "bin", "shade", "data", "stack", "stackWidth", "legend", "events", "banister", "filter", "fromDate", "toDate", "startDate", "lastN", "lastNX", "prevN", "useSelected" }) was.remove(gone);
    return wrong;
}

// what was saved, kept in the results so that two builds can be compared to the byte
void keep(QString text)
{
    static int count = 0;
    QFile file(out.filePath(QString("definition-%1.txt").arg(++count, 3, 10, QChar('0'))));
    if (!file.open(QFile::WriteOnly)) qFatal("cannot write to the output folder");
    file.write((results.chart + "\n" + text).toUtf8());
}

QStringList saveAgain(Context *context, QString xml, int type, QString folder)
{
    QString error, original = folder + "/original", first = folder + "/first", second = folder + "/second";
    QFile file(original);
    if (!file.open(QFile::WriteOnly)) return { "cannot write" };
    file.write(("<layouts>\n" + xml + "\n</layouts>\n").toUtf8());
    file.close();

    Perspective *loaded = Perspective::fromFile(context, original, type);
    if (!loaded) return { "does not load" };
    loaded->toFile(first);
    keep(textOf(first));
    QStringList problems;
    QList<Properties> was = readLayout(xml, error), now = readLayout(textOf(first), error);
    if (error != "") problems << "once saved " + error;
    if (was.count() != now.count()) problems << QString("%1 charts became %2").arg(was.count()-1).arg(now.count()-1);
    else for (int i=0; i<was.count(); i++) {
        // one that had code of its own is now a User Chart of that kind. What its settings become is in pfpv.h, scatter.h, hrpw.h, histogram.h and distribution.h
        const struct { const char *id, *kind; QStringList gone; } becomes[] = {
            { "10", "pfpv", { "watts", "rpm", "crank", "shade", "merge", "frame", "gearRatio" } },
            { "15", "scatter", { "xseries", "yseries", "ignore", "grid", "frame", "compareMode", "trendLine", "smoothing" } },
            { "20", "hrpw", { "shadeZones", "joinLine", "fullplot" } },
            { "6", "histogram", { "series", "percent", "logY", "zeroes", "shade", "zoned", "cpZoned", "zoneLimited", "filter", "fromDate", "toDate", "startDate", "lastN", "lastNX", "prevN",
                                  "plotColor", "distmetric", "totalmetric", "dataMode", "bin", "useSelected" } },
            { "34", "histogram", { "series", "percent", "logY", "zeroes", "shade", "zoned", "cpZoned", "zoneLimited", "filter", "fromDate", "toDate", "startDate", "lastN", "lastNX", "prevN",
                                   "plotColor", "distmetric", "totalmetric", "dataMode", "bin", "useSelected" } } };
        for (const auto &b : becomes) {
            if (was[i].value("(id)").second != b.id) continue;
            if (now[i].value("(id)").second != (was[i].value("(id)").second == "34" ? "45" : "46") || toJson(now[i].value("settings").second)["kind"].toString().trimmed() != b.kind) problems << was[i].value("(title)").second + ": is not a User Chart of its kind";
            for (const QString &gone : b.gone) was[i].remove(gone);
            was[i].remove("(id)");
            break;
        }
        if (was[i].value("(id)").second == "7") {
            for (const QString &wrong : becameTrend(was[i], now[i], now[i].value("(id)").second)) problems << was[i].value("(title)").second + ": " + wrong;
            was[i].remove("(id)");
        }
        foreach (QString problem, lost(was[i], now[i])) problems << (i ? was[i].value("(title)").second + ": " : "") + problem;
    }

    Perspective *again = Perspective::fromFile(context, first, type);
    if (!again) problems << "does not load once saved";
    else {
        again->toFile(second);
        if (textOf(first) != textOf(second)) problems << "changes when saved again";
    }
    return problems;
}

// how it is shown is for the page it is added to. Older files end with a comma, which reads as a setting with no name
const QStringList notImported = { "VIEW", "__LAST__", "", "style", "resizable" };

void testDefinitions(Context *context)
{
    testVersions();

    QTemporaryDir folder;
    QString repo = qEnvironmentVariable("GC_BASELINE_REPO");
    QStringList layouts, charts, presets;
    foreach (QString where, QStringList({ "src/Resources", "test/charts" })) {
        QDirIterator i(repo + "/" + where, QDir::Files, QDirIterator::Subdirectories);
        while (i.hasNext()) {
            QString f = i.next();
            if (f.endsWith("-perspectives.xml") || f.endsWith(".gchartset")) layouts << f;
            else if (f.endsWith(".gchart")) charts << f;
            else if (f.endsWith(".xml") && textOf(f).contains("<charts")) presets << f;
        }
    }
    layouts.sort(); charts.sort(); presets.sort();

    // charts.xml, and the LTM charts people exported
    foreach (QString f, presets) {
        results.chart = QDir(repo).relativeFilePath(f);
        QString error;
        QStringList problems;
        int count = 0;
        QXmlStreamReader reader(textOf(f));
        while (!reader.atEnd()) {
            if (reader.readNext() != QXmlStreamReader::StartElement || reader.name() != QLatin1String("chart")) continue;
            QString name = reader.attributes().value("name").toString();
            QString problem = sameSettings(QByteArray::fromBase64(reader.readElementText().remove('"').trimmed().toLatin1()));
            if (problem != "") problems << name + ": " + problem;
            count++;
        }
        results.check("LTM charts load, and save as they were", count && problems.isEmpty(), QString("%1 charts. ").arg(count) + problems.join("; "));
    }

    foreach (QString f, layouts) {
        QRegularExpressionMatchIterator i = QRegularExpression("<layout .*?</layout>", QRegularExpression::DotMatchesEverythingOption).globalMatch(textOf(f));
        while (i.hasNext()) {
            QString xml = i.next().captured();
            auto head = QRegularExpression("name=\"([^\"]*)\".*? type=\"(\\d+)\"").match(xml);
            results.chart = QDir(repo).relativeFilePath(f) + " " + head.captured(1);
            QStringList problems = saveAgain(context, xml, head.captured(2).toInt(), folder.path());
            results.check("a layout loads, and saves as it was", problems.isEmpty(), problems.join("; "));
        }
    }

    foreach (QString f, charts) {
        results.chart = QDir(repo).relativeFilePath(f);
        QStringList problems;
        QList<QMap<QString,QString>> was = GcChartWindow::chartPropertiesFromFile(f);
        if (was.isEmpty()) problems << "does not load";
        foreach (auto properties, was) {
            Perspective *page = new Perspective(context, "Import", VIEW_TRENDS);
            page->importChart(properties, false);
            GcChartWindow *chart = page->findChild<GcChartWindow*>();
            if (!chart) { problems << "makes no chart"; continue; }
            QString text;
            QTextStream s(&text);
            chart->serializeChartToQTextStream(s);
            s.flush();
            keep(text);
            QMap<QString,QString> now = GcChartWindow::chartPropertiesFromString(text).value(0);
            const QMetaObject *meta = chart->metaObject();
            Properties a, b;
            foreach (QString name, properties.keys()) if (!notImported.contains(name)) {
                int p = meta->indexOfProperty(name.toLatin1());
                a.insert(name, { p < 0 ? "" : meta->property(p).typeName(), properties[name] });
            }
            foreach (QString name, now.keys()) b.insert(name, { "", now[name] });
            if (a.value("TYPE").second == "7") {
                problems << becameTrend(a, b, b.value("TYPE").second);
                a.remove("TYPE");
            }
            problems << lost(a, b);
        }
        results.check("a chart loads, and saves as it was", problems.isEmpty(), problems.join("; "));
    }
}
