#include "tablets.h"

#include <QJsonDocument>
#include <QRegularExpression>
#include <QSettings>

using namespace Qt::StringLiterals;

namespace {

struct Look {
    const char* tablet;
    int glyph;
    double glow[3];
    const char* accent;
    const char* icon;
};
constexpr Look kLooks[] = {
    {"Expedition Tablet", 6, {0.2, 0.68, 0.95}, "#8fd6f2", "M0-11L0 11M0-6L6-10M0-6L-6-10M0 1L6-3M0 1L-6-3M-4 11L4 11"},
    {"Ritual Tablet", 1, {1.0, 0.2, 0.12}, "#ff8a78", "M10 0A10 10 0 1 1-10 0 10 10 0 1 1 10 0M-8.6-5L8.6-5L0 10zM0-5L0-10"},
    {"Breach Tablet", 3, {0.5, 0.22, 1.0}, "#c3a6ff", "M0-11Q8 0 0 11Q-8 0 0-11zM0-6Q3.4 0 0 6Q-3.4 0 0-6zM7-4L11-7M7 4L11 7M-7-4L-11-7M-7 4L-11 7"},
    {"Delirium Tablet", 4, {0.42, 0.6, 0.85}, "#b9cfe8", "M-9-5A10 10 0 0 1 8-7M9 5A10 10 0 0 1-8 7M-6-8L1 0L7-7M1 0L-2 10M0.5 5L7 7"},
    {"Abyss Tablet", 2, {0.12, 0.85, 0.5}, "#7fe3b4", "M0-11L7 0 0 11-7 0zM0-6L4 0 0 6-4 0zM0-2L0 11"},
    {"Overseer Tablet", 5, {1.0, 0.45, 0.16}, "#ffc09a", "M-11 0Q0-9 11 0Q0 9-11 0zM3 0A3 3 0 1 1-3 0 3 3 0 1 1 3 0M0-7L0-11M0 7L0 11M5-6L7-10M-5-6L-7-10"},
    {"Irradiated Tablet", 0, {0.72, 0.78, 0.28}, "#d3df79", "M4 0A4 4 0 1 1-4 0 4 4 0 1 1 4 0M0-7L0-11M0 7L0 11M7 0L11 0M-7 0L-11 0M5-5L8-8M-5-5L-8-8M5 5L8 8M-5 5L-8 8"},
    {"Temple Tablet", 7, {1.0, 0.6, 0.12}, "#f4cd7a", "M-11 10L11 10M-8 10L-8 5L8 5L8 10M-5 5L-5 0L5 0L5 5M2.5-7A2.5 2.5 0 1 1-2.5-7 2.5 2.5 0 1 1 2.5-7"}};

QVariantMap makeRow(const QJsonObject& mod, const QString& section, const QString& slot) {
    const QString text = mod["text"_L1].toString(), roll = mod["roll"_L1].toString(), rating = mod["rating"_L1].toString(), useful = mod["best_for"_L1].toString();
    const auto ends = roll.split(u'-');
    QVariantMap row{{u"id"_s, mod["stat_id"_L1].toString()}, {u"name"_s, mod["name"_L1].toString()}, {u"section"_s, section}, {u"slot"_s, slot}, {u"picked"_s, false},
                    {u"inverted"_s, mod["trade_value_inverted"_L1].toBool()}, {u"text"_s, QString(text).replace(u'#', roll)}, {u"pattern"_s, text},
                    {u"adjustable"_s, ends.size() == 2}, {u"useful"_s, useful.startsWith("New since"_L1) ? u"No player rating yet"_s : useful},
                    // "Avoid / A for strong builds" is told in full in the note.
                    {u"rating"_s, rating.startsWith("Unrated"_L1) || rating == "Experimental"_L1 ? QString() : rating.section(u' ', 0, 0).section(u'/', 0, 0)},
                    {u"ratingText"_s, rating}, {u"warning"_s, mod["trade_value_inverted"_L1].toBool() ? QString() : mod["warning"_L1].toString()}};
    if (ends.size() == 2) {
        row[u"low"_s] = ends[0].toInt();
        row[u"high"_s] = ends[1].toInt();
        row[u"value"_s] = ends[0].toInt();
        row[u"unit"_s] = text.contains(u"#%"_s) ? u"%"_s : QString();
    }
    return row;
}

}  // namespace

Tablets::Tablets(QObject* parent) : QObject(parent) {
    connect(&trade_, &TradeSearch::changed, this, &Tablets::messageChanged);
    const auto data = builtIn(u"tablets.json"_s);
    const auto plans = builtIn(u"strategies.json"_s)["strategies"_L1].toArray();
    for (const auto& look : kLooks) {
        const QString name = QString::fromLatin1(look.tablet), own = name.section(u' ', 0, 0);
        QJsonObject base, plan;
        for (const auto& b : data["bases"_L1].toArray())
            if (b["name"_L1].toString() == name) base = b.toObject();
        for (const auto& p : plans)
            if (p["tablet_type"_L1].toString() == name) plan = p.toObject();
        if (base.isEmpty() || plan.isEmpty()) qFatal("No data for %s", look.tablet);

        QList<QVariantMap> rows;
        const auto add = [&](const QJsonValue& mods, const QString& section, const QString& slot) {
            for (const auto& m : mods.toArray())
                if (m["trade_ready"_L1].toBool()) rows << makeRow(m.toObject(), section, slot);
        };
        add(data["type_suffixes"_L1][name], u"Only on %1 Tablets"_s.arg(own), u"Suffix"_s);
        add(data["shared_prefixes"_L1], u"Prefixes on any tablet"_s, u"Prefix"_s);
        add(data["shared_suffixes"_L1], u"Suffixes on any tablet"_s, u"Suffix"_s);
        const auto best = plan["best_mods"_L1].toArray();
        for (auto& row : rows) row[u"suggested"_s] = best.contains(row[u"name"_s].toString());
        rows_ << rows;
        goals_ << -1;
        neededs_ << 2;

        QVariantList uniques;
        for (const auto& u : data["uniques"_L1].toArray())
            if (u["base"_L1].toString() == name && u["trade_ready"_L1].toBool()) uniques << u.toObject().toVariantMap();
        const QVariantList glow{look.glow[0], look.glow[1], look.glow[2]};
        tablets_ << QVariantMap{{u"name"_s, name}, {u"short"_s, own}, {u"glyph"_s, look.glyph}, {u"glow"_s, glow}, {u"accent"_s, QString::fromLatin1(look.accent)},
                                {u"icon"_s, QString::fromLatin1(look.icon)}, {u"does"_s, base["function"_L1].toString() + u". %1 uses."_s.arg(base["uses"_L1].toInt())},
                                {u"stacking"_s, base["stack_bonuses"_L1].toArray().toVariantList()}, {u"uniques"_s, uniques}, {u"plan"_s, plan.toVariantMap()},
                                {u"sub"_s, u"%1 rolls"_s.arg(rows.size())}};
    }
    readyGoals_ = builtIn(u"tablet_goals.json"_s)["goals"_L1].toArray();
    mine_ = QJsonDocument::fromJson(QSettings().value(u"tablets/mine"_s).toByteArray()).array();
    // Every tablet starts with its first way of farming.
    for (index_ = static_cast<int>(rows_.size()) - 1;; --index_) {
        useGoal(0);
        if (index_ == 0) break;
    }
}

void Tablets::touch(int goal) {
    goals_[index_] = goal;
    ++revision_;
    emit rowsChanged();
}

void Tablets::setIndex(int i) {
    if (i == index_ || i < 0 || i >= rows_.size()) return;
    index_ = i;
    trade_.say({});
    emit changed();
    emit goalsChanged();
    touch(goal());
}

int Tablets::picked() const {
    return static_cast<int>(std::ranges::count_if(rows(), [](const auto& r) { return r[u"picked"_s].toBool(); }));
}

void Tablets::setNeeded(int n) {
    neededs_[index_] = qBound(1, n, 4);
    touch(goal());
}

void Tablets::toggle(int i) {
    if (i < 0 || i >= rows().size()) return;
    auto& row = rows_[index_][i];
    row[u"picked"_s] = !row[u"picked"_s].toBool();
    touch();
}

void Tablets::setRoll(int i, int value) {
    if (i < 0 || i >= rows().size() || !rows()[i][u"adjustable"_s].toBool()) return;
    auto& row = rows_[index_][i];
    row[u"value"_s] = qBound(row[u"low"_s].toInt(), value, row[u"high"_s].toInt());
    touch();
}

void Tablets::pickSuggested() {
    for (auto& row : rows_[index_]) row[u"picked"_s] = row[u"suggested"_s];
    touch();
}

void Tablets::clear() {
    for (auto& row : rows_[index_]) row[u"picked"_s] = false;
    touch();
}

QJsonObject Tablets::tradeQuery() const {
    QJsonArray filters;
    for (const auto& row : rows())
        if (row[u"picked"_s].toBool()) filters << TradeSearch::filter(row);
    auto out = TradeSearch::query(current()[u"name"_s].toString(), filters, needed());
    auto query = out["query"_L1].toObject();
    QJsonObject groups;
    if (anyTablet()) {
        query.remove("type"_L1);
        groups["type_filters"_L1] = QJsonObject{{"filters"_L1, QJsonObject{{"category"_L1, QJsonObject{{"option"_L1, "map.tablet"_L1}}}}}};
    }
    if (corrupted_) groups["misc_filters"_L1] = QJsonObject{{"filters"_L1, QJsonObject{{"corrupted"_L1, QJsonObject{{"option"_L1, corrupted_ == 2 ? "true"_L1 : "false"_L1}}}}}};
    if (!groups.isEmpty()) query["filters"_L1] = groups;
    out["query"_L1] = query;
    return out;
}

bool Tablets::canBeAny() const {
    return picked() > 0 && std::ranges::none_of(rows(), [](const auto& r) { return r[u"picked"_s].toBool() && r[u"section"_s].toString().startsWith("Only on"_L1); });
}

void Tablets::setAnyTablet(bool on) {
    anyTablet_ = on;
    touch(goal());
}

void Tablets::setCorrupted(int c) {
    corrupted_ = qBound(0, c, 2);
    touch(goal());
}

// The person's own first, then those for this tablet, then those for any.
QList<QJsonObject> Tablets::goalsHere() const {
    const QString name = current()[u"name"_s].toString();
    QList<QJsonObject> out;
    for (const auto& [list, wanted] : {std::pair{&mine_, name}, {&readyGoals_, name}, {&readyGoals_, u"Any"_s}})
        for (const auto& g : *list)
            if (g["tablet"_L1].toString() == wanted) out << g.toObject();
    return out;
}

QVariantList Tablets::goals() const {
    QVariantList out;
    for (const auto& g : goalsHere()) {
        QStringList rolls;
        for (const auto& want : g["rolls"_L1].toArray())
            for (const auto& row : rows()) {
                if (row[u"name"_s].toString() != want["name"_L1].toString()) continue;
                const QString low = QString::number(want["least"_L1].toInt()), high = row[u"high"_s].toString();
                rolls << (row[u"adjustable"_s].toBool() ? QString(row[u"pattern"_s].toString()).replace(u'#', low == high ? low : low + u'-' + high) : row[u"text"_s].toString());
                break;
            }
        out << QVariantMap{{u"name"_s, g["name"_L1].toString()}, {u"about"_s, g["about"_L1].toString()}, {u"rolls"_s, rolls}, {u"needed"_s, g["needed"_L1].toInt()},
                           {u"any"_s, g["tablet"_L1] == "Any"_L1}, {u"mine"_s, !g.contains("about"_L1)}};
    }
    return out;
}

void Tablets::useGoal(int i) {
    const auto goals = goalsHere();
    if (i < 0 || i >= goals.size()) return;
    const auto& goal = goals[i];
    clear();
    for (const auto& want : goal["rolls"_L1].toArray())
        for (auto& row : rows_[index_])
            if (row[u"name"_s].toString() == want["name"_L1].toString()) {
                row[u"picked"_s] = true;
                if (row[u"adjustable"_s].toBool()) row[u"value"_s] = qBound(row[u"low"_s].toInt(), want["least"_L1].toInt(), row[u"high"_s].toInt());
                break;
            }
    neededs_[index_] = goal["needed"_L1].toInt();
    trade_.say({});
    touch(i);
}

void Tablets::saveGoal(const QString& name) {
    const QString title = name.simplified().left(40), tablet = current()[u"name"_s].toString();
    if (title.isEmpty() || picked() == 0) return;
    QJsonArray rolls;
    for (const auto& row : rows())
        if (row[u"picked"_s].toBool()) {
            QJsonObject roll{{"name"_L1, row[u"name"_s].toString()}};
            if (row[u"adjustable"_s].toBool()) roll["least"_L1] = row[u"value"_s].toInt();
            rolls << roll;
        }
    const QJsonObject goal{{"name"_L1, title}, {"tablet"_L1, tablet}, {"needed"_L1, needed()}, {"rolls"_L1, rolls}};
    for (qsizetype i = 0; i < mine_.size(); ++i)
        if (mine_[i]["name"_L1].toString().compare(title, Qt::CaseInsensitive) == 0 && mine_[i]["tablet"_L1].toString() == tablet) mine_.removeAt(i--);
    mine_.prepend(goal);
    QSettings().setValue(u"tablets/mine"_s, QJsonDocument(mine_).toJson(QJsonDocument::Compact));
    emit goalsChanged();
    touch(0);
}

void Tablets::removeGoal(int i) {
    const auto goals = goalsHere();
    if (i < 0 || i >= goals.size() || goals[i].contains("about"_L1)) return;
    for (qsizetype n = 0; n < mine_.size(); ++n)
        if (mine_[n].toObject() == goals[i]) {
            mine_.removeAt(n);
            break;
        }
    QSettings().setValue(u"tablets/mine"_s, QJsonDocument(mine_).toJson(QJsonDocument::Compact));
    emit goalsChanged();
    touch();
}

QJsonObject Tablets::uniqueQuery(int i) const {
    const auto unique = current()[u"uniques"_s].toList().value(i).toMap();
    return TradeSearch::query(unique[u"base"_s].toString(), {}, 0, unique[u"name"_s].toString());
}
