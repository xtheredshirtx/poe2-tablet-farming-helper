// Turns Craft of Exile's data.json and english.json into app/data/crafting.json.
//   make_crafting_data <data.json> <english.json> <crafting.json> <version> <date>
// Run it again after a patch with freshly saved copies of those two files.
#include "source_files.h"

#include <QCoreApplication>
#include <QMap>
#include <QSet>

#include <cstdio>

namespace {

QString range(double low, double high) {
    if (low == high) return number(low);
    return low < 0 ? u"("_s + number(low) + u" to "_s + number(high) + u")"_s : u"("_s + number(low) + u"-"_s + number(high) + u")"_s;
}

// One line for each stat, with the rolls written into the text.
QString modText(const QJsonObject& mod) {
    const auto stats = mod["stats"_L1].toArray();
    QStringList lines;
    for (qsizetype i = 0; i < stats.size();) {
        const auto label = stats[i]["label"_L1];
        QString text = plain(word(label));
        do {
            const auto r = stats[i]["range"_L1].toArray();
            const qsizetype at = text.indexOf(u'#');
            if (at >= 0 && r.size() == 2) {
                const double low = r[0].toDouble(), high = r[1].toDouble();
                const bool plus = at > 0 && text[at - 1] == u'+' && low < 0;
                text.replace(at - plus, 1 + plus, range(low, high));
            }
            ++i;
        } while (i < stats.size() && stats[i]["label"_L1] == label && text.contains(u'#'));
        if (text.contains(u'#')) std::fprintf(stderr, "Unfilled roll: %s\n", qPrintable(text));
        lines << text;
    }
    return lines.join(u'\n');
}

QStringList baseFacts(const QJsonObject& props, const QJsonObject& reqs) {
    QStringList out;
    const auto has = [&](const char* key) { return props[QLatin1StringView(key)].toDouble() != 0; };
    const auto get = [&](const char* key) { return props[QLatin1StringView(key)].toDouble(); };
    if (has("physical_damage_max")) out << u"%1-%2 physical damage"_s.arg(number(get("physical_damage_min")), number(get("physical_damage_max")));
    if (has("critical_strike_chance")) out << number(get("critical_strike_chance") / 100) + u"% critical hits"_s;
    if (has("attack_time")) out << QString::number(1000 / get("attack_time"), 'f', 2) + u" attacks a second"_s;
    if (has("armour")) out << number(get("armour")) + u" armour"_s;
    if (has("evasion")) out << number(get("evasion")) + u" evasion"_s;
    if (has("energyshield")) out << number(get("energyshield")) + u" energy shield"_s;
    if (has("ward")) out << number(get("ward")) + u" runic ward"_s;
    if (has("block")) out << number(get("block")) + u"% block"_s;
    if (has("spirit")) out << number(get("spirit")) + u" spirit"_s;
    QStringList needs;
    for (const auto& [key, label] : {std::pair{"strength", "Str"}, {"dexterity", "Dex"}, {"intelligence", "Int"}})
        if (const int v = reqs[QLatin1StringView(key)].toInt(); v > 0) needs << u"%1 %2"_s.arg(v).arg(QLatin1StringView(label));
    if (!needs.isEmpty()) out << u"needs "_s + needs.join(u", "_s);
    return out;
}

}  // namespace

int main(int argc, char* argv[]) {
    const QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 6) qFatal("make_crafting_data <data.json> <english.json> <crafting.json> <version> <date>");
    const auto data = load(args[1]).object();
    words = load(args[2]).array();

    const auto mods = byId(data["mods"_L1]), groups = byId(data["modgroups"_L1]), items = byId(data["items"_L1]);
    const auto tags = byId(data["tags"_L1]), categories = byId(data["categories"_L1]);

    const QHash<int, QString> sides{{1, u"prefix"_s}, {2, u"suffix"_s}, {5, u"corrupted"_s}};
    const QSet<int> skippedCategories{12, 13, 15};  // tablets, waystones, strongboxes

    QJsonObject outGroups;
    QJsonArray outClasses;
    QHash<int, QString> firstName;
    for (const auto& entry : data["classes"_L1]["entries"_L1].toArray()) {
        const int category = entry["group"_L1].toInt(), id = entry["id"_L1].toInt();
        if (skippedCategories.contains(category)) continue;
        // Weights by group, in tier order.
        QMap<int, QMap<int, int>> pool;
        const auto classMods = data["classmods"_L1][QString::number(id)].toObject();
        for (auto it = classMods.begin(); it != classMods.end(); ++it) {
            const auto mod = mods[it.key().toInt()];
            const auto group = groups[mod["group"_L1].toInt()];
            if (!sides.contains(group["type"_L1].toInt()) || !sources.contains(group["influence"_L1].toInt())) continue;
            pool[group["id"_L1].toInt()][mod["id"_L1].toInt()] = it.value().toInt();
        }
        QJsonArray outPool;
        for (auto g = pool.begin(); g != pool.end(); ++g) {
            const QString key = QString::number(g.key());
            QList<int> tiers;
            for (const auto& m : mods)
                if (m["group"_L1].toInt() == g.key()) tiers << m["id"_L1].toInt();
            std::ranges::sort(tiers, [&](int a, int b) {
                const int la = mods[a]["minlvl"_L1].toInt(), lb = mods[b]["minlvl"_L1].toInt();
                return la != lb ? la < lb : a < b;
            });
            if (!outGroups.contains(key)) {
                const auto group = groups[g.key()];
                QJsonArray outTiers, outTags;
                for (int t : tiers) outTiers << QJsonArray{mods[t]["minlvl"_L1].toInt(), plain(word(mods[t]["label"_L1])), modText(mods[t])};
                for (const auto& t : group["tags"_L1].toArray())
                    if (const QString name = plain(word(tags[t.toInt()]["label"_L1])); !name.isEmpty()) outTags << name;
                outGroups[key] = QJsonObject{{"side"_L1, sides[group["type"_L1].toInt()]}, {"source"_L1, sources[group["influence"_L1].toInt()]}, {"tags"_L1, outTags}, {"tiers"_L1, outTiers}};
            }
            QJsonArray weights;
            for (int t : tiers) weights << g.value().value(t, 0);
            outPool << QJsonArray{g.key(), weights};
        }

        QJsonArray outBases;
        for (const auto& item : data["items"_L1]["entries"_L1].toArray()) {
            if (item["class"_L1].toInt() != id) continue;
            const QString name = plain(word(item["label"_L1]));
            if (name.isEmpty()) continue;
            QStringList implicits;
            for (const auto& i : item["implicits"_L1].toArray())
                if (const QString text = modText(mods[i.toInt()]); !text.isEmpty()) implicits << text;
            outBases << QJsonObject{{"name"_L1, name}, {"level"_L1, item["drop"_L1].toInt()}, {"implicit"_L1, implicits.join(u'\n')},
                                    {"facts"_L1, baseFacts(item["props"_L1].toObject(), item["reqs"_L1].toObject()).join(u", "_s)}};
        }
        outClasses << QJsonObject{{"id"_L1, id}, {"name"_L1, plain(word(entry["label"_L1]))},
                                  {"category"_L1, plain(word(categories[category]["label"_L1]))}, {"pool"_L1, outPool}, {"bases"_L1, outBases}};
    }

    const auto describe = [&](int item) { return plain(word(data["items"_L1]["descriptions"_L1][QString::number(item)]["description"_L1])); };
    const auto itemName = [&](int item) { return plain(word(items[item]["label"_L1])); };
    QJsonArray outCurrency;
    QSet<int> seen;
    const auto add = [&](const QString& section, const QJsonObject& node) {
        const int item = node["item"_L1].toInt(-1);
        if (item < 0 || !items.contains(item) || seen.contains(item)) return;
        seen << item;
        int minimum = 0, maximum = 0;
        for (const auto& p : node["properties"_L1].toArray()) {
            if (p["key"_L1].toString() == "min_mod_level"_L1) minimum = p["value"_L1].toInt();
            if (p["key"_L1].toString() == "max_item_level"_L1) maximum = p["value"_L1].toInt();
        }
        outCurrency << QJsonObject{{"section"_L1, section}, {"name"_L1, itemName(item)}, {"text"_L1, describe(item)}, {"min"_L1, minimum}, {"max"_L1, maximum}};
    };
    const auto walk = [&](auto&& self, const QString& section, const QJsonValue& nodes) -> void {
        for (const auto& n : nodes.toArray()) {
            add(section, n.toObject());
            self(self, section, n["elements"_L1]);
        }
    };
    for (const auto& method : data["methods"_L1]["crafting"_L1].toArray()) walk(walk, plain(word(method["label"_L1])), method["elements"_L1]);
    for (const auto& omen : data["methods"_L1]["omens"_L1]["entries"_L1].toArray()) add(u"Omens"_s, omen.toObject());

    QJsonArray outEssences;
    const auto kinds = data["essences"_L1]["types"_L1].toArray();
    for (const auto& e : data["essences"_L1]["entries"_L1].toArray()) {
        // The same outcome often covers several item classes.
        QMap<int, QJsonArray> outcomes;
        const auto byItem = data["essences"_L1]["byessences"_L1][QString::number(e["id"_L1].toInt())].toObject();
        for (auto it = byItem.begin(); it != byItem.end(); ++it)
            for (const auto& mod : it.value().toArray()) {
                const QString key = QString::number(mod.toInt());
                QList<int> all, rolling;
                for (const auto& c : data["classes"_L1]["entries"_L1].toArray()) {
                    if (c["class"_L1].toInt() != it.key().toInt()) continue;
                    all << c["id"_L1].toInt();
                    if (data["classmods"_L1][QString::number(all.last())].toObject().contains(key)) rolling << all.last();
                }
                // "increased Evasion" goes only on boots that roll it; a modifier
                // that no boots roll is the essence's own and goes on all of them.
                for (int c : rolling.isEmpty() ? all : rolling) outcomes[mod.toInt()] << c;
            }
        QJsonArray out;
        for (auto it = outcomes.begin(); it != outcomes.end(); ++it) {
            const auto group = groups[mods[it.key()]["group"_L1].toInt()];
            out << QJsonObject{{"classes"_L1, it.value()}, {"text"_L1, modText(mods[it.key()])}, {"side"_L1, sides.value(group["type"_L1].toInt())}};
        }
        outEssences << QJsonObject{{"name"_L1, plain(word(e["label"_L1]))}, {"kind"_L1, kinds[e["type"_L1].toInt()]["id"_L1]}, {"gives"_L1, out}};
    }

    const QJsonObject out{{"source"_L1, "Craft of Exile"}, {"version"_L1, args[4]}, {"date"_L1, args[5]}, {"classes"_L1, outClasses},
                          {"groups"_L1, outGroups}, {"currency"_L1, outCurrency}, {"essences"_L1, outEssences}};
    QFile f(args[3]);
    if (!f.open(QIODevice::WriteOnly)) qFatal("Cannot write %s", qPrintable(args[3]));
    f.write(QJsonDocument(out).toJson(QJsonDocument::Compact));
    std::printf("%lld classes, %lld modifier groups, %lld currencies, %lld essences\n", outClasses.size(), outGroups.size(), outCurrency.size(), outEssences.size());
}
