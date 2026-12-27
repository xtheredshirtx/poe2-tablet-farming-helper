#include "item.h"

#include "trade.h"

#include <QRegularExpression>
#include <QSet>
#include <QtAlgorithms>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

struct Known {
    QHash<QString, QStringList> stats;  // the text in lower case, "+" before a number removed
    QSet<QString> bases;
};

QString key(QString text) {
    static const QRegularExpression space(u"\\s+"_s);
    return text.toLower().replace(space, u" "_s).replace(u"+#"_s, u"#"_s).trimmed();
}

const Known& known() {
    static const Known all = [] {
        Known k;
        const auto file = builtIn(u"trade_stats.json"_s);
        const auto stats = file["stats"_L1].toObject();
        for (auto it = stats.begin(); it != stats.end(); ++it)
            k.stats[key(it.key())] += it.value().toVariant().toStringList();
        for (const auto& b : file["bases"_L1].toArray()) k.bases << b.toString();
        return k;
    }();
    return all;
}

double toNumber(QString text) { return text.remove(u',').toDouble(); }

const QRegularExpression& numbers() {
    // "+57(41-60)": the sign, the roll and the range it came from.
    static const QRegularExpression re(u"([+-]?)(\\d[\\d,]*(?:\\.\\d+)?)(?:\\((-?[\\d.]+-?-?[\\d.]*)\\))?"_s);
    return re;
}

// The IDs of one kind; the site files fractured, desecrated and crafted
// modifiers under "explicit" as well.
QStringList idsOf(const QStringList& all, const ItemMod& mod) {
    QStringList prefixes;
    switch (mod.kind) {
        case ItemMod::Explicit: prefixes = {u"explicit."_s, u"desecrated."_s, u"fractured."_s, u"crafted."_s}; break;
        case ItemMod::Implicit: prefixes = {u"implicit."_s}; break;
        case ItemMod::Rune: prefixes = {u"rune."_s}; break;
        case ItemMod::Enchant: prefixes = {u"enchant."_s}; break;
    }
    for (const QString& p : prefixes)
        if (const auto ids = all.filter(QRegularExpression(u'^' + QRegularExpression::escape(p))); !ids.isEmpty()) return ids;
    return {};
}

// Finds `raw` on the trade site. Numbers in it may be rolls or fixed words
// ("for 4 seconds"), so every mix is tried, most rolls first.
bool match(const QString& raw, ItemMod& mod) {
    struct Part { QString text; double value; bool rolled; };
    QList<Part> parts;
    QStringList between;
    qsizetype at = 0;
    for (const auto& m : numbers().globalMatch(raw)) {
        between << raw.sliced(at, m.capturedStart() - at);
        const double n = toNumber(m.captured(2));
        parts << Part{m.captured(1) + m.captured(2), m.captured(1) == "-"_L1 ? -n : n, !m.captured(3).isEmpty()};
        at = m.capturedEnd();
    }
    between << raw.sliced(at);
    if (parts.size() > 6) return false;

    QList<int> mixes;
    for (int mix = 0; mix < 1 << parts.size(); ++mix) {
        bool possible = true;  // a set bit keeps that number as a word
        for (int i = 0; i < parts.size(); ++i) possible &= !(mix >> i & 1 && parts[i].rolled);
        if (possible) mixes << mix;
    }
    std::stable_sort(mixes.begin(), mixes.end(), [](int a, int b) { return qPopulationCount(uint(a)) < qPopulationCount(uint(b)); });

    static const std::pair<QString, QString> opposites[] = {{u"reduced"_s, u"increased"_s}, {u"less"_s, u"more"_s}, {u"increased"_s, u"reduced"_s}, {u"more"_s, u"less"_s}};
    for (const int mix : mixes) {
        QString text = between[0], shown = between[0];
        double sum = 0;
        int rolls = 0;
        bool rolled = false;
        for (int i = 0; i < parts.size(); ++i) {
            const bool word = mix >> i & 1;
            text += (word ? parts[i].text : u"#"_s) + between[i + 1];
            shown += parts[i].text + between[i + 1];
            if (word) continue;
            sum += parts[i].value;
            ++rolls;
            rolled |= parts[i].rolled;
        }
        const auto found = [&](const QString& k, bool inverted) {
            const QStringList ids = idsOf(known().stats.value(k), mod);
            if (ids.isEmpty()) return false;
            mod.text = shown.simplified();
            mod.ids = ids;
            mod.inverted = inverted;
            mod.number = rolls > 0;
            mod.value = rolls ? sum / rolls : 0;
            mod.rolled = rolled;
            return true;
        };
        const QString k = key(text);
        if (found(k, false)) return true;
        for (const auto& [from, to] : opposites)
            if (k.contains(from) && found(QString(k).replace(from, to), true)) return true;
        // "Loads an additional bolt" is filed under "Loads # additional bolts".
        if (rolls == 0 && mix == 0)
            for (const auto& [one, many] : {std::pair{u" an additional "_s, u" # additional "_s}, {u" a additional "_s, u" # additional "_s}})
                if (k.contains(one))
                    for (const QString& end : {QString(), u"s"_s})
                        if (found(QString(k).replace(one, many) + end, false)) {
                            mod.number = true;
                            mod.value = 1;
                            return true;
                        }
        // "Loads 2 additional bolts" is filed under "Loads an additional bolt".
        static const QRegularExpression many(u"# additional ((?:\\w+ )?\\w+)s\\b"_s);
        if (rolls == 1 && k.contains(many) && found(QString(k).replace(many, u"an additional \\1"_s), false)) return true;
        // One charm slot, two charm slots.
        if (rolls > 0)
            if (k.endsWith(u's') ? found(k.chopped(1), false) : found(k + u's', false)) return true;
    }
    return false;
}

QString withoutRanges(const QString& raw) {
    static const QRegularExpression range(u"(?<=\\d)\\((?:-?[\\d.]+-?-?[\\d.]*)\\)|\\(\\.\\.\\.\\)"_s);
    return QString(raw).remove(range).simplified();
}

// Lines that belong to one modifier, or a whole block when the game gave no headers.
void readMods(QStringList lines, const ItemMod& about, bool mustMatch, Item& item) {
    static const QRegularExpression tag(u" \\((implicit|rune|enchant|fractured|desecrated|crafted|augmented)\\)$"_s);
    QList<ItemMod> mods;
    QStringList raw;
    for (QString line : lines) {
        line.remove(u" \u2014 Unscalable Value"_s).remove(u"(...)"_s);
        ItemMod mod = about;
        for (auto m = tag.match(line); m.hasMatch(); m = tag.match(line)) {
            const QString word = m.captured(1);
            if (word == "implicit"_L1) mod.kind = ItemMod::Implicit;
            else if (word == "rune"_L1) mod.kind = ItemMod::Rune;
            else if (word == "enchant"_L1) mod.kind = ItemMod::Enchant;
            else if (word != "augmented"_L1) mod.note = word;
            line.chop(m.capturedLength());
        }
        raw << line;
        mods << mod;
    }
    QList<ItemMod> found;
    bool any = false;
    for (qsizetype i = 0; i < raw.size();) {
        // Some modifiers take up to four lines.
        qsizetype used = 0;
        ItemMod mod = mods[i];
        for (qsizetype n = qMin<qsizetype>(4, raw.size() - i); n > 0 && !used; --n)
            if (match(raw.sliced(i, n).join(u' '), mod)) used = n;
        any |= used > 0;
        if (!used) {
            mod.text = withoutRanges(raw[i]);
            used = 1;
        }
        found << mod;
        i += used;
    }
    if (!mustMatch || any) item.mods += found;
}

ItemMod aboutHeader(const QString& header) {
    static const QRegularExpression tier(u"\\(Tier: (\\d+)\\)"_s);
    ItemMod mod;
    if (header.contains(u"Implicit Modifier"_s)) mod.kind = ItemMod::Implicit;
    else if (header.contains(u"Enhancement"_s)) mod.kind = ItemMod::Enchant;
    for (const auto& word : {u"Fractured"_s, u"Desecrated"_s, u"Crafted"_s})
        if (header.contains(word)) mod.note = word.toLower();
    mod.tier = tier.match(header).captured(1).toInt();
    return mod;
}

// "Crackling Temple Maul of the Brute" has the base Temple Maul.
QString baseIn(QString line) {
    if (line.startsWith("Superior "_L1)) line.remove(0, 9);
    if (known().bases.contains(line)) return line;
    const QStringList words = line.split(u' ');
    for (qsizetype n = words.size() - 1; n > 0; --n)
        for (qsizetype i = 0; i + n <= words.size(); ++i)
            if (const QString part = words.sliced(i, n).join(u' '); known().bases.contains(part)) return part;
    return line;
}

double average(const QString& ranges) {
    // "27-36 (fire), 9-13 (cold)"
    static const QRegularExpression range(u"([\\d,]+)-([\\d,]+)"_s);
    double sum = 0;
    for (const auto& m : range.globalMatch(ranges)) sum += (toNumber(m.captured(1)) + toNumber(m.captured(2))) / 2;
    return sum;
}

}  // namespace

double Item::fact(const QString& what) const {
    static const QRegularExpression number(u"-?\\d[\\d,]*(?:\\.\\d+)?"_s);
    return toNumber(number.match(facts.value(what)).captured());
}

double Item::physicalDps() const { return average(facts.value(u"Physical Damage"_s)) * attacks(); }

double Item::elementalDps() const {
    double hit = 0;
    for (const auto& kind : {u"Elemental Damage"_s, u"Fire Damage"_s, u"Cold Damage"_s, u"Lightning Damage"_s}) hit += average(facts.value(kind));
    return hit * attacks();
}

Item readItem(const QString& text) {
    Item item;
    if (text.size() > 20000 || !text.trimmed().startsWith("Item Class: "_L1)) return item;
    QList<QStringList> blocks{{}};
    for (const auto& l : text.split(u'\n')) {
        const QString line = l.trimmed();
        if (line.startsWith("--------"_L1)) blocks << QStringList();
        else if (!line.isEmpty()) blocks.last() << line;
    }

    QStringList names;
    for (const QString& line : blocks.takeFirst()) {
        if (line.startsWith("Item Class: "_L1)) item.itemClass = line.sliced(12);
        else if (line.startsWith("Rarity: "_L1)) item.rarity = line.sliced(8);
        else if (!line.startsWith("You cannot use this item"_L1)) names << line;
    }
    if (names.isEmpty()) return item;
    item.detailed = text.contains(u"\n{ "_s);
    if (names.size() > 1) {
        item.name = names[0];
        item.base = names[1].startsWith("Superior "_L1) ? names[1].sliced(9) : names[1];
    } else {
        item.base = item.rarity == "Currency"_L1 || item.rarity == "Gem"_L1 ? names[0] : baseIn(names[0]);
        if (item.rarity == "Magic"_L1) item.name = names[0];
    }

    bool afterLevel = false;
    for (const QStringList& block : blocks) {
        if (block.isEmpty()) continue;
        static const QStringList flags{u"Corrupted"_s, u"Twice Corrupted"_s, u"Mirrored"_s, u"Sanctified"_s, u"Fractured Item"_s};
        if (const QString first = block[0]; flags.contains(first) || first.startsWith("Unidentified"_L1)) {
            for (const QString& line : block) {
                item.corrupted |= line.endsWith("Corrupted"_L1);
                item.mirrored |= line == "Mirrored"_L1;
                item.sanctified |= line == "Sanctified"_L1;
                item.identified &= !line.startsWith("Unidentified"_L1);
            }
            continue;
        }
        if (block[0].startsWith(u'{')) {
            ItemMod about;
            QStringList lines;
            for (const QString& line : block) {
                if (!line.startsWith(u'{')) {
                    lines << line;
                    continue;
                }
                if (!lines.isEmpty()) readMods(lines, about, false, item);
                lines.clear();
                about = aboutHeader(line);
            }
            readMods(lines, about, false, item);
            continue;
        }
        static const QRegularExpression fact(u"^([A-Z][A-Za-z ]+): (.+)$"_s), tagged(u" \\((?:implicit|rune|enchant|fractured|desecrated|crafted)\\)$"_s);
        const bool hasTag = !block.filter(tagged).isEmpty();
        bool facts = false;
        for (const QString& line : block)
            if (const auto m = fact.match(line); m.hasMatch() && !hasTag) {
                facts = true;
                if (!item.facts.contains(m.captured(1))) item.facts[m.captured(1)] = m.captured(2);
            }
        afterLevel |= item.facts.contains(u"Item Level"_s);
        if (facts) continue;
        // Without headers only a known text tells a modifier from a story line.
        if (hasTag || (afterLevel && !item.detailed)) readMods(block, {}, !hasTag, item);
    }
    item.level = int(item.fact(u"Item Level"_s));
    item.stack = qMax(1, int(item.fact(u"Stack Size"_s)));
    item.sockets = int(item.facts.value(u"Sockets"_s).count(u'S'));
    return item;
}
