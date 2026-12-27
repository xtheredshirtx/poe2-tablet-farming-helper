// Matches every gear modifier in Craft of Exile's files with its official
// trade ID and writes app/data/gear.json.
//   make_gear_data <data.json> <english.json> <trade2_stats.json> <gear.json>
// trade2_stats.json is a saved copy of pathofexile.com/api/trade2/data/stats.
#include "source_files.h"

#include <QCoreApplication>
#include <QMap>
#include <QSet>

#include <cstdio>

namespace {

struct Kind {
    const char* name;
    const char* section;
    const char* category;  // the trade site's own; empty searches everything
    QList<int> itemClasses;  // Craft of Exile's enums.classes
};
const QList<Kind> kKinds{
    {"Bows", "Two-handed weapons", "weapon.bow", {13}}, {"Crossbows", "Two-handed weapons", "weapon.crossbow", {80}},
    {"Quarterstaves", "Two-handed weapons", "weapon.warstaff", {58}}, {"Staves", "Two-handed weapons", "weapon.staff", {14}},
    {"Talismans", "Two-handed weapons", "weapon.talisman", {110}}, {"Traps", "Two-handed weapons", "weapon.trap", {98}},
    {"Two-handed axes", "Two-handed weapons", "weapon.twoaxe", {16}}, {"Two-handed maces", "Two-handed weapons", "weapon.twomace", {17}},
    {"Two-handed swords", "Two-handed weapons", "weapon.twosword", {15}},
    {"Claws", "One-handed weapons", "weapon.claw", {6}}, {"Daggers", "One-handed weapons", "weapon.dagger", {7}},
    {"Flails", "One-handed weapons", "weapon.flail", {85}}, {"One-handed axes", "One-handed weapons", "weapon.oneaxe", {11}},
    {"One-handed maces", "One-handed weapons", "weapon.onemace", {12}}, {"One-handed swords", "One-handed weapons", "weapon.onesword", {9}},
    {"Sceptres", "One-handed weapons", "weapon.sceptre", {32}}, {"Spears", "One-handed weapons", "weapon.spear", {79}},
    {"Wands", "One-handed weapons", "weapon.wand", {8}},
    {"Bucklers", "Offhand", "armour.buckler", {94}}, {"Crest shields", "Offhand", "armour.crestshield", {117}}, {"Foci", "Offhand", "armour.focus", {81}},
    {"Quivers", "Offhand", "armour.quiver", {20}}, {"Targes", "Offhand", "armour.targe", {116}}, {"Tower shields", "Offhand", "armour.towershield", {26}},
    {"Helmets", "Armour", "armour.helmet", {25}}, {"Body armours", "Armour", "armour.chest", {24}}, {"Gloves", "Armour", "armour.gloves", {22}}, {"Boots", "Armour", "armour.boots", {23}},
    {"Rings", "Jewellery", "accessory.ring", {5}}, {"Amulets", "Jewellery", "accessory.amulet", {4}}, {"Belts", "Jewellery", "accessory.belt", {21}},
    {"Jewels", "Jewels and flasks", "jewel", {42}}, {"Life flasks", "Jewels and flasks", "flask.life", {0}}, {"Mana flasks", "Jewels and flasks", "flask.mana", {1}},
    {"Charms", "Jewels and flasks", "flask.charm", {33}},
    {"Any attack weapon", "Several types", "weapon", {13, 80, 58, 110, 16, 17, 15, 6, 7, 85, 11, 12, 9, 79}}, {"Any wand, staff or sceptre", "Several types", "weapon.caster", {8, 14, 32}},
    {"Any armour or offhand", "Several types", "armour", {94, 117, 81, 20, 116, 26, 25, 24, 22, 23}}, {"Any jewellery", "Several types", "accessory", {5, 4, 21}},
    {"Any gear worn for defence", "Several types", "", {25, 24, 22, 23, 5, 4, 21}}};

QString key(const QString& text) {
    static const QRegularExpression plus(u"\\+(?=[#\\d])"_s);
    return plain(text).remove(plus).remove(u" (Local)"_s).toLower();
}

// Stats most buyers look for come first in the list.
int popularity(const QString& text) {
    static const QStringList first{u"increased Movement Speed"_s, u"to Level of all"_s, u"increased Physical Damage"_s, u"Physical Damage"_s, u"to maximum Life"_s, u"additional Projectile"_s,
        u"to Spirit"_s, u"increased Spirit"_s, u"more Spell Damage"_s, u"increased Spell Damage"_s, u"Rarity of Items"_s, u"increased Attack Speed"_s, u"increased Cast Speed"_s, u"Critical"_s,
        u"as Extra"_s, u"Damage to Attacks"_s, u"Adds #"_s, u"deal #"_s, u"to all Elemental Resistances"_s, u"to Fire Resistance"_s, u"to Cold Resistance"_s, u"to Lightning Resistance"_s,
        u"to Chaos Resistance"_s, u"increased Damage"_s, u"Projectile Damage"_s, u"Energy Shield"_s, u"Evasion"_s, u"Armour"_s, u"to maximum Mana"_s, u"to Strength"_s, u"to Dexterity"_s, u"to Intelligence"_s, u"to all Attributes"_s};
    for (qsizetype i = 0; i < first.size(); ++i)
        if (text.contains(first[i], Qt::CaseInsensitive)) return static_cast<int>(i);
    return static_cast<int>(first.size());
}

struct Tier {
    double low, high;
};
struct Stat {
    QString text;
    QStringList ids;
    bool inverted = false, average = false, number = false;
    // Tiers by modifier group, lowest first; `side` and `source` of each group.
    QMap<int, QList<Tier>> groups;
    QMap<int, QPair<QString, QString>> about;
};

}  // namespace

int main(int argc, char* argv[]) {
    const QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 5) qFatal("make_gear_data <data.json> <english.json> <trade2_stats.json> <gear.json>");
    const auto data = load(args[1]).object();
    words = load(args[2]).array();

    // The site words some stats twice, or once with "(Local)" for the item's own
    // numbers. An item only ever has one of them, so all are searched together.
    // Its explicit IDs also find desecrated, fractured and crafted modifiers.
    QHash<QString, QStringList> ids;
    QFile stats(args[3]);
    if (!stats.open(QIODevice::ReadOnly)) qFatal("Cannot read %s", qPrintable(args[3]));
    for (const auto& group : QJsonDocument::fromJson(stats.readAll())["result"_L1].toArray())
        if (group["id"_L1] == "explicit"_L1)
            for (const auto& e : group["entries"_L1].toArray()) ids[key(e["text"_L1].toString())] << e["id"_L1].toString();

    const auto mods = byId(data["mods"_L1]), groups = byId(data["modgroups"_L1]);
    QSet<QString> unmatched;
    QJsonArray out;
    for (const auto& kind : kKinds) {
        QMap<QString, QJsonObject> found;  // by first ID
        QMap<QString, int> order;
        QHash<QString, double> highest;
        for (const auto& c : data["classes"_L1]["entries"_L1].toArray()) {
            if (!kind.itemClasses.contains(c["class"_L1].toInt())) continue;
            QMap<QString, Stat> stats;
            const auto pool = data["classmods"_L1][QString::number(c["id"_L1].toInt())].toObject();
            QList<int> members;
            for (auto it = pool.begin(); it != pool.end(); ++it)
                if (it.value().toInt() > 0) members << it.key().toInt();
            std::ranges::sort(members, {}, [&](int m) { return std::pair(mods[m]["group"_L1].toInt(), mods[m]["minlvl"_L1].toInt()); });
            for (int m : members) {
                const auto group = groups[mods[m]["group"_L1].toInt()];
                const int type = group["type"_L1].toInt(), influence = group["influence"_L1].toInt();
                if ((type != 1 && type != 2) || !sources.contains(influence)) continue;
                const auto lines = mods[m]["stats"_L1].toArray();
                for (qsizetype i = 0; i < lines.size();) {
                    const auto label = lines[i]["label"_L1];
                    const QString text = plain(word(label));
                    const auto rolls = text.count(u'#');
                    double low = 0, high = 0;
                    int parts = 0;
                    do {
                        const auto range = lines[i]["range"_L1].toArray();
                        low += range[0].toDouble();
                        high += range[1].toDouble();
                        ++parts;
                        ++i;
                    } while (parts < rolls && i < lines.size() && lines[i]["label"_L1] == label);

                    QString official = key(text);
                    bool inverted = false;
                    if (!ids.contains(official)) {
                        // "reduced" is stored as a negative "increased".
                        for (const auto& [from, to] : {std::pair{u"reduced"_s, u"increased"_s}, {u"less"_s, u"more"_s}})
                            if (QString other = official; other.contains(from) && ids.contains(other.replace(from, to))) {
                                official = other;
                                inverted = true;
                            }
                    }
                    if (!ids.contains(official)) {
                        unmatched << text;
                        continue;
                    }
                    auto& stat = stats[ids[official].first()];
                    // A penalty such as "-10% to Resistances" is searched without a number.
                    stat.text = rolls == 1 && high <= 0 ? QString(text).replace(u'#', number(low) + (low == high ? QString() : u" to "_s + number(high))) : text;
                    stat.ids = ids[official];
                    stat.inverted = inverted;
                    stat.average = parts > 1;
                    stat.number = rolls > 0 && high > 0;
                    // The site searches the average of "Adds # to # Damage".
                    stat.groups[group["id"_L1].toInt()] << Tier{low / parts, high / parts};
                    stat.about[group["id"_L1].toInt()] = {type == 1 ? u"Prefix"_s : u"Suffix"_s, sources[influence]};
                }
            }
            for (auto s = stats.begin(); s != stats.end(); ++s) {
                const bool ordinary = std::ranges::any_of(s->about, [](const auto& a) { return a.second.isEmpty(); });
                double low = 1e9, sum = 0, best = -1, good = 0;
                QString side, source;
                for (auto g = s->groups.begin(); g != s->groups.end(); ++g) {
                    const auto& [itsSide, itsSource] = s->about[g.key()];
                    if (ordinary && !itsSource.isEmpty()) continue;
                    auto tiers = g.value();
                    std::ranges::sort(tiers, {}, &Tier::high);
                    low = qMin(low, tiers.first().low);
                    // An item can have the same stat from two modifiers.
                    sum = ordinary ? sum + tiers.last().high : qMax(sum, tiers.last().high);
                    if (tiers.last().high > best) {
                        best = tiers.last().high;
                        good = tiers[qMax(0, tiers.size() - 3)].low;
                        side = itsSide;
                        source = itsSource;
                    }
                }
                const QString id = s.key();
                if (found.contains(id) && highest[id] >= sum) {
                    if (low < found[id]["low"_L1].toDouble()) found[id]["low"_L1] = low;
                    continue;
                }
                const double lowest = found.contains(id) ? qMin(low, found[id]["low"_L1].toDouble(low)) : low;
                highest[id] = sum;
                if (!order.contains(id)) order[id] = static_cast<int>(order.size());
                QJsonObject row{{"text"_L1, s->text}, {"ids"_L1, QJsonArray::fromStringList(s->ids)}, {"side"_L1, side}};
                if (!source.isEmpty()) row["source"_L1] = source;
                if (s->inverted) row["inverted"_L1] = true;
                if (s->average) row["average"_L1] = true;
                if (s->number) {
                    row["low"_L1] = lowest;
                    row["high"_L1] = sum;
                    row["good"_L1] = good;
                }
                found[id] = row;
            }
        }
        if (found.isEmpty()) qFatal("Nothing found for %s", kind.name);
        QList<QString> sorted = found.keys();
        std::ranges::sort(sorted, {}, [&](const QString& id) {
            const auto& row = found[id];
            return std::tuple(row.contains("source"_L1), row["side"_L1].toString(), popularity(row["text"_L1].toString()), order[id]);
        });
        QJsonArray rows;
        for (const auto& id : sorted) rows << found[id];
        out << QJsonObject{{"name"_L1, kind.name}, {"section"_L1, kind.section}, {"category"_L1, kind.category}, {"stats"_L1, rows}};
        std::printf("%-28s %lld\n", kind.name, rows.size());
    }
    for (const auto& text : unmatched) std::printf("No trade ID: %s\n", qPrintable(text));
    QFile f(args[4]);
    if (!f.open(QIODevice::WriteOnly)) qFatal("Cannot write %s", qPrintable(args[4]));
    f.write(QJsonDocument(QJsonObject{{"kinds"_L1, out}}).toJson(QJsonDocument::Compact));
}
