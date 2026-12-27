#include "crafting.h"

#include "prices.h"
#include "trade.h"

#include <QDesktopServices>
#include <QLocale>
#include <QUrl>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// Greater and Perfect orbs cannot add modifiers below a level.
struct Orb {
    const char* name;
    int minimum;
};
constexpr Orb kOrbs[] = {{"Any orb", 0}, {"Greater Regal, Chaos or Exalted Orb", 35}, {"Perfect Regal, Chaos or Exalted Orb", 50},
                         {"Greater Transmutation or Augmentation", 44}, {"Perfect Transmutation or Augmentation", 70}};

// "Boots (DEX/INT)" becomes "Boots" and "Evasion, Energy Shield".
std::pair<QString, QString> readable(const QString& name) {
    const QString stats = name.section(u'(', 1).chopped(name.contains(u'(') ? 1 : 0);
    if (stats.isEmpty()) return {name, {}};
    if (stats == "BASE"_L1) return {name.section(u" ("_s, 0, 0), u"No defence type"_s};
    QStringList out;
    for (const QString& s : stats.split(u'/')) out << (s == "STR"_L1 ? u"Armour"_s : s == "DEX"_L1 ? u"Evasion"_s : s == "INT"_L1 ? u"Energy Shield"_s : s);
    return {name.section(u" ("_s, 0, 0), out.join(u", "_s)};
}

}  // namespace

Crafting::Crafting(QObject* parent) : QObject(parent), data_(builtIn(u"crafting.json"_s)) {
    about_ = u"%1 %2, saved %3. Weights are its estimates, not official."_s.arg(data_["source"_L1].toString(), data_["version"_L1].toString(), data_["date"_L1].toString());
    const auto classes = data_["classes"_L1].toArray();
    // Weapons and armour first, the way players look for them.
    const QStringList order{u"One-Handed Weapon"_s, u"Two-Handed Weapon"_s, u"Offhand"_s, u"Helmet"_s, u"Body Armour"_s, u"Gloves"_s, u"Boots"_s, u"Jewellery"_s, u"Jewel"_s, u"Flask"_s, u"Charm"_s, u"Relic"_s};
    for (const QString& category : order)
        for (int i = 0; i < classes.size(); ++i)
            if (classes[i]["category"_L1].toString() == category) {
                const auto [name, detail] = readable(classes[i]["name"_L1].toString());
                kinds_ << QVariantMap{{u"at"_s, i}, {u"category"_s, category}, {u"name"_s, detail.isEmpty() ? name : name + u", "_s + detail.toLower()},
                                      {u"short"_s, name}, {u"detail"_s, detail}};
            }
    if (kinds_.size() != classes.size()) qFatal("A crafting category is missing from the list");
    for (int i = 0; i < kinds_.size(); ++i)
        if (kinds_[i].toMap()[u"short"_s] == u"Bows"_s) kind_ = i;

    const auto guides = builtIn(u"guides.json"_s);
    for (const auto& value : guides["guides"_L1].toArray()) {
        const QString source = value["source"_L1].toString();
        auto guide = value.toObject().toVariantMap();
        guide[u"link"_s] = source.startsWith("https://"_L1) ? source : QString();
        guides_ << guide;
    }
    connect(&Prices::shared(), &Prices::changed, this, [this] {
        ++billRevision_;
        emit pricesChanged();
        emit billChanged();
    });
    rebuild();
}

bool Crafting::matches(std::initializer_list<QString> texts) const {
    return search_.isEmpty() || std::ranges::any_of(texts, [&](const QString& t) { return t.contains(search_, Qt::CaseInsensitive); });
}

QVariantList Crafting::orbs() const {
    QVariantList out;
    for (const auto& o : kOrbs) out << QVariantMap{{u"name"_s, QString::fromLatin1(o.name)}, {u"minimum"_s, o.minimum}};
    return out;
}

void Crafting::setKind(int k) {
    if (k == kind_ || k < 0 || k >= kinds_.size()) return;
    kind_ = k;
    source_.clear();
    rebuild();
}

void Crafting::setItemLevel(int level) {
    level = qBound(1, level, 100);
    if (level == itemLevel_) return;
    itemLevel_ = level;
    rebuild();
}

void Crafting::setOrb(int o) {
    if (o == orb_ || o < 0 || o >= static_cast<int>(std::size(kOrbs))) return;
    orb_ = o;
    rebuild();
}

void Crafting::setSource(const QString& s) {
    if (s == source_) return;
    source_ = s;
    rebuild();
}

void Crafting::setSearch(const QString& s) {
    if (s.trimmed() == search_) return;
    search_ = s.trimmed();
    rebuild();
}

void Crafting::rebuild() {
    const auto item = data_["classes"_L1][kinds_[kind_].toMap()[u"at"_s].toInt()].toObject();
    const auto groups = data_["groups"_L1].toObject();
    const int minimum = kOrbs[orb_].minimum;
    prefixes_.clear();
    suffixes_.clear();
    sources_ = {QString()};
    outOfReach_ = 0;

    for (const auto& entry : item["pool"_L1].toArray()) {
        const auto group = groups[QString::number(entry[0].toInt())].toObject();
        const QString side = group["side"_L1].toString();
        // Corrupted modifiers are enchantments; they are shown as a source of their own.
        const QString source = side == "corrupted"_L1 ? u"Corrupted"_s : group["source"_L1].toString();
        if (!sources_.contains(source)) sources_ << source;
        if (source != source_) continue;

        const auto tiers = group["tiers"_L1].toArray(), weights = entry[1].toArray();
        QVariantList rows;
        QString best, any;
        int total = 0;
        for (qsizetype i = tiers.size() - 1; i >= 0; --i) {
            const int weight = weights[i].toInt(), level = tiers[i][0].toInt();
            if (weight <= 0) continue;
            const QString text = tiers[i][2].toString();
            const bool high = level > itemLevel_, low = level < minimum;
            if (any.isEmpty()) any = text;
            if (!high && !low) {
                total += weight;
                if (best.isEmpty()) best = text;
            }
            rows << QVariantMap{{u"text"_s, text}, {u"level"_s, level}, {u"weight"_s, weight}, {u"can"_s, !high && !low},
                                {u"why"_s, high ? u"needs item level %1"_s.arg(level) : low ? u"blocked by this orb"_s : QString()}};
        }
        QStringList tags;
        for (const auto& t : group["tags"_L1].toArray()) tags << t.toString();
        if (rows.isEmpty() || !matches({any, tags.join(u' ')})) continue;
        if (best.isEmpty()) {
            ++outOfReach_;
            continue;
        }
        auto& out = side == "suffix"_L1 ? suffixes_ : prefixes_;
        out << QVariantMap{{u"id"_s, entry[0].toInt()}, {u"text"_s, best}, {u"tags"_s, tags.join(u", "_s)}, {u"weight"_s, total}, {u"tiers"_s, rows}};
    }
    // Only ordinary and socketed-rune pools have real weights; the rest are unknown.
    const bool weighed = source_.isEmpty() || !QStringList{u"Desecrated"_s, u"Genesis Tree"_s, u"Otherworldly"_s, u"Bloodmarked"_s, u"Corrupted"_s}.contains(source_);
    for (auto* side : {&prefixes_, &suffixes_}) {
        std::ranges::stable_sort(*side, std::ranges::greater{}, [](const QVariant& v) { return v.toMap()[u"weight"_s].toInt(); });
        const int most = side->isEmpty() ? 1 : side->first().toMap()[u"weight"_s].toInt();
        for (auto& v : *side) {
            auto row = v.toMap();
            row[u"share"_s] = weighed ? static_cast<double>(row[u"weight"_s].toInt()) / most : 0.0;
            v = row;
        }
    }

    bases_.clear();
    auto all = item["bases"_L1].toArray().toVariantList();
    std::ranges::stable_sort(all, std::ranges::greater{}, [](const QVariant& v) { return v.toMap()[u"level"_s].toInt(); });
    for (const auto& b : all) {
        const auto base = b.toMap();
        if (matches({base[u"name"_s].toString(), base[u"implicit"_s].toString(), base[u"facts"_s].toString()})) bases_ << base;
    }

    essences_.clear();
    const auto id = item["id"_L1];
    // Strongest first.
    for (const auto& [kind, title] : {std::pair{"Perfect", "Perfect essences"}, {"Corrupted", "Corrupted essences"}, {"Alloy", "Alloys"},
                                      {"Greater", "Greater essences"}, {"Normal", "Essences"}, {"Lesser", "Lesser essences"}})
        for (const auto& e : data_["essences"_L1].toArray()) {
            if (e["kind"_L1].toString() != QLatin1StringView(kind)) continue;
            for (const auto& g : e["gives"_L1].toArray())
                if (const QString text = g["text"_L1].toString(); g["classes"_L1].toArray().contains(id) && matches({e["name"_L1].toString(), text}))
                    essences_ << QVariantMap{{u"name"_s, e["name"_L1].toString()}, {u"kind"_s, QString::fromLatin1(title)}, {u"text"_s, text}, {u"side"_s, g["side"_L1].toString()}};
        }

    currency_.clear();
    for (const auto& c : data_["currency"_L1].toArray())
        if (const QString name = c["name"_L1].toString(), text = c["text"_L1].toString(), section = c["section"_L1].toString(); matches({name, text, section})) {
            QString limits;
            if (const int least = c["min"_L1].toInt()) limits = u"Adds modifiers of level %1 or higher"_s.arg(least);
            if (const int most = c["max"_L1].toInt()) limits = u"For items up to level %1"_s.arg(most);
            if (name.startsWith("Omen of Chaotic"_L1) || name == "Aldur's Saga"_L1) limits = u"Cannot be obtained in this league"_s;
            currency_ << QVariantMap{{u"name"_s, name}, {u"text"_s, text}, {u"section"_s, section == "Marking"_L1 ? u"Forgemarks and Bloodmarks"_s : section == "Desecrate"_L1 ? u"Desecration"_s : section}, {u"limits"_s, limits}};
        }
    emit changed();
}

QString Crafting::price(const QString& item) const { return Prices::text(Prices::shared().of(item)); }
QString Crafting::priceNote() const { return Prices::shared().note(); }
bool Crafting::pricesBusy() const { return Prices::shared().busy(); }
void Crafting::updatePrices() { Prices::shared().update(); }
void Crafting::needPrices() {
    if (!Prices::shared().live()) Prices::shared().update();
}

void Crafting::addToBill(const QString& item, int change) {
    const int n = qBound(0, bill_.value(item) + change, 999);
    if (n == 0) bill_.remove(item);
    else bill_[item] = n;
    ++billRevision_;
    emit billChanged();
}

void Crafting::clearBill() {
    bill_.clear();
    ++billRevision_;
    emit billChanged();
}

QVariantList Crafting::bill() const {
    QStringList names = bill_.keys();
    names.sort();
    QVariantList out;
    for (const QString& name : names) out << QVariantMap{{u"name"_s, name}, {u"count"_s, bill_[name]}, {u"price"_s, Prices::text(Prices::shared().of(name) * bill_[name])}};
    return out;
}

QString Crafting::billTotal() const {
    double sum = 0;
    int unknown = 0;
    for (auto it = bill_.begin(); it != bill_.end(); ++it) {
        const double each = Prices::shared().of(it.key());
        sum += each * it.value();
        unknown += each <= 0;
    }
    QString out = Prices::text(sum);
    if (const double divine = Prices::shared().of(u"Divine Orb"_s); divine > 0 && sum >= divine) out += u" (%1 div)"_s.arg(QLocale(QLocale::English).toString(sum / divine, 'f', 1));
    if (unknown) out += (out.isEmpty() ? u"%1 without a price"_s : u", plus %1 without a price"_s).arg(unknown);
    return out;
}

void Crafting::openGuide(int i) const {
    if (const QString link = guides_.value(i).toMap()[u"link"_s].toString(); !link.isEmpty()) QDesktopServices::openUrl(QUrl(link));
}
