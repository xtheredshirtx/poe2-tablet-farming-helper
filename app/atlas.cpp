#include "atlas.h"

#include "trade.h"

#include <QSettings>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

constexpr int kPicks = 4;
struct Look {
    const char* master;
    double glow[3];
    const char* accent;
};
// In glyph order; see MASTER in stone.frag.
constexpr Look kLooks[] = {{"Doryani's Science", {1.0, 0.22, 0.3}, "#ff93a0"}, {"Hilda's Hunting", {0.35, 0.9, 0.35}, "#9fe0a0"}, {"Jado's Spycraft", {1.0, 0.66, 0.2}, "#f0c67c"}};

}  // namespace

Atlas::Atlas(QObject* parent) : QObject(parent) {
    const auto data = builtIn(u"atlas.json"_s);
    for (const auto& r : data["rules"_L1].toArray()) rules_ << r.toString();
    plans_ = data["plans"_L1].toArray().toVariantList();
    const QSettings settings;
    for (const auto& look : kLooks) {
        const QString name = QString::fromLatin1(look.master);
        QVariantMap master{{u"name"_s, name}, {u"short"_s, name.section(u'\'', 0, 0)}, {u"accent"_s, QString::fromLatin1(look.accent)}, {u"glow"_s, QVariantList{look.glow[0], look.glow[1], look.glow[2]}}};
        for (const auto& u : data["unlocks"_L1].toArray())
            if (u["master"_L1].toString() == name) {
                master[u"first"_s] = u["first"_L1].toString();
                master[u"then"_s] = u["then"_L1].toString();
            }
        QVariantList options;
        QStringList names;
        for (const auto& n : data["nodes"_L1].toArray())
            if (n["master"_L1].toString() == name) {
                options << n.toObject().toVariantMap();
                names << n["name"_L1].toString();
            }
        if (options.size() != 12 || !master.contains(u"first"_s)) qFatal("Incomplete data for %s", look.master);
        std::ranges::stable_sort(options, {}, [](const QVariant& o) { return o.toMap()[u"row"_s].toInt(); });
        // A saved option may have been removed by a patch.
        QStringList picks = settings.value(u"atlas/"_s + master[u"short"_s].toString()).toStringList();
        picks.removeIf([&](const QString& p) { return !names.contains(p); });
        masters_ << master;
        options_ << options;
        picks_ << picks.mid(0, kPicks);
    }
    master_ = qBound(0, settings.value(u"atlas/master"_s, 0).toInt(), 2);
}

bool Atlas::suits(const QString& option) const { return plan_ >= 0 && plans_[plan_].toMap()[u"focus"_s].toString().contains(option); }

QVariantMap Atlas::option(int i) const {
    auto out = options_[master_].value(i).toMap();
    const QString name = out[u"name"_s].toString();
    out[u"picked"_s] = picks().contains(name);
    out[u"full"_s] = picks().size() >= kPicks;
    out[u"suits"_s] = !name.isEmpty() && suits(name);
    return out;
}

void Atlas::save() {
    QSettings settings;
    settings.setValue(u"atlas/master"_s, master_);
    settings.setValue(u"atlas/"_s + current()[u"short"_s].toString(), picks());
    ++revision_;
    emit changed();
}

void Atlas::setMaster(int m) {
    if (m == master_ || m < 0 || m >= masters_.size()) return;
    master_ = m;
    save();
}

void Atlas::setPlan(int p) {
    plan_ = p == plan_ || p >= plans_.size() ? -1 : qMax(-1, p);
    // Go to a Master with a suggestion, unless this one has some.
    const auto fits = [&](int m) { return std::ranges::any_of(options_[m], [&](const QVariant& o) { return suits(o.toMap()[u"name"_s].toString()); }); };
    if (plan_ >= 0 && !fits(master_))
        for (int m = 0; m < options_.size(); ++m)
            if (fits(m)) {
                master_ = m;
                break;
            }
    save();
}

void Atlas::toggle(int i) {
    const QString name = options_[master_].value(i).toMap()[u"name"_s].toString();
    auto& picks = picks_[master_];
    if (name.isEmpty()) return;
    if (!picks.removeOne(name)) {
        if (picks.size() >= kPicks) return;
        picks << name;
    }
    save();
}

void Atlas::clear() {
    picks_[master_].clear();
    save();
}
