#include "gear.h"

#include "options.h"
#include "prices.h"

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

struct Total {
    const char* id;  // "pseudo_" ones add up modifiers; the rest are the item's own numbers
    const char* label;
    const char* sections;  // which kinds have it
};
constexpr Total kTotals[] = {
    {"pdps", "Physical damage a second", "attack"}, {"edps", "Elemental damage a second", "attack"}, {"aps", "Attacks a second", "attack"}, {"crit", "Critical hit chance", "attack"},
    {"ar", "Armour", "armour"}, {"ev", "Evasion", "armour"}, {"es", "Energy Shield", "armour focus"}, {"ward", "Runic Ward", "armour focus"}, {"block", "Block chance", "shield"}, {"spirit", "Spirit", "spirit"},
    {"pseudo_total_elemental_resistance", "Elemental resistances added up", "worn"}, {"pseudo_total_life", "Life added up", "worn"},
    {"rune_sockets", "Rune sockets", "attack caster armour focus"}};

// Which of the words above describe a trade category.
QStringList traits(const QString& category) {
    if (category == "weapon.sceptre"_L1) return {u"caster"_s, u"spirit"_s};
    if (category.startsWith("weapon.caster"_L1) || category == "weapon.wand"_L1 || category == "weapon.staff"_L1) return {u"caster"_s};
    if (category.startsWith("weapon"_L1)) return {u"attack"_s};
    if (category == "armour.focus"_L1) return {u"focus"_s, u"worn"_s};
    if (category == "armour.quiver"_L1) return {u"worn"_s};
    if (category == "armour.chest"_L1) return {u"armour"_s, u"worn"_s, u"spirit"_s};
    if (category.contains(u"shield"_s) || category == "armour.targe"_L1 || category == "armour.buckler"_L1 || category == "armour"_L1) return {u"armour"_s, u"worn"_s, u"shield"_s};
    if (category.startsWith("armour"_L1)) return {u"armour"_s, u"worn"_s};
    if (category.startsWith("accessory"_L1) || category.isEmpty()) return {u"worn"_s};
    return {};
}

double rounded(double v, double step) { return std::round(v / step) * step; }

}  // namespace

Gear::Gear(QObject* parent) : QObject(parent) {
    connect(&trade_, &TradeSearch::changed, this, &Gear::messageChanged);
    for (const auto& kind : builtIn(u"gear.json"_s)["kinds"_L1].toArray()) {
        kinds_ << QVariantMap{{u"name"_s, kind["name"_L1].toString()}, {u"section"_s, kind["section"_L1].toString()}};
        categories_ << kind["category"_L1].toString();
        QList<QVariantMap> rows;
        for (const auto& s : kind["stats"_L1].toArray()) {
            auto row = s.toObject().toVariantMap();
            QString text = row[u"text"_s].toString();
            const bool number = row.contains(u"high"_s), average = row[u"average"_s].toBool();
            if (average) text.replace(u"# to # "_s, QString());
            row[u"label"_s] = text;
            row[u"number"_s] = number;
            row[u"unit"_s] = text.contains(u"#%"_s) ? u"%"_s : QString();
            if (number) {
                const double low = row[u"low"_s].toDouble(), high = row[u"high"_s].toDouble();
                // Small rolls such as "6.5% leech" need decimals.
                const double step = high < 1 ? 0.01 : high <= 12 && (low != std::floor(low) || high != std::floor(high)) ? 0.1 : 1;
                row[u"step"_s] = step;
                row[u"low"_s] = step < 1 ? low : std::floor(low);
                row[u"high"_s] = step < 1 ? high : std::floor(high);
                row[u"good"_s] = rounded(row[u"good"_s].toDouble(), step);
                const QString range = low == high ? QString::number(high) : u"%1-%2"_s.arg(row[u"low"_s].toDouble()).arg(row[u"high"_s].toDouble());
                row[u"adjustable"_s] = row[u"low"_s] != row[u"high"_s];
                row[u"shownText"_s] = average ? text + u", average "_s + range : QString(text).replace(u'#', range);
            } else {
                row[u"adjustable"_s] = false;
                row[u"shownText"_s] = text;
            }
            // A tidy name for the search panel: "increased Movement Speed".
            QString name = text;
            name.remove(u"+#% "_s).remove(u"+# "_s).remove(u"#% "_s).remove(u"# "_s);
            if (name.startsWith("to "_L1)) name.remove(0, 3);
            if (!name.isEmpty()) name[0] = name[0].toUpper();
            row[u"name"_s] = name;
            rows << row;
        }
        rows_ << rows;
    }
    searches_ = builtIn(u"gear_searches.json"_s)["searches"_L1].toArray().toVariantList();
    for (int i = 0; i < kinds_.size(); ++i)
        if (kinds_[i].toMap()[u"name"_s] == u"Boots"_s) kind_ = i;
    refind();
}

QStringList Gear::searches() const {
    QStringList out;
    for (const auto& s : searches_) out << s.toMap()[u"name"_s].toString();
    return out;
}

void Gear::touch() {
    ++revision_;
    emit picksChanged();
}

void Gear::refind() {
    shown_.clear();
    const auto& rows = rows_[kind_];
    for (int i = 0; i < rows.size(); ++i)
        if (find_.isEmpty() || rows[i][u"shownText"_s].toString().contains(find_, Qt::CaseInsensitive) || rows[i][u"source"_s].toString().contains(find_, Qt::CaseInsensitive)) shown_ << i;
    emit listChanged();
}

void Gear::setFind(const QString& text) {
    if (text.trimmed() == find_) return;
    find_ = text.trimmed();
    refind();
}

int Gear::rowOf(const QString& stat) const {
    const auto& rows = rows_[kind_];
    for (int i = 0; i < rows.size(); ++i)
        if (rows[i][u"ids"_s].toStringList().contains(u"explicit.stat_"_s + stat)) return i;
    return -1;
}

void Gear::setKind(int k) {
    if (k == kind_ || k < 0 || k >= kinds_.size()) return;
    // Keep what the new type can also have: "any weapon" to "bow" loses nothing it can roll.
    QList<QPair<QString, QVariant>> keep;
    for (int i : picks_) keep << qMakePair(rows_[kind_][i][u"ids"_s].toStringList().first().section(u'_', 1), rolls_.contains(i) ? QVariant(rolls_[i]) : QVariant());
    kind_ = k;
    picks_.clear();
    rolls_.clear();
    for (const auto& [stat, roll] : keep)
        if (const int i = rowOf(stat); i >= 0) {
            picks_ << i;
            if (roll.isValid()) setRoll(i, roll.toDouble());
        }
    QStringList possible;
    for (const auto& t : totals()) possible << t.toMap()[u"id"_s].toString();
    totalValues_.removeIf([&](const auto& entry) { return !possible.contains(entry.key()); });
    note_.clear();
    trade_.say({});
    refind();
    emit changed();
    touch();
}

QVariantList Gear::totals() const {
    const auto has = traits(categories_[kind_]);
    QVariantList out;
    for (const auto& t : kTotals)
        for (const QString& word : QString::fromLatin1(t.sections).split(u' '))
            if (has.contains(word)) {
                out << QVariantMap{{u"id"_s, QString::fromLatin1(t.id)}, {u"label"_s, QString::fromLatin1(t.label)}};
                break;
            }
    return out;
}

QVariantMap Gear::row(int i) const {
    auto out = rows_[kind_].value(i);
    out[u"picked"_s] = picks_.contains(i);
    if (out[u"number"_s].toBool()) out[u"value"_s] = rolls_.value(i, out[u"good"_s].toDouble());
    return out;
}

void Gear::toggle(int i) {
    if (i < 0 || i >= rows_[kind_].size()) return;
    if (!picks_.removeOne(i)) {
        // While every pick is needed, a new one is needed too.
        if (needed() == picks_.size() && !picks_.isEmpty()) ++needed_;
        picks_ << i;
    }
    needed_ = needed();
    touch();
}

void Gear::setRoll(int i, double value) {
    const auto stat = rows_[kind_].value(i);
    if (!stat[u"number"_s].toBool()) return;
    rolls_[i] = rounded(qBound(stat[u"low"_s].toDouble(), value, stat[u"high"_s].toDouble()), stat[u"step"_s].toDouble());
    touch();
}

void Gear::setNeeded(int n) {
    needed_ = n;
    needed_ = needed();
    touch();
}

void Gear::setTotal(const QString& id, double value) {
    if (value > 0) totalValues_[id] = value;
    else totalValues_.remove(id);
    touch();
}

void Gear::setMaxPrice(double p) {
    maxPrice_ = qMax(0.0, p);
    touch();
}

void Gear::setInDivines(bool on) {
    inDivines_ = on;
    touch();
}

void Gear::setAllowCorrupted(bool on) {
    allowCorrupted_ = on;
    touch();
}

void Gear::clear() {
    picks_.clear();
    rolls_.clear();
    totalValues_.clear();
    needed_ = 1;
    note_.clear();
    trade_.say({});
    emit changed();
    touch();
}

void Gear::useSearch(int i) {
    const auto s = searches_.value(i).toMap();
    if (s.isEmpty()) return;
    clear();
    for (int k = 0; k < kinds_.size(); ++k)
        if (kinds_[k].toMap()[u"name"_s] == s[u"kind"_s]) setKind(k);
    for (const auto& stat : s[u"picks"_s].toList())
        if (const int at = rowOf(stat.toString()); at >= 0) picks_ << at;
    const auto numbers = s[u"totals"_s].toMap();
    for (auto it = numbers.begin(); it != numbers.end(); ++it) totalValues_[it.key()] = it.value().toDouble();
    needed_ = s[u"needed"_s].toInt();
    note_ = s[u"note"_s].toString();
    emit changed();
    touch();
}

QJsonObject Gear::tradeQuery() const {
    QJsonArray filters, sums;
    for (int i : picks_) {
        auto stat = row(i);
        // Without a slider the item either has it or not.
        if (!stat[u"adjustable"_s].toBool()) stat.remove(u"value"_s);
        for (const auto& id : stat[u"ids"_s].toStringList()) {
            QJsonObject filter{{"id"_L1, id}, {"disabled"_L1, false}};
            if (stat.contains(u"value"_s)) {
                const double v = stat[u"value"_s].toDouble();
                filter["value"_L1] = stat[u"inverted"_s].toBool() ? QJsonObject{{"max"_L1, -v}} : QJsonObject{{"min"_L1, v}};
            }
            filters << filter;
        }
    }
    QJsonObject numbers;
    for (const auto& t : totals()) {
        const QString id = t.toMap()[u"id"_s].toString();
        if (!totalValues_.contains(id)) continue;
        const QJsonObject least{{"min"_L1, totalValues_[id]}};
        if (id.startsWith("pseudo_"_L1)) sums << QJsonObject{{"id"_L1, u"pseudo."_s + id}, {"disabled"_L1, false}, {"value"_L1, least}};
        else numbers[id] = least;
    }

    QJsonArray stats;
    if (!filters.isEmpty()) stats << QJsonObject{{"type"_L1, "count"_L1}, {"value"_L1, QJsonObject{{"min"_L1, needed()}}}, {"filters"_L1, filters}};
    if (!sums.isEmpty() || stats.isEmpty()) stats << QJsonObject{{"type"_L1, "and"_L1}, {"filters"_L1, sums}};

    const auto option = [](const QString& value) { return QJsonObject{{"option"_L1, value}}; };
    QJsonObject type{{"rarity"_L1, option(u"nonunique"_s)}}, groups;
    if (const QString category = categories_[kind_]; !category.isEmpty()) type["category"_L1] = option(category);
    groups["type_filters"_L1] = QJsonObject{{"filters"_L1, type}};
    if (!numbers.isEmpty()) groups["equipment_filters"_L1] = QJsonObject{{"filters"_L1, numbers}};
    if (!allowCorrupted_) groups["misc_filters"_L1] = QJsonObject{{"filters"_L1, QJsonObject{{"corrupted"_L1, option(u"false"_s)}}}};
    if (maxPrice_ > 0) {
        // No currency named means "worth up to this many Exalted Orbs".
        const double most = maxPrice_ * (inDivines_ ? Prices::shared().of(u"Divine Orb"_s) : 1);
        groups["trade_filters"_L1] = QJsonObject{{"filters"_L1, QJsonObject{{"price"_L1, QJsonObject{{"max"_L1, std::round(most * 10) / 10}}}}}};
    }
    const QJsonObject query{{"status"_L1, option(Options::sellingId())}, {"stats"_L1, stats}, {"filters"_L1, groups}};
    return {{"query"_L1, query}, {"sort"_L1, QJsonObject{{"price"_L1, "asc"_L1}}}};
}
