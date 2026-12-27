#include "price_check.h"

#include "options.h"
#include "prices.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QLocale>
#include <QRegularExpression>
#include <QSettings>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// The game's item classes and the trade site's categories.
const QHash<QString, QString>& categories() {
    static const QHash<QString, QString> all{
        {u"Claws"_s, u"weapon.claw"_s}, {u"Daggers"_s, u"weapon.dagger"_s}, {u"One Hand Swords"_s, u"weapon.onesword"_s}, {u"One Hand Axes"_s, u"weapon.oneaxe"_s},
        {u"One Hand Maces"_s, u"weapon.onemace"_s}, {u"Spears"_s, u"weapon.spear"_s}, {u"Flails"_s, u"weapon.flail"_s}, {u"Two Hand Swords"_s, u"weapon.twosword"_s},
        {u"Two Hand Axes"_s, u"weapon.twoaxe"_s}, {u"Two Hand Maces"_s, u"weapon.twomace"_s}, {u"Quarterstaves"_s, u"weapon.warstaff"_s}, {u"Talismans"_s, u"weapon.talisman"_s},
        {u"Bows"_s, u"weapon.bow"_s}, {u"Crossbows"_s, u"weapon.crossbow"_s}, {u"Wands"_s, u"weapon.wand"_s}, {u"Sceptres"_s, u"weapon.sceptre"_s},
        {u"Staves"_s, u"weapon.staff"_s}, {u"Traps"_s, u"weapon.trap"_s}, {u"Helmets"_s, u"armour.helmet"_s}, {u"Body Armours"_s, u"armour.chest"_s},
        {u"Gloves"_s, u"armour.gloves"_s}, {u"Boots"_s, u"armour.boots"_s}, {u"Quivers"_s, u"armour.quiver"_s}, {u"Shields"_s, u"armour.shield"_s},
        {u"Tower Shields"_s, u"armour.shield"_s}, {u"Crest Shields"_s, u"armour.shield"_s}, {u"Targes"_s, u"armour.shield"_s}, {u"Bucklers"_s, u"armour.buckler"_s},
        {u"Foci"_s, u"armour.focus"_s}, {u"Amulets"_s, u"accessory.amulet"_s}, {u"Belts"_s, u"accessory.belt"_s}, {u"Rings"_s, u"accessory.ring"_s},
        {u"Jewels"_s, u"jewel"_s}, {u"Life Flasks"_s, u"flask.life"_s}, {u"Mana Flasks"_s, u"flask.mana"_s}, {u"Charms"_s, u"flask.charm"_s},
        {u"Waystones"_s, u"map.waystone"_s}, {u"Tablet"_s, u"map.tablet"_s}, {u"Tablets"_s, u"map.tablet"_s}, {u"Relics"_s, u"sanctum.relic"_s}};
    return all;
}

// Prices on the trade site name currency this way.
QString currencyName(const QString& id) {
    static const QHash<QString, QString> all{{u"exalted"_s, u"Exalted Orb"_s}, {u"divine"_s, u"Divine Orb"_s}, {u"chaos"_s, u"Chaos Orb"_s}, {u"annul"_s, u"Orb of Annulment"_s},
        {u"regal"_s, u"Regal Orb"_s}, {u"alch"_s, u"Orb of Alchemy"_s}, {u"vaal"_s, u"Vaal Orb"_s}, {u"aug"_s, u"Orb of Augmentation"_s},
        {u"transmute"_s, u"Orb of Transmutation"_s}, {u"mirror"_s, u"Mirror of Kalandra"_s}};
    return all.value(id, id);
}

QString shortName(const QString& id) { return id == "exalted"_L1 ? u"ex"_s : id == "divine"_L1 ? u"div"_s : id; }

QString amount(double v) { return QLocale(QLocale::English).toString(v, 'f', v < 10 && std::abs(v - std::round(v)) > 0.04 ? 1 : 0); }

// "25 ex", or "1.4 div" once it is worth a Divine Orb.
QString worth(double exalted) {
    const double divine = Prices::shared().of(u"Divine Orb"_s);
    if (divine > 0 && exalted >= divine * 0.995) return amount(exalted / divine) + u" div"_s;
    return exalted < 1 ? u"under 1 ex"_s : amount(exalted) + u" ex"_s;
}

QString ago(const QDateTime& then) {
    const qint64 minutes = qMax<qint64>(0, then.secsTo(QDateTime::currentDateTimeUtc()) / 60);
    const auto text = [](qint64 n, const QString& unit) { return u"%1 %2%3 ago"_s.arg(n).arg(unit, n == 1 ? QString() : u"s"_s); };
    if (minutes < 60) return text(qMax<qint64>(1, minutes), u"minute"_s);
    if (minutes < 48 * 60) return text(minutes / 60, u"hour"_s);
    return text(minutes / 60 / 24, u"day"_s);
}

QString plain(QString text) {
    static const QRegularExpression link(u"\\[(?:[^\\[\\]|]*\\|)?([^\\[\\]|]*)\\]"_s);
    return text.replace(link, u"\\1"_s);
}

bool matches(const QString& text, const char* pattern) { return QRegularExpression(QString::fromLatin1(pattern), QRegularExpression::CaseInsensitiveOption).match(text).hasMatch(); }

constexpr auto kElement = "^\\+?-?[\\d.]+% to .*(?:Fire|Cold|Lightning|Elemental).* Resistances?$";
constexpr auto kLife = "^\\+\\d+ to maximum Life$";
constexpr auto kDefence = "^(?:[\\d.]+% increased|\\+\\d+ to)(?: maximum)? (?:Armour|Evasion|Energy Shield|Runic Ward)(?: Rating)?(?:(?:,| and)(?: maximum)? (?:Armour|Evasion|Energy Shield|Runic Ward)(?: Rating)?)*$";
constexpr auto kDamage = "^(?:[\\d.]+% increased (?:Physical Damage|Attack Speed)|Adds \\d+ to \\d+ (?:Physical|Fire|Cold|Lightning) Damage)$";
constexpr auto kDull = "Light Radius|Attribute Requirements|Accuracy Rating|Thorns|Stun Threshold|Regeneration|per Enemy Killed|Charges|Duration of|Duration on you|Stun Duration";
constexpr auto kWanted = "Movement Speed|to Level of all|to Spirit|increased Spirit|Rarity of Items|additional Projectile|additional Arrow|as Extra|Critical Hit Chance|Critical Damage|Charm Slot|Allocates";

int elements(const QString& text) {
    if (text.contains(u"all Elemental"_s)) return 3;
    return int(text.contains(u"Fire"_s)) + int(text.contains(u"Cold"_s)) + int(text.contains(u"Lightning"_s));
}

}  // namespace

PriceCheck::PriceCheck(QObject* parent) : QObject(parent) {
    connect(&trade_, &TradeSearch::changed, this, &PriceCheck::messageChanged);
    connect(&trade_, &TradeSearch::found, this, &PriceCheck::showListings);
    connect(&Prices::shared(), &Prices::changed, this, [this] { if (item_.rarity == "Currency"_L1) showCurrency(); });
    connect(this, &PriceCheck::resultChanged, this, &PriceCheck::recentChanged);
    // Counts down while the trade site wants a pause, then searches.
    resume_.setInterval(1000);
    connect(&resume_, &QTimer::timeout, this, &PriceCheck::search);
    automatic_ = QSettings().value(u"price/automatic"_s, true).toBool();
    // Tests must not read what the person has on the clipboard.
    if (qApp->property("testing").toBool()) return;
    clipboard_ = new ClipboardWatch(this);
    connect(clipboard_, &ClipboardWatch::copied, this, &PriceCheck::copied);
}

void PriceCheck::copied(const QString& text) {
    const bool again = text == text_;
    if (!again && !readText(text)) return;
    // The popup opens on this, which also opens the page.
    emit arrived();
    if (automatic_ && open_ && item_.rarity != "Currency"_L1 && (!again || result_.isEmpty())) search();
}

bool PriceCheck::readText(const QString& text) {
    const Item read = readItem(text);
    if (!read.valid()) return false;
    if (!seen_.isEmpty()) seen_[at_] = now();
    // An item that was checked before comes back with its answer.
    for (int i = 0; i < seen_.size(); ++i)
        if (seen_[i].text == text) {
            seen_.move(i, 0);
            fresh_ = !open_;
            restore(0);
            return true;
        }
    text_ = text;
    item_ = read;
    fresh_ = !open_;
    result_.clear();
    listings_.clear();
    resultId_.clear();
    resume_.stop();
    trade_.forget();
    build();
    seen_.prepend(now());
    if (seen_.size() > kMostRecent) seen_.removeLast();
    at_ = 0;
    emit openChanged();
    emit itemChanged();
    emit resultChanged();
    touch();
    if (item_.rarity == "Currency"_L1) {
        if (!Prices::shared().live()) Prices::shared().update();
        showCurrency();
    }
    return true;
}

void PriceCheck::restore(int i) {
    at_ = i;
    const Check c = seen_[i];
    item_ = c.item;
    text_ = c.text;
    category_ = c.category;
    resultId_ = c.resultId;
    shown_ = c.shown;
    result_ = c.result;
    listings_ = c.listings;
    rows_ = c.rows;
    needed_ = c.needed;
    resume_.stop();
    trade_.forget();
    ++revision_;
    emit openChanged();
    emit itemChanged();
    emit resultChanged();
    emit picksChanged();
}

void PriceCheck::goTo(int i) {
    if (i < 0 || i >= seen_.size() || i == at_) return;
    seen_[at_] = now();
    restore(i);
}

QVariantList PriceCheck::recent() const {
    QVariantList out;
    for (int i = 0; i < seen_.size(); ++i) {
        const auto& shown = i == at_ ? shown_ : seen_[i].shown;
        const auto& result = i == at_ ? result_ : seen_[i].result;
        out << QVariantMap{{u"name"_s, shown[u"name"_s]}, {u"rarity"_s, shown[u"rarity"_s]}, {u"headline"_s, result.value(u"headline"_s, QString())}};
    }
    return out;
}

void PriceCheck::addNumber(const QString& group, const QString& id, const QString& text, double value, bool on) {
    if (value <= 0) return;
    Row r;
    r.kind = Row::Number;
    r.group = group;
    r.ids = {id};
    r.text = text;
    r.value = std::round(value * 100) / 100;
    r.number = true;
    r.on = on;
    rows_ << r;
}

void PriceCheck::build() {
    rows_.clear();
    category_ = categories().value(item_.itemClass);
    const bool unique = item_.rarity == "Unique"_L1, gem = item_.rarity == "Gem"_L1, currency = item_.rarity == "Currency"_L1, normal = item_.rarity == "Normal"_L1;
    const bool waystone = category_ == "map.waystone"_L1, tablet = category_ == "map.tablet"_L1, jewel = category_ == "jewel"_L1;
    const bool caster = category_ == "weapon.wand"_L1 || category_ == "weapon.staff"_L1 || category_ == "weapon.sceptre"_L1;
    const bool attack = category_.startsWith("weapon."_L1) && !caster, armour = category_.startsWith("armour."_L1) && category_ != "armour.quiver"_L1;
    const bool rare = !unique && !normal && (attack || armour || caster || category_ == "armour.quiver"_L1 || category_.startsWith("accessory."_L1));

    // The item's own numbers.
    const QString own = u"equipment_filters"_s, misc = u"misc_filters"_s, map = u"map_filters"_s, type = u"type_filters"_s;
    if (attack) {
        const double physical = item_.physicalDps(), elemental = item_.elementalDps(), all = physical + elemental;
        const bool mostlyOne = std::max(physical, elemental) >= all * 0.75;
        if (physical > 0 && elemental > 0) addNumber(own, u"dps"_s, u"Damage a second"_s, std::round(all), rare && !mostlyOne);
        addNumber(own, u"pdps"_s, u"Physical damage a second"_s, std::round(physical), rare && mostlyOne && physical > elemental);
        addNumber(own, u"edps"_s, u"Elemental damage a second"_s, std::round(elemental), rare && mostlyOne && elemental > physical);
        addNumber(own, u"aps"_s, u"Attacks a second"_s, item_.attacks(), false);
        addNumber(own, u"crit"_s, u"Critical hit chance"_s, item_.fact(u"Critical Hit Chance"_s), false);
    }
    if (armour) {
        addNumber(own, u"ar"_s, u"Armour"_s, item_.fact(u"Armour"_s), rare);
        addNumber(own, u"ev"_s, u"Evasion"_s, item_.fact(u"Evasion Rating"_s), rare);
        addNumber(own, u"es"_s, u"Energy Shield"_s, item_.fact(u"Energy Shield"_s), rare);
        addNumber(own, u"ward"_s, u"Runic Ward"_s, item_.fact(u"Runic Ward"_s), false);
        addNumber(own, u"block"_s, u"Block chance"_s, item_.fact(u"Block chance"_s), false);
    }
    addNumber(own, u"spirit"_s, u"Spirit"_s, item_.fact(u"Spirit"_s), rare && item_.fact(u"Spirit"_s) > 100);
    if (attack || armour || caster) addNumber(own, u"rune_sockets"_s, u"Rune sockets"_s, item_.sockets, normal && item_.sockets > 1);
    if (waystone) {
        addNumber(map, u"map_iir"_s, u"Item Rarity"_s, item_.fact(u"Item Rarity"_s), true);
        addNumber(map, u"map_packsize"_s, u"Pack Size"_s, item_.fact(u"Pack Size"_s), true);
        addNumber(map, u"map_rare_monsters"_s, u"Monster Rarity"_s, item_.fact(u"Monster Rarity"_s), true);
        addNumber(map, u"map_magic_monsters"_s, u"Monster Effectiveness"_s, item_.fact(u"Monster Effectiveness"_s), true);
        addNumber(map, u"map_bonus"_s, u"Waystone Drop Chance"_s, item_.fact(u"Waystone Drop Chance"_s), false);
        addNumber(map, u"map_revives"_s, u"Revives"_s, item_.fact(u"Revives Available"_s), false);
    }
    if (gem) {
        addNumber(misc, u"gem_level"_s, u"Gem level"_s, item_.fact(u"Level"_s), true);
        addNumber(misc, u"gem_sockets"_s, u"Gem sockets"_s, item_.sockets, item_.sockets > 2);
    }

    // Sums the trade site keeps, so "30 fire" also finds "30 cold".
    double resistance = 0, life = 0;
    for (const ItemMod& m : item_.mods) {
        if (m.kind == ItemMod::Rune) continue;
        if (matches(m.text, kElement)) resistance += m.value * elements(m.text);
        if (matches(m.text, kLife)) life += m.value;
    }
    const auto addTotal = [&](const QString& id, const QString& text, double value, bool on) {
        if (value <= 0) return;
        Row r;
        r.kind = Row::Total;
        r.ids = {u"pseudo."_s + id};
        r.text = text;
        r.value = value;
        r.number = true;
        r.on = on;
        rows_ << r;
    };
    if (rare) {
        addTotal(u"pseudo_total_elemental_resistance"_s, u"Elemental resistances added up"_s, resistance, resistance >= 20);
        addTotal(u"pseudo_total_life"_s, u"Life added up"_s, life, life >= 40);
    }

    for (const ItemMod& m : item_.mods) {
        static const QRegularExpression uses(u"^(\\d+) uses? remaining$"_s);
        if (const auto left = uses.match(m.text); left.hasMatch() && tablet) {
            addTotal(u"pseudo_number_of_uses_remaining"_s, u"Uses remaining"_s, left.captured(1).toDouble(), true);
            continue;
        }
        // The base already says what a Tablet adds.
        if (tablet && m.kind == ItemMod::Implicit) continue;
        Row r;
        r.text = m.text;
        r.ids = m.ids;
        r.value = r.least = m.value;
        r.number = m.number;
        r.inverted = m.inverted;
        r.note = m.kind == ItemMod::Implicit ? u"Implicit"_s : m.kind == ItemMod::Rune ? u"Rune"_s : m.kind == ItemMod::Enchant ? u"Enchant"_s : m.note;
        if (!r.note.isEmpty()) r.note[0] = r.note[0].toUpper();
        if (m.tier > 0) r.note += (r.note.isEmpty() ? u"Tier %1"_s : u", tier %1"_s).arg(m.tier);
        if (m.ids.isEmpty()) {
            r.note = u"Not searchable"_s;
        } else if (m.kind == ItemMod::Enchant) {
            r.on = !unique && m.text.startsWith("Allocates"_L1) && !rare;
        } else if (m.kind == ItemMod::Explicit) {
            const bool summed = matches(m.text, kElement) || matches(m.text, kLife) || (armour && matches(m.text, kDefence)) || (attack && matches(m.text, kDamage));
            if (rare) r.on = !summed && !matches(m.text, kDull) && (matches(m.text, kWanted) || (m.tier > 0 ? m.tier <= 2 : !item_.detailed));
            else r.on = jewel || tablet;
        }
        rows_ << r;
    }

    if (!currency && !gem) {
        addNumber(type, u"ilvl"_s, u"Item level"_s, item_.level, normal && !waystone && !tablet);
        addNumber(type, u"quality"_s, u"Quality"_s, item_.fact(u"Quality"_s), false);
        if (!unique) {
            Row r;
            r.kind = Row::Base;
            r.text = u"Only "_s + item_.base;
            // For the rest any base will do, because the totals already show how good it is.
            r.on = !rare;
            rows_ << r;
        }
    } else if (gem) {
        addNumber(type, u"quality"_s, u"Quality"_s, item_.fact(u"Quality"_s), item_.fact(u"Quality"_s) >= 20);
    }
    if (!currency) {
        Row r;
        r.kind = Row::Corrupted;
        r.text = item_.corrupted ? u"Corrupted"_s : u"Not corrupted"_s;
        r.on = true;
        rows_ << r;
    }
    const int n = ticked();
    needed_ = n >= 3 ? n - 1 : n;
    follow();

    QStringList about{item_.itemClass};
    if (item_.level) about << u"item level %1"_s.arg(item_.level);
    if (item_.stack > 1) about << u"stack of %1"_s.arg(item_.stack);
    if (item_.corrupted) about << u"corrupted"_s;
    if (item_.mirrored) about << u"mirrored"_s;
    if (item_.sanctified) about << u"sanctified"_s;
    shown_ = {{u"name"_s, item_.name.isEmpty() ? item_.base : item_.name},
              {u"base"_s, item_.name.isEmpty() || item_.rarity == "Magic"_L1 ? QString() : item_.base},
              {u"rarity"_s, item_.rarity},
              {u"about"_s, about.join(u", "_s)},
              {u"tiers"_s, item_.detailed || !rare},
              {u"currency"_s, currency},
              {u"problem"_s, item_.identified ? QString() : u"Identify it first. Its modifiers decide the price."_s}};
}

// Sets every minimum that was not typed by hand.
void PriceCheck::follow() {
    const double part = kCloseness[closeness_] / 100.0;
    for (Row& r : rows_) {
        if (!r.number || r.typed) continue;
        const bool whole = r.value == std::round(r.value);
        const bool exact = (whole && std::abs(r.value) <= 10) || r.ids.contains(u"ilvl"_s) || r.ids.contains(u"gem_level"_s) || r.ids.contains(u"rune_sockets"_s) || r.value < 0;
        r.least = exact ? r.value : whole ? std::floor(r.value * part + 1e-6) : std::floor(r.value * part * 100 + 1e-6) / 100;
    }
}

void PriceCheck::touch() {
    ++revision_;
    if (!result_.isEmpty() && !result_[u"stale"_s].toBool() && item_.rarity != "Currency"_L1) {
        result_[u"stale"_s] = true;
        emit resultChanged();
    }
    emit picksChanged();
}

int PriceCheck::ticked() const {
    return int(std::count_if(rows_.begin(), rows_.end(), [](const Row& r) { return r.kind == Row::Mod && r.on; }));
}

QVariantMap PriceCheck::row(int i) const {
    if (i < 0 || i >= rows_.size()) return {};
    const Row& r = rows_[i];
    return {{u"text"_s, r.text}, {u"note"_s, r.number && r.kind != Row::Mod ? u"yours %1"_s.arg(r.value) : r.note}, {u"on"_s, r.on}, {u"number"_s, r.number}, {u"least"_s, r.least}, {u"value"_s, r.value},
            {u"possible"_s, r.kind != Row::Mod || !r.ids.isEmpty()},
            {u"part"_s, r.kind == Row::Mod ? u"Modifiers"_s : r.kind == Row::Total || (r.kind == Row::Number && r.group != "type_filters"_L1) ? u"The whole item"_s : u"Kind of item"_s}};
}

void PriceCheck::toggle(int i) {
    if (i < 0 || i >= rows_.size() || (rows_[i].kind == Row::Mod && rows_[i].ids.isEmpty())) return;
    const bool all = needed() == ticked();
    rows_[i].on = !rows_[i].on;
    // While every modifier is needed, a new one is needed too.
    if (rows_[i].kind == Row::Mod && rows_[i].on && all) needed_ = ticked();
    needed_ = needed();
    touch();
}

void PriceCheck::setLeast(int i, double value) {
    if (i < 0 || i >= rows_.size() || !rows_[i].number) return;
    rows_[i].least = value;
    rows_[i].typed = true;
    touch();
}

void PriceCheck::nudge(int i, int by) {
    if (i < 0 || i >= rows_.size()) return;
    const Row& r = rows_[i];
    const bool whole = r.value == std::round(r.value);
    const double step = whole ? qMax(1.0, std::round(std::abs(r.value) * 0.05)) : 0.05;
    setLeast(i, std::round((r.least + by * step) * 100) / 100);
}

void PriceCheck::setNeeded(int n) {
    needed_ = n;
    needed_ = needed();
    touch();
}

void PriceCheck::setCloseness(int i) {
    closeness_ = qBound(0, i, int(std::size(kCloseness)) - 1);
    follow();
    touch();
}

void PriceCheck::setAutomatic(bool on) {
    if (on == automatic_) return;
    automatic_ = on;
    QSettings().setValue(u"price/automatic"_s, on);
    emit automaticChanged();
}

void PriceCheck::setOpen(bool on) {
    if (on == open_) return;
    open_ = on;
    if (on) fresh_ = false;
    emit openChanged();
}

bool PriceCheck::canLoosen() const {
    return closeness_ > 0 || ticked() > 0;
}

// Lower rolls first, then fewer modifiers; the totals always stay.
void PriceCheck::loosen() {
    if (busy() || !canLoosen()) return;
    if (closeness_ > 0) {
        closeness_ = 0;
        follow();
    } else if (needed() > 1) {
        needed_ = needed() - 1;
    } else {
        for (Row& r : rows_)
            if (r.kind == Row::Mod) r.on = false;
    }
    touch();
    search();
}

void PriceCheck::search() {
    if (empty() || busy() || !item_.identified) return resume_.stop();
    if (const int wait = TradeSearch::pause(); wait > 0) {
        trade_.say(u"The trade site limits how often anyone can search. Searching in %1 seconds."_s.arg(wait));
        return resume_.start();
    }
    resume_.stop();
    // Listings in other currency are compared in Exalted Orbs.
    if (!Prices::shared().live()) Prices::shared().update();
    trade_.find(tradeQuery());
}

QJsonObject PriceCheck::tradeQuery() const {
    const auto option = [](const QString& value) { return QJsonObject{{"option"_L1, value}}; };
    const bool unique = item_.rarity == "Unique"_L1;
    QHash<QString, QJsonObject> groups;
    QJsonArray mods, sums;
    bool sameBase = category_.isEmpty() || unique;
    for (const Row& r : rows_) {
        if (!r.on) continue;
        if (r.kind == Row::Base) sameBase = true;
        else if (r.kind == Row::Corrupted) groups[u"misc_filters"_s][u"corrupted"_s] = option(item_.corrupted ? u"true"_s : u"false"_s);
        else if (r.kind == Row::Number) groups[r.group][r.ids[0]] = QJsonObject{{"min"_L1, r.least}};
        else
            for (const QString& id : r.ids) {
                QJsonObject filter{{"id"_L1, id}, {"disabled"_L1, false}};
                // "25% reduced" can be stored as -25% increased, so "at least 25" is "at most -25".
                if (r.number) filter["value"_L1] = r.inverted ? QJsonObject{{"max"_L1, -r.least}} : QJsonObject{{"min"_L1, r.least}};
                (r.kind == Row::Total ? sums : mods) << filter;
            }
    }
    if (!category_.isEmpty() && !sameBase) groups[u"type_filters"_s][u"category"_s] = option(category_);
    if (item_.rarity != "Currency"_L1 && item_.rarity != "Gem"_L1)
        groups[u"type_filters"_s][u"rarity"_s] = option(unique ? u"unique"_s : item_.rarity == "Normal"_L1 ? u"normal"_s : u"nonunique"_s);
    // One listing for each seller, so nobody can fill the list with one price.
    groups[u"trade_filters"_s][u"collapse"_s] = option(u"true"_s);

    // The same text can have two IDs (local and global) and an item has only one of them.
    QJsonArray stats;
    if (!mods.isEmpty()) stats << QJsonObject{{"type"_L1, "count"_L1}, {"value"_L1, QJsonObject{{"min"_L1, needed()}}}, {"filters"_L1, mods}};
    if (!sums.isEmpty() || stats.isEmpty()) stats << QJsonObject{{"type"_L1, "and"_L1}, {"filters"_L1, sums}};
    QJsonObject filters;
    for (auto it = groups.begin(); it != groups.end(); ++it) filters[it.key()] = QJsonObject{{"filters"_L1, it.value()}};
    QJsonObject query{{"status"_L1, option(Options::sellingId())}, {"stats"_L1, stats}, {"filters"_L1, filters}};
    if (sameBase) query["type"_L1] = item_.base;
    if (unique) query["name"_L1] = item_.name;
    return {{"query"_L1, query}, {"sort"_L1, QJsonObject{{"price"_L1, "asc"_L1}}}};
}

void PriceCheck::showCurrency() {
    const double one = Prices::shared().of(item_.base);
    // "1 div" says nothing about a Divine Orb.
    const auto price = [&](double v) { return item_.base == "Divine Orb"_L1 ? amount(v) + u" ex"_s : worth(v); };
    if (one <= 0) {
        result_.clear();
    } else {
        result_ = {{u"headline"_s, price(one * item_.stack)},
                   {u"detail"_s, (item_.stack > 1 ? u"for your stack of %1. One is %2.\n"_s.arg(item_.stack).arg(price(one)) : u"for one.\n"_s) + u"Average from "_s + Prices::shared().note().section(u", "_s, 1) + u"."_s}};
    }
    emit resultChanged();
}

void PriceCheck::showListings(int total, const QString& id, const QJsonArray& answers) {
    listings_.clear();
    resultId_ = id;
    QList<double> values;
    for (const auto& a : answers) {
        const auto listing = a["listing"_L1].toObject(), item = a["item"_L1].toObject();
        const auto price = listing["price"_L1].toObject();
        const QString unit = price["currency"_L1].toString();
        if (unit.isEmpty()) continue;
        const double count = price["amount"_L1].toDouble(), value = count * Prices::shared().of(currencyName(unit));
        if (value > 0) values << value;
        QStringList mods;
        for (const char* group : {"enchantMods", "implicitMods", "runeMods", "fracturedMods", "explicitMods", "desecratedMods", "craftedMods"})
            for (const auto& m : item[QLatin1StringView(group)].toArray()) mods << plain(m.isObject() ? m["description"_L1].toString() : m.toString()).replace(u'\n', u' ');
        const QString name = item["name"_L1].toString(), base = item["typeLine"_L1].toString();
        QStringList about{base == item_.base && !name.isEmpty() ? name : base};
        if (const int level = item["ilvl"_L1].toInt(); level > 0) about << u"level %1"_s.arg(level);
        listings_ << QVariantMap{{u"price"_s, amount(count) + u' ' + shortName(unit)},
                                 {u"about"_s, about.join(u", "_s)},
                                 {u"age"_s, ago(QDateTime::fromString(listing["indexed"_L1].toString(), Qt::ISODate))},
                                 {u"mods"_s, mods}};
    }
    result_.clear();
    if (total == 0) {
        result_ = {{u"headline"_s, u"Nothing similar"_s}, {u"detail"_s, u"Nobody is selling a match right now. A looser search gives a rough idea."_s}, {u"none"_s, true}};
    } else if (!values.isEmpty()) {
        std::sort(values.begin(), values.end());
        const double low = values.first(), high = values.last(), middle = values[values.size() / 2];
        const QString found = total >= 10000 ? u"More than 10,000"_s : QLocale(QLocale::English).toString(total);
        QString detail = total == 1 ? u"One similar item is listed."_s
            : worth(low) == worth(high) ? u"%1 similar items are listed. The %2 cheapest all ask the same."_s.arg(found).arg(values.size())
                                        : u"%1 similar items are listed. The %2 cheapest ask %3 to %4."_s.arg(found).arg(values.size()).arg(worth(low), worth(high));
        QString warning;
        if (values.size() >= 4 && low < middle * 0.5) warning = u"The first prices are far below the rest. They may be mistakes or bait."_s;
        else if (total >= 1000) warning = u"So many match that this is only the low end. Tick more of what makes yours special."_s;
        else if (total < 4) warning = u"Few items match, so this is a weak guide."_s;
        result_ = {{u"headline"_s, u"About "_s + worth(middle)}, {u"detail"_s, detail}, {u"warning"_s, warning}};
    } else {
        result_ = {{u"headline"_s, u"No clear price"_s}, {u"detail"_s, u"Similar items are listed, but not for a currency with a known price."_s}};
    }
    emit resultChanged();
}
