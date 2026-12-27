#include "farms.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>

using namespace Qt::StringLiterals;

Farms::Farms(QObject* parent) : QObject(parent) {
    const auto data = builtIn(u"farms.json"_s);
    const auto tablets = builtIn(u"tablets.json"_s);
    connect(&trade_, &TradeSearch::changed, this, &Farms::messageChanged);
    footnote_ = u"Conquerors of Wraeclast. "_s + data["checked"_L1].toString();
    estimates_ = data["estimates"_L1].toString();

    const auto shared = [&](const QString& key) { return tablets[key].toArray(); };
    for (const auto& value : data["farms"_L1].toArray()) {
        auto farm = value.toObject();
        // Roll ranges always come from the game data, never from farms.json.
        QJsonArray pools[] = {tablets["type_suffixes"_L1][farm["tablet"_L1].toString()].toArray(),
                              shared(u"shared_prefixes"_s), shared(u"shared_suffixes"_s)};
        QVariantList rolls;
        for (const auto& r : farm["rolls"_L1].toArray()) {
            const QString id = u"explicit.stat_"_s + r[0].toString();
            QJsonObject row;
            for (const auto& pool : pools)
                for (const auto& m : pool)
                    if (row.isEmpty() && m["stat_id"_L1].toString() == id) row = m.toObject();
            const auto ends = row["roll"_L1].toString().split(u'-');
            if (row.isEmpty() || ends.size() != 2) qFatal("No roll range for %s", qPrintable(id));
            const int low = ends[0].toInt(), high = ends[1].toInt();
            rolls << QVariantMap{{u"id"_s, id}, {u"label"_s, r[1].toString()}, {u"text"_s, row["text"_L1].toString()},
                                 {u"low"_s, low}, {u"high"_s, high}, {u"value"_s, qBound(low, r[2].toInt(), high)},
                                 {u"unit"_s, row["text"_L1].toString().contains(u"#%"_s) ? u"%"_s : QString()},
                                 {u"inverted"_s, row["trade_value_inverted"_L1].toBool()}};
        }
        auto map = farm.toVariantMap();
        map[u"rolls"_s] = rolls;
        farms_ << map;
    }
}

void Farms::setIndex(int i) {
    if (i == index_ || i < 0 || i >= farms_.size()) return;
    index_ = i;
    trade_.say({});
    emit changed();
    emit rollsChanged();
}

QVariantList Farms::rolls() const { return current()[u"rolls"_s].toList(); }

void Farms::setNeeded(int n) {
    n = qBound(1, n, 4);
    if (n == needed_) return;
    needed_ = n;
    emit rollsChanged();
}

void Farms::setRoll(int row, int value) {
    auto farm = current();
    auto rolls = farm[u"rolls"_s].toList();
    if (row < 0 || row >= rolls.size()) return;
    auto r = rolls[row].toMap();
    r[u"value"_s] = qBound(r[u"low"_s].toInt(), value, r[u"high"_s].toInt());
    rolls[row] = r;
    farm[u"rolls"_s] = rolls;
    farms_[index_] = farm;
    emit rollsChanged();
}

void Farms::copyChecklist() {
    QString out = current()[u"tablet"_s].toString() + u", at least %1 of:\n"_s.arg(needed_);
    for (const auto& v : rolls()) {
        const auto r = v.toMap();
        out += u"- "_s + r[u"text"_s].toString().replace(u'#', u"%1-%2"_s.arg(r[u"value"_s].toInt()).arg(r[u"high"_s].toInt())) + u'\n';
    }
    QGuiApplication::clipboard()->setText(out);
    trade_.say(u"Checklist copied."_s);
}

QJsonObject Farms::tradeQuery() const {
    QJsonArray filters;
    for (const auto& roll : rolls()) filters << TradeSearch::filter(roll.toMap());
    return TradeSearch::query(current()[u"tablet"_s].toString(), filters, needed_);
}
