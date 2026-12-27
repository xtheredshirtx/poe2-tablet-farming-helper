// Checks the data and choices behind the Tablets, Waystones and Crafting pages.
#include "atlas.h"
#include "crafting.h"
#include "expedition.h"
#include "farms.h"
#include "filter_studio.h"
#include "gear.h"
#include "price_check.h"
#include "tablets.h"
#include "waystones.h"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QSettings>
#include <QTemporaryDir>

#include <cstdio>

using namespace Qt::StringLiterals;

namespace {

int passed = 0, failed = 0;
void check(bool ok, const QString& what) {
    ++(ok ? passed : failed);
    if (!ok) std::printf("FAILED  %s\n", qPrintable(what));
}

QVariantMap named(const QVariantList& list, const QString& name) {
    for (const auto& v : list)
        if (v.toMap()[u"name"_s] == name) return v.toMap();
    return {};
}

QVariantMap withText(const QVariantList& list, const QString& part) {
    for (const auto& v : list)
        if (v.toMap()[u"text"_s].toString().contains(part)) return v.toMap();
    return {};
}

void tablets() {
    Tablets t;
    check(t.list().size() == 8, u"eight tablets"_s);
    const int expected[] = {37, 33, 31, 33, 33, 32, 24, 31};
    for (int i = 0; i < 8; ++i) {
        t.setIndex(i);
        const QString name = t.current()[u"name"_s].toString();
        check(t.rowCount() == expected[i], u"%1 has %2 rolls"_s.arg(name).arg(t.rowCount()));
        check(t.picked() > 0, name + u" starts with players' picks"_s);
        QSet<QString> ids;
        for (int r = 0; r < t.rowCount(); ++r) {
            const auto row = t.row(r);
            ids << row[u"id"_s].toString();
            check(row[u"id"_s].toString().startsWith("explicit.stat_"_L1), row[u"text"_s].toString() + u" has a trade ID"_s);
            check(!row[u"text"_s].toString().contains(u'#'), row[u"text"_s].toString() + u" shows its roll"_s);
            if (row[u"adjustable"_s].toBool()) check(row[u"low"_s].toInt() < row[u"high"_s].toInt(), row[u"text"_s].toString() + u" has a range"_s);
        }
        check(ids.size() == t.rowCount(), name + u" has no repeated trade ID"_s);
    }

    t.setIndex(1);  // Ritual
    t.clear();
    check(t.picked() == 0 && t.needed() == 1, u"clear removes every pick"_s);
    check(t.tradeQuery()["query"_L1]["stats"_L1][0]["type"_L1] == "and"_L1, u"no picks searches the tablet alone"_s);
    for (int r = 0; r < t.rowCount(); ++r) {
        const QString name = t.row(r)[u"name"_s].toString();
        if (name != "of the Dogma"_L1 && name != "of Omens"_L1) continue;
        t.toggle(r);
        t.setRoll(r, name == "of Omens"_L1 ? 999 : 25);
    }
    t.setNeeded(2);
    const auto stats = t.tradeQuery()["query"_L1]["stats"_L1][0];
    check(stats["value"_L1]["min"_L1].toInt() == 2 && stats["filters"_L1].toArray().size() == 2, u"both picks are searched"_s);
    for (const auto& f : stats["filters"_L1].toArray()) {
        if (f["id"_L1] == "explicit.stat_2282052746"_L1) check(f["value"_L1] == QJsonObject{{"max"_L1, -25}}, u"cheaper rolls are searched as negative numbers"_s);
        else check(f["value"_L1] == QJsonObject{{"min"_L1, 70}}, u"a roll cannot go past its range"_s);
    }
    t.setNeeded(4);
    check(t.needed() == 2, u"cannot need more rolls than were picked"_s);
    const auto unique = t.uniqueQuery(0)["query"_L1].toObject();
    check(unique["name"_L1] == "Freedom of Faith"_L1 && unique["type"_L1] == "Ritual Tablet"_L1, u"unique tablets are searched by name"_s);
    t.setIndex(0);
    check(t.current()[u"uniques"_s].toList().isEmpty(), u"uniques that are not in the league are left out"_s);
}

void waystones() {
    QSettings().clear();
    Waystones w;
    const auto find = [&](const QString& name) {
        for (int i = 0; i < w.rowCount(); ++i)
            if (w.row(i)[u"name"_s] == name) return i;
        return -1;
    };
    check(w.rowCount() == 33, u"33 modifiers at tiers 11-16, found %1"_s.arg(w.rowCount()));
    check(find(u"Splitting"_s) < 0 && find(u"of Nemeses"_s) < 0, u"removed modifiers are gone"_s);
    check(w.dangers().size() == 20, u"every danger has a name"_s);
    bool skipping = false, ordered = true;
    for (int i = 0; i < w.rowCount(); ++i) {
        ordered = ordered && (!skipping || w.row(i)[u"skip"_s].toBool());
        skipping = w.row(i)[u"skip"_s].toBool();
        check(!w.row(i)[u"harm"_s].toString().isEmpty(), w.row(i)[u"name"_s].toString() + u" says what it does"_s);
    }
    check(ordered, u"the skip list comes last"_s);
    check(w.row(find(u"of Exposure"_s))[u"harm"_s] == u"-(6-8)% maximum Player Resistances"_s, u"negative rolls read well"_s);
    check(w.row(find(u"of Exposure"_s))[u"skip"_s].toBool(), u"lower resistances start on the skip list"_s);
    w.toggleDanger(u"max_resist_penalty"_s);
    check(!w.row(find(u"of Exposure"_s))[u"skip"_s].toBool(), u"dangers can be allowed"_s);

    w.toggle(find(u"Fleeting"_s));  // 9% pack size, 25% Waystones
    w.toggle(find(u"Destructive"_s));  // 9% pack size, 15% Waystones
    const auto lines = w.total()[u"lines"_s].toList();
    check(lines[0].toList()[1] == 40 && lines[1].toList()[1] == 18, u"rewards add up"_s);
    check(w.total()[u"tablets"_s] == 1, u"two modifiers take one tablet"_s);
    w.setTier(0);
    check(find(u"Fleeting"_s) < 0 && w.total()[u"count"_s] == 1, u"a modifier that cannot roll at the tier is dropped"_s);
    check(find(u"of Buffering"_s) >= 0, u"modifiers for every tier stay"_s);
    w.setTier(2);
    check(find(u"of Buffering"_s) >= 0, u"modifiers for every tier are at the top too"_s);
    w.clear();
    for (int i = 0; i < w.rowCount(); ++i) w.toggle(i);
    check(w.total()[u"count"_s] == 8 && w.total()[u"tablets"_s] == 3, u"eight modifiers at most"_s);
    QSettings().clear();
}

void crafting() {
    Crafting c;
    check(c.kindName().startsWith("Bows"_L1), u"starts on bows"_s);
    const auto choose = [&](const QString& name) {
        for (int i = 0; i < c.kinds().size(); ++i)
            if (c.kinds()[i].toMap()[u"name"_s] == name) return c.setKind(i);
        check(false, u"there is a type called "_s + name);
    };
    for (int i = 0; i < c.kinds().size(); ++i) {
        c.setKind(i);
        check(!c.prefixes().isEmpty() || !c.suffixes().isEmpty(), c.kindName() + u" has modifiers"_s);
        check(!c.bases().isEmpty(), c.kindName() + u" has bases"_s);
        for (const auto& side : {c.prefixes(), c.suffixes()})
            for (const auto& row : side)
                if (row.toMap()[u"text"_s].toString().contains(u'#') || row.toMap()[u"text"_s].toString().contains(u'[')) check(false, row.toMap()[u"text"_s].toString());
    }
    choose(u"Boots, evasion, energy shield"_s);
    c.setItemLevel(82);
    check(withText(c.prefixes(), u"Movement Speed"_s)[u"text"_s] == u"35% increased Movement Speed"_s, u"boots reach 35% at level 82"_s);
    c.setItemLevel(81);
    const auto speed = withText(c.prefixes(), u"Movement Speed"_s);
    check(speed[u"text"_s] == u"30% increased Movement Speed"_s, u"and 30% at level 81"_s);
    check(speed[u"tiers"_s].toList().first().toMap()[u"why"_s] == u"needs item level 82"_s, u"it says what level the best tier needs"_s);
    check(withText(c.suffixes(), u"Decompose"_s).isEmpty(), u"Bloodmarks are kept apart from ordinary modifiers"_s);
    check(c.sources().contains(u"Bloodmarked"_s) && c.sources().contains(u"Desecrated"_s), u"special sources can be chosen"_s);
    c.setSource(u"Desecrated"_s);
    check(!c.suffixes().isEmpty() && withText(c.suffixes(), u"to Fire Resistance"_s).isEmpty(), u"desecrated modifiers are listed alone"_s);
    choose(u"Rings"_s);
    check(c.source().isEmpty(), u"changing item returns to ordinary crafting"_s);
    c.setOrb(4);
    for (const auto& row : c.suffixes())
        for (const auto& tier : row.toMap()[u"tiers"_s].toList())
            if (tier.toMap()[u"level"_s].toInt() < 70 && tier.toMap()[u"can"_s].toBool()) check(false, u"perfect orbs block low tiers"_s);
    c.setOrb(0);
    c.setSearch(u"FIRE res"_s);
    check(c.suffixes().size() >= 1 && c.prefixes().isEmpty(), u"search ignores capitals"_s);
    c.setSearch({});

    choose(u"Boots, evasion, energy shield"_s);
    check(named(c.essences(), u"Essence of Hysteria"_s)[u"text"_s] == u"30% increased Movement Speed"_s, u"Hysteria gives boots movement speed"_s);
    for (const auto& e : c.essences())
        if (e.toMap()[u"name"_s] == u"Greater Essence of Enhancement"_s) check(e.toMap()[u"text"_s].toString().endsWith(u"Evasion and Energy Shield"_s), u"defence essences match the boots"_s);
    choose(u"Sceptres"_s);
    check(named(c.essences(), u"Greater Essence of Command"_s)[u"text"_s].toString().contains(u"(75-89)%"_s), u"Command matches the video guide"_s);
    check(named(c.currency(), u"Omen of Whittling"_s)[u"text"_s].toString().contains(u"remove the lowest level modifier"_s), u"omens use the game's words"_s);
    check(!named(c.currency(), u"Omen of Chaotic Rarity"_s)[u"limits"_s].toString().isEmpty(), u"removed omens are marked"_s);

    c.addToBill(u"Chaos Orb"_s, 2);
    c.addToBill(u"Divine Orb"_s, 1);
    check(c.billTotal() == u"384 ex (1.1 div)"_s, u"the bill adds up: "_s + c.billTotal());
    c.addToBill(u"Chaos Orb"_s, -5);
    check(c.bill().size() == 1, u"nothing goes below zero"_s);
    check(c.guides().size() == 11, u"eleven guides"_s);
}

void expedition() {
    Expedition e;
    check(e.rumours().size() == 20, u"twenty rumours"_s);
    int last = 0;
    for (const auto& r : e.rumours()) {
        const int rank = static_cast<int>(u"SABCD"_s.indexOf(r.toMap()[u"rank"_s].toString()));
        check(rank >= last, r.toMap()[u"rumour"_s].toString() + u" is in rank order"_s);
        last = rank;
        check(!r.toMap()[u"note"_s].toString().contains(u"July"_s), u"notes do not mention the old sheet"_s);
    }
    for (int i : {19, 0, 5, 7}) e.toggle(i);
    check(e.picks().size() == 3 && !e.picked(7), u"three rumours at most"_s);
    check(e.picks()[0].toMap()[u"rumour"_s] == e.rumours()[0].toMap()[u"rumour"_s], u"the best rumour comes first"_s);
    e.toggle(0);
    check(e.picks().size() == 2, u"a rumour can be taken off again"_s);
    check(e.setups().size() == 3, u"three tablet setups"_s);
    const QJsonObject query = e.tradeQuery(2);
    check(query["query"_L1]["type"_L1] == "Irradiated Tablet"_L1 && query["query"_L1]["stats"_L1][0]["filters"_L1].toArray().size() == 4, u"Grand Expeditions search Irradiated Tablets"_s);
}

void atlas() {
    QSettings().clear();
    Atlas a;
    for (int m = 0; m < 3; ++m) {
        a.setMaster(m);
        for (int i = 0; i < 12; ++i) check(a.option(i)[u"row"_s] == i / 3 + 1 && !a.option(i)[u"effect"_s].toString().isEmpty(), u"options are in rows of three"_s);
    }
    a.setMaster(0);
    // Every plan must mark something, or a name in it is out of date.
    for (int p = 0; p < a.plans().size(); ++p) {
        a.setPlan(p);
        int marked = 0;
        for (int i = 0; i < 12; ++i) marked += a.option(i)[u"suits"_s].toBool();
        check(marked > 0, a.plans()[p].toMap()[u"name"_s].toString() + u" marks an option"_s);
    }
    a.setMaster(1);
    for (int i = 0; i < 6; ++i) a.toggle(i);
    check(a.picks().size() == 4, u"four options at most"_s);
    Atlas again;
    check(again.master() == 1 && again.picks() == a.picks(), u"the plan is remembered"_s);
    again.setMaster(2);
    check(again.picks().isEmpty(), u"each Master has a plan of its own"_s);
    QSettings().clear();
}

void gear() {
    Gear g;
    const auto choose = [&](const QString& name) {
        for (int i = 0; i < g.kinds().size(); ++i)
            if (g.kinds()[i].toMap()[u"name"_s] == name) return g.setKind(i);
        check(false, u"there is gear called "_s + name);
    };
    const auto find = [&](const QString& text) {
        for (int i : g.shown())
            if (g.row(i)[u"shownText"_s].toString().contains(text)) return i;
        check(false, u"a modifier with "_s + text);
        return -1;
    };
    for (int k = 0; k < g.kinds().size(); ++k) {
        g.setKind(k);
        const QString name = g.kinds()[k].toMap()[u"name"_s].toString();
        check(g.shown().size() >= 8, name + u" has modifiers"_s);
        for (int i : g.shown()) {
            const auto row = g.row(i);
            const QString text = name + u": "_s + row[u"shownText"_s].toString();
            if (text.contains(u'#')) check(false, text + u" shows its roll"_s);
            if (row[u"number"_s].toBool() && !(row[u"low"_s].toDouble() <= row[u"good"_s].toDouble() && row[u"good"_s].toDouble() <= row[u"high"_s].toDouble())) check(false, text + u" starts within its range"_s);
        }
    }
    // Every ready-made search must find all of its modifiers.
    const auto ready = builtIn(u"gear_searches.json"_s)["searches"_L1].toArray();
    for (int i = 0; i < ready.size(); ++i) {
        g.useSearch(i);
        check(g.picks().size() == ready[i]["picks"_L1].toArray().size(), g.searches()[i] + u" is complete"_s);
        check(g.needed() == ready[i]["needed"_L1].toInt(), g.searches()[i] + u" asks for the right number"_s);
        for (const auto& id : ready[i]["totals"_L1].toObject().keys()) {
            bool offered = false;
            for (const auto& t : g.totals()) offered |= t.toMap()[u"id"_s] == id;
            check(offered, g.searches()[i] + u" shows its totals"_s);
        }
    }

    choose(u"Boots"_s);
    g.clear();
    check(g.empty(), u"clear empties the search"_s);
    g.toggle(find(u"increased Movement Speed"_s));
    g.toggle(find(u"reduced Attribute Requirements"_s));
    check(g.needed() == 2, u"a second pick is needed as well"_s);
    g.setRoll(find(u"increased Movement Speed"_s), 30);
    g.setRoll(find(u"reduced Attribute Requirements"_s), 25);
    g.setTotal(u"pseudo_total_elemental_resistance"_s, 60);
    g.setTotal(u"ev"_s, 200);
    g.setMaxPrice(20);
    const QJsonObject query = g.tradeQuery()["query"_L1].toObject();
    const auto filters = query["stats"_L1][0]["filters"_L1].toArray();
    check(filters.size() == 2 && filters[0]["value"_L1] == QJsonObject{{"min"_L1, 30}}, u"rolls are searched as minimums"_s);
    check(filters[1]["value"_L1] == QJsonObject{{"max"_L1, -25}}, u"reduced rolls are searched as negative numbers"_s);
    check(query["stats"_L1][1]["filters"_L1][0]["id"_L1] == "pseudo.pseudo_total_elemental_resistance"_L1, u"resistances are added up by the site"_s);
    const auto groups = query["filters"_L1];
    check(groups["type_filters"_L1]["filters"_L1]["category"_L1]["option"_L1] == "armour.boots"_L1, u"only boots are searched"_s);
    check(groups["equipment_filters"_L1]["filters"_L1]["ev"_L1]["min"_L1] == 200, u"evasion is searched"_s);
    check(groups["trade_filters"_L1]["filters"_L1]["price"_L1]["max"_L1] == 20, u"the price has a limit"_s);
    check(groups["misc_filters"_L1]["filters"_L1]["corrupted"_L1]["option"_L1] == "false"_L1, u"corrupted items are left out"_s);
    choose(u"Rings"_s);
    check(g.picks().isEmpty() && g.total(u"ev"_s) == 0 && g.total(u"pseudo_total_elemental_resistance"_s) == 60, u"changing type keeps only what it can have"_s);
    choose(u"Any attack weapon"_s);
    g.toggle(find(u"increased Physical Damage"_s));
    g.setRoll(g.picks()[0], 140);
    choose(u"Bows"_s);
    check(g.picks().size() == 1 && g.row(g.picks()[0])[u"value"_s] == 140, u"a narrower type keeps the pick and its roll"_s);
    choose(u"Any gear worn for defence"_s);
    check(!g.tradeQuery()["query"_L1]["filters"_L1]["type_filters"_L1]["filters"_L1].toObject().contains("category"_L1), u"any gear has no category"_s);
    g.setFind(u"zzz"_s);
    check(g.shown().isEmpty(), u"find can come up empty"_s);
}

const auto kBow = uR"(Item Class: Bows
Rarity: Rare
Test Song
Gemini Bow
--------
Quality: +20% (augmented)
Physical Damage: 100-1,100 (augmented)
Lightning Damage: 10-90 (lightning)
Critical Hit Chance: 5.00%
Attacks per Second: 1.50 (augmented)
--------
Requires: Level 78, 163 Dex
--------
Sockets: S S 
--------
Item Level: 82
--------
40% increased Physical Damage (rune)
--------
{ Implicit Modifier }
Bow Attacks have +50(25-50)% Surpassing chance to fire an additional Projectile
--------
{ Prefix Modifier "Merciless" (Tier: 1) — Damage, Physical, Attack }
173(170-179)% increased Physical Damage
{ Desecrated Prefix Modifier "Kurgal's" (Tier: 1) — Damage }
Adds 10(8-12) to 90(80-100) Lightning Damage
{ Fractured Suffix Modifier "of Infamy" (Tier: 1) — Attack, Speed }
25(23-25)% increased Attack Speed
{ Suffix Modifier "of the Sniper" (Tier: 2) }
+4(4-5) to Level of all Projectile Skills
{ Suffix Modifier "of Light" (Tier: 1) }
15% increased Light Radius
--------
Corrupted
--------
Note: ~b/o 10 divine
)"_s;

const auto kRing = uR"(Item Class: Rings
Rarity: Rare
Test Loop
Prismatic Ring
--------
Requires: Level 45
--------
Item Level: 79
--------
+8% to all Elemental Resistances (implicit)
--------
+90 to maximum Life
+15% to Cold Resistance
14% increased Rarity of Items found
+12 to Strength
)"_s;

void copiedItems() {
    const Item bow = readItem(kBow);
    check(bow.valid() && bow.name == "Test Song"_L1 && bow.base == "Gemini Bow"_L1 && bow.level == 82 && bow.sockets == 2 && bow.corrupted && bow.detailed, u"a bow is read"_s);
    check(bow.physicalDps() == 900 && bow.elementalDps() == 75, u"its damage a second counts thousands"_s);
    check(bow.mods.size() == 7, u"it has seven modifiers, not %1"_s.arg(bow.mods.size()));
    check(bow.mods[0].kind == ItemMod::Rune && bow.mods[0].ids.first().startsWith("rune."_L1), u"runes are kept apart"_s);
    check(bow.mods[1].kind == ItemMod::Implicit, u"implicit modifiers are kept apart"_s);
    check(bow.mods[2].text == "173% increased Physical Damage"_L1 && bow.mods[2].value == 173 && bow.mods[2].tier == 1, u"ranges are removed from the text"_s);
    check(bow.mods[3].value == 50 && bow.mods[3].note == "desecrated"_L1, u"added damage uses its average"_s);
    check(bow.mods[4].note == "fractured"_L1, u"fractured modifiers are marked"_s);
    for (const auto& m : bow.mods) check(!m.ids.isEmpty(), m.text + u" is known to the trade site"_s);

    const Item ring = readItem(kRing);
    check(ring.mods.size() == 5 && !ring.detailed && ring.mods[0].kind == ItemMod::Implicit && ring.mods[1].kind == ItemMod::Explicit, u"plain copies are read too"_s);

    const auto one = [](const QString& line) {
        const Item i = readItem(u"Item Class: Rings\r\nRarity: Rare\r\nA\r\nIron Ring\r\n--------\r\nItem Level: 80\r\n--------\r\n{ Suffix Modifier }\r\n"_s + line);
        return i.mods.value(0);
    };
    check(one(u"30% reduced Attribute Requirements"_s).ids.first() == "explicit.stat_3639275092"_L1, u"reduced requirements are found"_s);
    check(one(u"50(46-50)% reduced Ignite Duration on you"_s).value == 50, u"reduced durations are found"_s);
    check(one(u"Loads 2 additional bolts"_s).value == 2, u"plurals are found"_s);
    check(one(u"Blood tastes like copper"_s).ids.isEmpty(), u"unknown text has no ID"_s);

    const Item magic = readItem(u"Item Class: Two Hand Maces\nRarity: Magic\nCrackling Temple Maul of the Brute\n--------\nItem Level: 32\n"_s);
    check(magic.base == "Temple Maul"_L1, u"the base is found in a magic name"_s);
    check(readItem(u"Item Class: Rings\nRarity: Rare\nIron Ring\n--------\nItem Level: 5\n--------\nUnidentified\n"_s).identified == false, u"unidentified items are noticed"_s);
    check(!readItem(u"hello"_s).valid() && !readItem(QString()).valid() && !readItem(u"Item Class: "_s).valid(), u"other text is not an item"_s);
}

QJsonObject statsOf(const QJsonObject& query, int i) { return query["query"_L1]["stats"_L1][i].toObject(); }

void priceCheck() {
    PriceCheck p;
    check(p.empty() && !p.readText(u"not an item"_s) && p.empty(), u"other copied text is ignored"_s);
    check(p.readText(kBow) && p.fresh(), u"a copied item waits while the page is closed"_s);
    p.setOpen(true);
    check(!p.fresh(), u"opening the page clears the mark"_s);
    auto q = p.tradeQuery();
    auto filters = q["query"_L1]["filters"_L1];
    check(filters["equipment_filters"_L1]["filters"_L1]["pdps"_L1]["min"_L1] == 810, u"a physical bow is searched by 90% of its physical damage"_s);
    check(filters["type_filters"_L1]["filters"_L1]["category"_L1]["option"_L1] == "weapon.bow"_L1 && !q["query"_L1].toObject().contains("type"_L1), u"among all bows"_s);
    check(filters["misc_filters"_L1]["filters"_L1]["corrupted"_L1]["option"_L1] == "true"_L1, u"corrupted ones"_s);
    check(p.ticked() == 1 && statsOf(q, 0)["filters"_L1][0]["value"_L1]["min"_L1] == 4, u"with the skill levels as they are, and nothing dull"_s);
    p.setCloseness(2);
    check(p.tradeQuery()["query"_L1]["filters"_L1]["equipment_filters"_L1]["filters"_L1]["pdps"_L1]["min"_L1] == 900, u"the same rolls can be asked for"_s);
    for (int i = 0; i < p.rows(); ++i)
        if (p.row(i)[u"text"_s] == u"Physical damage a second"_s) p.setLeast(i, 500);
    p.setCloseness(0);
    check(p.tradeQuery()["query"_L1]["filters"_L1]["equipment_filters"_L1]["filters"_L1]["pdps"_L1]["min"_L1] == 500, u"a typed number stays"_s);

    check(p.canLoosen(), u"a search can be loosened"_s);

    p.readText(kRing);
    q = p.tradeQuery();
    const auto sums = statsOf(q, 1)["filters"_L1];
    check(sums[0]["value"_L1]["min"_L1] == 31, u"all three elements count: 8 x 3 + 15 = 39, less 20%"_s);
    check(sums[1]["value"_L1]["min"_L1] == 72, u"life is added up"_s);
    check(p.ticked() == 2, u"without tiers every useful modifier is ticked, not %1"_s.arg(p.ticked()));

    p.readText(u"Item Class: Foci\nRarity: Unique\nThe Eternal Spark\nCrystal Focus\n--------\nItem Level: 81\n--------\n{ Unique Modifier }\n56(50-70)% increased Energy Shield\n"_s);
    q = p.tradeQuery();
    check(q["query"_L1]["name"_L1] == "The Eternal Spark"_L1 && q["query"_L1]["type"_L1] == "Crystal Focus"_L1 && p.ticked() == 0, u"a unique is searched by name"_s);
    p.readText(u"Item Class: Waystones\nRarity: Rare\nA\nWaystone (Tier 15)\n--------\nItem Rarity: +50% (augmented)\n--------\nItem Level: 82\n"_s);
    q = p.tradeQuery();
    check(q["query"_L1]["type"_L1] == "Waystone (Tier 15)"_L1 && q["query"_L1]["filters"_L1]["map_filters"_L1]["filters"_L1]["map_iir"_L1]["min"_L1] == 40, u"a Waystone is searched by tier and bonuses"_s);

    // An answer in the site's shape: ten times one price, with one far below.
    QJsonArray answers;
    const auto listing = [](double amount, const QString& unit) {
        return QJsonObject{{"listing"_L1, QJsonObject{{"indexed"_L1, u"2026-12-20T00:00:00Z"_s}, {"price"_L1, QJsonObject{{"amount"_L1, amount}, {"currency"_L1, unit}}}}},
                           {"item"_L1, QJsonObject{{"name"_L1, u"A"_s}, {"typeLine"_L1, u"B"_s}, {"explicitMods"_L1, QJsonArray{QJsonObject{{"description"_L1, u"+5 to [Dexterity|Dex]"_s}}}}}}};
    };
    answers << listing(1, u"exalted"_s) << listing(20, u"exalted"_s) << listing(20, u"exalted"_s) << listing(1, u"divine"_s);
    p.showListings(231, u"abc"_s, answers);
    check(p.listings().size() == 4 && p.listings()[3].toMap()[u"price"_s] == u"1 div"_s && p.listings()[0].toMap()[u"mods"_s].toStringList().first() == "+5 to Dex"_L1, u"listings are shown as asked"_s);
    check(p.result()[u"headline"_s] == u"About 20 ex"_s && !p.result()[u"warning"_s].toString().isEmpty(), u"the middle price is the answer and bait is pointed out"_s);
    p.toggle(0);
    check(p.result()[u"stale"_s].toBool(), u"a changed search marks the answer as old"_s);
    p.showListings(0, {}, {});
    check(p.result()[u"headline"_s] == u"Nothing similar"_s, u"no match is said plainly"_s);
}

void tabletGoals() {
    Tablets t;
    QSettings().remove(u"tablets/mine"_s);
    int all = 0;
    for (int i = 0; i < 8; ++i) {
        t.setIndex(i);
        const auto goals = t.goals();
        check(goals.size() >= 6, t.current()[u"name"_s].toString() + u" has farming goals"_s);
        for (int g = 0; g < goals.size(); ++g, ++all) {
            const auto goal = goals[g].toMap();
            t.useGoal(g);
            const QString name = t.current()[u"short"_s].toString() + u", "_s + goal[u"name"_s].toString();
            check(t.goal() == g && t.picked() >= 3 && t.picked() == goal[u"rolls"_s].toStringList().size() && t.needed() == goal[u"needed"_s].toInt(), name + u" picks its rolls"_s);
            check(t.canBeAny() == goal[u"any"_s].toBool(), name + u" knows if any tablet will do"_s);
        }
    }
    check(all == 14 + 6 * 8, u"every goal is offered, not %1"_s.arg(all));
    t.setIndex(1);
    t.useGoal(0);
    t.setIndex(2);
    t.setIndex(1);
    check(t.goal() == 0 && t.picked() == 4, u"each tablet remembers its choice"_s);
    t.setAnyTablet(true);
    check(t.tradeQuery()["query"_L1]["type"_L1] == "Ritual Tablet"_L1, u"rolls of one tablet keep its type"_s);
    t.useGoal(int(t.goals().size()) - 1);
    t.setCorrupted(1);
    const auto query = t.tradeQuery()["query"_L1].toObject();
    check(!query.contains("type"_L1) && query["filters"_L1]["type_filters"_L1]["filters"_L1]["category"_L1]["option"_L1] == "map.tablet"_L1, u"shared rolls can be searched on every tablet"_s);
    check(query["filters"_L1]["misc_filters"_L1]["filters"_L1]["corrupted"_L1]["option"_L1] == "false"_L1, u"corrupted ones can be left out"_s);
    t.saveGoal(u" My  search "_s);
    check(t.goals()[0].toMap()[u"name"_s] == u"My search"_s && t.goals()[0].toMap()[u"mine"_s].toBool() && t.goal() == 0, u"own searches come first"_s);
    Tablets later;
    later.setIndex(1);
    later.useGoal(0);
    check(later.picked() == 4, u"own searches are kept"_s);
    later.removeGoal(0);
    check(!later.goals()[0].toMap()[u"mine"_s].toBool(), u"own searches can be deleted"_s);
    later.removeGoal(0);
    check(!later.goals().isEmpty() && later.goals()[0].toMap()[u"name"_s] != u"My search"_s, u"ready-made ones cannot"_s);
}

QString readAll(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}
void writeAll(const QString& path, const QString& text) {
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) f.write(text.toUtf8());
}

void filterItems() {
    const QTemporaryDir dir, elsewhere;
    const QString original = uR"(#===============================================================================================================
# [[0100]] Currency
#===============================================================================================================
Show # $type->currency $tier->stack
	StackSize >= 10
	BaseType == "Chaos Orb" "Regal Orb"
	SetFontSize 45
	CustomAlertSound "big.mp3" 300
Hide # $type->currency $tier->low
	AreaLevel < 20
	BaseType == "Regal Orb"
Show # $type->currency $tier->a
	BaseType == "Chaos Orb" "Regal Orb" "Vaal Orb"
	SetFontSize 40
	SetTextColor 1 2 3 255
	CustomAlertSound "ding.mp3" 200
#===============================================================================================================
# [[0200]] Omen (ritual)
#===============================================================================================================
Show # $type->omen $tier->a
	BaseType == "Omen of Light"
	SetFontSize 40
)"_s;
    writeAll(dir.filePath(u"Test.filter"_s), original);
    writeAll(dir.filePath(u"ding.mp3"_s), u"a"_s);
    writeAll(elsewhere.filePath(u"new.mp3"_s), u"b"_s);
    QSettings().remove(u"sounds"_s);
    QSettings().remove(u"filters"_s);

    FilterStudio f;
    f.openPath(dir.filePath(u"Test.filter"_s));
    f.setView(4);
    const auto find = [&](const QString& name) {
        for (const int i : f.shownItems())
            if (f.itemRow(i)[u"name"_s] == name) return i;
        return -1;
    };
    check(f.itemCount() == 4 && f.shownItems().size() == 4 && f.kinds() == QStringList{u"All drops except gear bases"_s, u"Currency"_s, u"Omens"_s}, u"every item is listed by kind"_s);
    check(f.itemRow(find(u"Regal Orb"_s))[u"sound"_s] == u"ding.mp3"_s && f.itemRow(find(u"Regal Orb"_s))[u"shown"_s].toBool(), u"an item shows how a single one drops"_s);

    f.choose(find(u"Regal Orb"_s));
    f.setSound(f.addSounds({QUrl::fromLocalFile(elsewhere.filePath(u"new.mp3"_s))}));
    check(f.itemRow(find(u"Regal Orb"_s))[u"sound"_s] == u"new.mp3"_s, u"one item can get its own sound"_s);
    check(f.itemRow(find(u"Chaos Orb"_s))[u"sound"_s] == u"ding.mp3"_s && f.itemRow(find(u"Vaal Orb"_s))[u"sound"_s] == u"ding.mp3"_s, u"and the others keep theirs"_s);
    check(f.selected()[u"name"_s] == u"Regal Orb"_s, u"it stays selected"_s);
    f.undo();
    check(f.itemRow(find(u"Regal Orb"_s))[u"sound"_s] == u"ding.mp3"_s && f.canRedo(), u"undo brings the old one back"_s);
    f.redo();
    check(f.itemRow(find(u"Regal Orb"_s))[u"sound"_s] == u"new.mp3"_s, u"redo repeats it"_s);

    f.tickShown(u"Currency"_s);
    check(f.ticked() == 3 && f.selected()[u"name"_s] == u"3 items"_s, u"a whole group can be ticked"_s);
    f.setVolume(111);
    check(f.itemRow(find(u"Regal Orb"_s))[u"volume"_s] == 111 && f.itemRow(find(u"Chaos Orb"_s))[u"volume"_s] == 111 && f.itemRow(find(u"Regal Orb"_s))[u"sound"_s] == u"new.mp3"_s, u"a shared volume leaves each its sound"_s);
    f.setShown(false);
    f.setOnly(3);
    check(f.shownItems().size() == 3, u"hidden items can be listed"_s);
    f.undo();
    f.setOnly(1);
    check(f.shownItems().size() == 3, u"so can those with a sound"_s);
    f.setOnly(0);
    f.untick();

    check(!f.ours(), u"a filter from elsewhere is not ours"_s);
    f.save();
    check(readAll(dir.filePath(u"Test.filter"_s)) == original, u"saving leaves the original alone"_s);
    check(f.name() == u"Test - edited"_s && f.ours() && !f.edited(), u"and goes on with the copy"_s);
    check(QFile::exists(dir.filePath(u"new.mp3"_s)), u"the new sound is put beside it"_s);
    const QString first = readAll(dir.filePath(u"Test - edited.filter"_s));
    f.choose(find(u"Omen of Light"_s));
    f.setSize(45);
    f.save();
    const auto backups = QDir(dir.filePath(u"Test - edited_backups"_s)).entryList(QDir::Files);
    check(f.name() == u"Test - edited"_s && readAll(dir.filePath(u"Test - edited.filter"_s)) != first, u"the next save updates the copy"_s);
    check(backups.size() == 1 && readAll(dir.filePath(u"Test - edited_backups/"_s + backups[0])) == first, u"and backs up what was there"_s);
    f.saveCopy();
    check(f.name() == u"Test - edited 2"_s, u"another copy gets a number"_s);
}

void recentItems() {
    PriceCheck p;
    p.readText(kBow);
    p.setCloseness(1);
    p.showListings(0, u"x"_s, {});
    p.readText(kRing);
    check(p.recent().size() == 2 && p.at() == 0 && p.item()[u"name"_s] == u"Test Loop"_s && p.result().isEmpty(), u"a second item takes the first one's place"_s);
    p.goTo(1);
    check(p.item()[u"name"_s] == u"Test Song"_s && p.result()[u"headline"_s] == u"Nothing similar"_s, u"going back finds its answer"_s);
    p.readText(kRing);
    check(p.recent().size() == 2 && p.at() == 0, u"the same item is not listed twice"_s);
    for (int i = 0; i < 30; ++i) p.readText(u"Item Class: Rings\nRarity: Rare\nRing %1\nIron Ring\n--------\nItem Level: 80\n"_s.arg(i));
    check(p.recent().size() == PriceCheck::kMostRecent && p.recent()[0].toMap()[u"name"_s] == u"Ring 29"_s, u"old ones are dropped in the end"_s);
    p.nudge(0, 1);
}

}  // namespace

int main(int argc, char* argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    app.setProperty("testing", true);  // never read the clipboard of the person
    QCoreApplication::setOrganizationName(u"TabletFarmingHelper"_s);
    QCoreApplication::setApplicationName(u"Tablet Farming Helper checks"_s);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    tablets();
    waystones();
    crafting();
    expedition();
    atlas();
    gear();
    copiedItems();
    priceCheck();
    recentItems();
    tabletGoals();
    filterItems();
    Farms farms;
    check(farms.list().size() == 6 && farms.tradeQuery()["query"_L1]["stats"_L1][0]["filters"_L1].toArray().size() == 4, u"the Dashboard still builds its search"_s);
    std::printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
