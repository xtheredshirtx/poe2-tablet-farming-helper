#include "options.h"

#include "prices.h"

#include <QSettings>

using namespace Qt::StringLiterals;

QStringList Options::leagues() { return {u"Conquerors of Wraeclast"_s, u"HC Conquerors of Wraeclast"_s, u"Standard"_s, u"Hardcore"_s}; }

QString Options::league() {
    const QString name = QSettings().value(u"options/league"_s).toString();
    return leagues().contains(name) ? name : leagues().first();
}

int Options::selling() { return qBound(0, QSettings().value(u"options/selling"_s).toInt(), 2); }
QString Options::sellingId() { return QStringList{u"securable"_s, u"available"_s, u"online"_s}[selling()]; }
bool Options::popup() { return QSettings().value(u"options/popup"_s, true).toBool(); }
int Options::popupSide() { return qBound(0, QSettings().value(u"options/popupSide"_s).toInt(), 2); }

void Options::setLeague(const QString& name) {
    if (name == league() || !leagues().contains(name)) return;
    QSettings().setValue(u"options/league"_s, name);
    Prices::shared().update();  // every league has its own
    emit changed();
}

void Options::setSelling(int s) {
    QSettings().setValue(u"options/selling"_s, s);
    emit changed();
}

void Options::setPopup(bool on) {
    QSettings().setValue(u"options/popup"_s, on);
    emit changed();
}

void Options::setPopupSide(int side) {
    QSettings().setValue(u"options/popupSide"_s, side);
    emit changed();
}
