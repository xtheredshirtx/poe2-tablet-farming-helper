#include "expedition.h"

#include <algorithm>

using namespace Qt::StringLiterals;

Expedition::Expedition(QObject* parent) : QObject(parent) {
    connect(&trade_, &TradeSearch::changed, this, &Expedition::messageChanged);
    const auto data = builtIn(u"expedition.json"_s);
    facts_ = data.toVariantMap();
    rumours_ = data["rumours"_L1].toArray().toVariantList();
    std::ranges::stable_sort(rumours_, {}, [](const QVariant& r) { return u"SABCD"_s.indexOf(r.toMap()[u"rank"_s].toString()); });

    // Rolls are shown in the words of the tablet, which come from the tablet data.
    const auto tablets = builtIn(u"tablets.json"_s);
    for (const auto& s : data["setups"_L1].toArray()) {
        const QString tablet = s["tablet"_L1].toString();
        QStringList rolls;
        for (const auto& id : s["ids"_L1].toArray())
            for (const auto& pool : {tablets["type_suffixes"_L1][tablet].toArray(), tablets["shared_prefixes"_L1].toArray(), tablets["shared_suffixes"_L1].toArray()})
                for (const auto& m : pool)
                    if (m["stat_id"_L1] == id) rolls << m["text"_L1].toString().replace(u'#', m["roll"_L1].toString());
        if (rolls.size() != s["ids"_L1].toArray().size()) qFatal("A roll is missing for %s", qPrintable(s["goal"_L1].toString()));
        auto setup = s.toObject().toVariantMap();
        setup[u"rolls"_s] = rolls;
        setups_ << setup;
    }
}

QVariantList Expedition::picks() const {
    auto order = picked_;
    std::ranges::sort(order);
    QVariantList out;
    for (int i : order) out << rumours_[i];
    return out;
}

void Expedition::toggle(int i) {
    if (i < 0 || i >= rumours_.size()) return;
    if (!picked_.removeOne(i)) {
        if (picked_.size() == 3) return;
        picked_ << i;
    }
    ++revision_;
    emit picksChanged();
}

void Expedition::clear() {
    picked_.clear();
    ++revision_;
    emit picksChanged();
}

QJsonObject Expedition::tradeQuery(int setup) const {
    const auto s = setups_.value(setup).toMap();
    QJsonArray filters;
    for (const auto& id : s[u"ids"_s].toList()) filters << TradeSearch::filter({{u"id"_s, id}});
    return TradeSearch::query(s[u"tablet"_s].toString(), filters, 2);
}
