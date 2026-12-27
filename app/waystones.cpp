#include "waystones.h"

#include "trade.h"

#include <QHash>
#include <QRegularExpression>
#include <QSettings>

#include <algorithm>
#include <tuple>

using namespace Qt::StringLiterals;

namespace {

constexpr int kMostOfOneKind = 4;  // prefixes or suffixes, so eight in all
constexpr std::pair<const char*, const char*> kDangers[] = {
    {"max_resist_penalty", "Lower maximum resistances"}, {"player_curse", "Curses on you"}, {"recovery_penalty", "Slower life recovery"},
    {"cooldown_penalty", "Slower cooldowns"}, {"flask_pressure", "Fewer flask charges"}, {"ground_effect", "Dangerous ground"},
    {"monster_crit", "Monster critical hits"}, {"monster_damage", "More monster damage"}, {"elemental_penetration", "Resistance penetration"},
    {"extra_fire_damage", "Extra fire damage"}, {"extra_cold_damage", "Extra cold damage"}, {"extra_lightning_damage", "Extra lightning damage"},
    {"extra_chaos_damage", "Extra chaos damage"}, {"ailment_damage", "Bleeding and poison"}, {"monster_pressure", "Stun and armour break"},
    {"monster_speed", "Faster monsters"}, {"monster_aoe", "Larger monster attacks"}, {"monster_tankiness", "Tougher monsters"},
    {"monster_resists_or_curse_mitigation", "Resistant monsters"}, {"build_damage_mitigation", "Weaker crits and stuns"}};
constexpr const char* kPages[] = {"low", "mid", "top"};

}  // namespace

Waystones::Waystones(QObject* parent) : QObject(parent) {
    const auto data = builtIn(u"waystones.json"_s);
    static const QRegularExpression reward(u"^(\\d+)% more (Waystones found|Pack size|Rarity of Items|Magic and Rare)"_s), effective(u"^Monsters have (\\d+)% more Effectiveness"_s);
    static const QRegularExpression negative(u"\\(-(\\d+)--(\\d+)\\)%"_s);
    for (const auto& value : data["base_mods"_L1].toArray()) {
        if (value["status"_L1].toString() != "active"_L1) continue;
        Modifier mod{value["name"_L1].toString(), value["slot"_L1].toString(), value["danger_tags"_L1][0].toString(), {}, {}};
        for (const auto& t : value["tiers"_L1].toArray()) {
            // "default" on its own means the modifier rolls at every tier.
            const bool everywhere = t["spawn"_L1].toArray() == QJsonArray{"default"_L1};
            Rewards gives;
            QStringList harm;
            for (const QString& line : t["text"_L1].toString().split(u" | "_s)) {
                if (const auto m = reward.match(line); m.hasMatch()) {
                    const int n = m.captured(1).toInt();
                    (m.captured(2)[0] == u'W' ? gives.waystones : m.captured(2)[0] == u'P' ? gives.pack : m.captured(2)[0] == u'R' ? gives.rarity : gives.rares) = n;
                } else if (const auto e = effective.match(line); e.hasMatch()) {
                    gives.effectiveness = e.captured(1).toInt();
                } else if (!line.startsWith("Rare Monsters have"_L1)) {
                    harm << QString(line).replace(negative, u"-(\\2-\\1)%"_s);
                }
            }
            for (int i = 0; i < 3; ++i) {
                if (!everywhere && t["tier"_L1].toString() != QLatin1StringView(kPages[i])) continue;
                mod.harm[i] = harm.join(u'\n');
                mod.gives[i] = gives;
            }
        }
        modifiers_ << mod;
    }
    for (const auto& n : data["official_patch_guardrails"_L1].toArray())
        if (n.toString().startsWith("1."_L1)) notes_ << n.toString().section(u": "_s, 1);

    const QSettings settings;
    goal_ = qBound(0, settings.value(u"waystones/goal"_s, 0).toInt(), 2);
    tier_ = qBound(0, settings.value(u"waystones/tier"_s, 2).toInt(), 2);
    if (settings.contains(u"waystones/avoid"_s)) {
        for (const auto& tag : settings.value(u"waystones/avoid"_s).toStringList()) avoided_ << tag;
    } else {
        // The careful list from the research, until the user changes it.
        for (const auto& tag : data["goals"_L1][0]["avoid_danger_tags"_L1].toArray()) avoided_ << tag.toString();
    }
    rebuild();
}

QStringList Waystones::goals() const { return {u"Waystones"_s, u"Loot"_s, u"Bosses"_s}; }
QStringList Waystones::tiers() const { return {u"Tier 1-5"_s, u"6-10"_s, u"11-16"_s}; }

QVariantList Waystones::dangers() const {
    QVariantList out;
    for (const auto& [tag, label] : kDangers) {
        const QString key = QString::fromLatin1(tag);
        if (std::ranges::any_of(modifiers_, [&](const auto& m) { return m.danger == key; }))
            out << QVariantMap{{u"tag"_s, key}, {u"label"_s, QString::fromLatin1(label)}, {u"avoid"_s, avoided_.contains(key)}};
    }
    return out;
}

void Waystones::setGoal(int g) {
    goal_ = qBound(0, g, 2);
    QSettings().setValue(u"waystones/goal"_s, goal_);
    rebuild();
}

void Waystones::setTier(int t) {
    tier_ = qBound(0, t, 2);
    QSettings().setValue(u"waystones/tier"_s, tier_);
    for (const auto& m : modifiers_)
        if (m.harm[tier_].isEmpty()) picked_.remove(m.name);
    rebuild();
}

void Waystones::toggleDanger(const QString& tag) {
    if (!avoided_.remove(tag)) avoided_ << tag;
    QSettings().setValue(u"waystones/avoid"_s, QStringList(avoided_.begin(), avoided_.end()));
    rebuild();
}

void Waystones::toggle(int i) {
    const auto entry = row(i);
    const QString name = entry[u"name"_s].toString();
    if (name.isEmpty() || (entry[u"full"_s].toBool() && !picked_.contains(name))) return;
    if (!picked_.remove(name)) picked_ << name;
    rebuild();
}

void Waystones::clear() {
    picked_.clear();
    rebuild();
}

void Waystones::rebuild() {
    QList<const Modifier*> order;
    for (const auto& m : modifiers_)
        if (!m.harm[tier_].isEmpty()) order << &m;
    // Reward order follows the researched goals: what the goal wants first, biggest first.
    const auto key = [&](const Modifier* m) {
        const auto& r = m->gives[tier_];
        const bool skip = avoided_.contains(m->danger);
        switch (goal_) {
            case 1: return std::tuple(skip, -r.pack, -r.rarity, -r.rares, -r.waystones);
            case 2: return std::tuple(skip, -r.waystones, -r.rares, -r.rarity, -r.pack);
            default: return std::tuple(skip, -r.waystones, -r.pack, -r.rares, -r.rarity);
        }
    };
    std::ranges::stable_sort(order, {}, key);
    QHash<QString, int> used;
    for (const auto& m : modifiers_) used[m.slot] += picked_.contains(m.name);
    rows_.clear();
    for (const auto* m : order) {
        const auto& r = m->gives[tier_];
        QStringList gives{u"+%1% Waystones"_s.arg(r.waystones)};
        if (r.pack) gives << u"+%1% pack size"_s.arg(r.pack);
        if (r.rarity) gives << u"+%1% item rarity"_s.arg(r.rarity);
        if (r.rares) gives << u"+%1% magic and rare monsters"_s.arg(r.rares);
        if (r.effectiveness) gives << u"+%1% monster effectiveness"_s.arg(r.effectiveness);
        rows_ << QVariantMap{{u"name"_s, m->name}, {u"slot"_s, m->slot}, {u"skip"_s, avoided_.contains(m->danger)}, {u"picked"_s, picked_.contains(m->name)},
                             {u"full"_s, used[m->slot] >= kMostOfOneKind},
                             {u"harm"_s, m->harm[tier_]}, {u"gives"_s, gives.join(u", "_s)}};
    }
    ++revision_;
    emit changed();
}

QVariantMap Waystones::total() const {
    Rewards sum;
    int risky = 0;
    for (const auto& m : modifiers_) {
        if (!picked_.contains(m.name)) continue;
        const auto& r = m.gives[tier_];
        sum.waystones += r.waystones;
        sum.pack += r.pack;
        sum.rarity += r.rarity;
        sum.rares += r.rares;
        sum.effectiveness += r.effectiveness;
        risky += avoided_.contains(m.danger);
    }
    const int count = static_cast<int>(picked_.size());
    return {{u"count"_s, count}, {u"risky"_s, risky}, {u"tablets"_s, count >= 6 ? 3 : count >= 3 ? 2 : 1},
            {u"lines"_s, QVariantList{QVariantList{u"Waystones found"_s, sum.waystones}, QVariantList{u"Pack size"_s, sum.pack}, QVariantList{u"Item rarity"_s, sum.rarity},
                                      QVariantList{u"Magic and rare monsters"_s, sum.rares}, QVariantList{u"Monster effectiveness"_s, sum.effectiveness}}}};
}
