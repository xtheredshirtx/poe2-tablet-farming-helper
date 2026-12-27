// Reads the text the game puts on the clipboard with Ctrl+C or Ctrl+Alt+C, and
// finds the trade site's ID for every modifier.
#pragma once

#include <QHash>
#include <QList>
#include <QStringList>

struct ItemMod {
    enum Kind { Explicit, Implicit, Rune, Enchant };
    QString text;  // as the player sees it, without ranges and tags
    Kind kind = Explicit;
    QString note;  // "fractured", "desecrated" or "crafted"
    int tier = 0;  // 1 is best, 0 is not known
    QStringList ids;  // empty when the trade site does not know the text
    bool number = false, inverted = false;
    double value = 0;  // the average of "Adds # to #"
    bool rolled = false;  // the item text gave a range, so it can differ between items
};

struct Item {
    QString itemClass, rarity, name, base;
    int level = 0, stack = 1, sockets = 0;
    bool corrupted = false, mirrored = false, sanctified = false, identified = true;
    bool detailed = false;  // copied with tiers and ranges
    QHash<QString, QString> facts;  // "Armour" is "174"
    QList<ItemMod> mods;

    bool valid() const { return !itemClass.isEmpty() && !base.isEmpty(); }
    double fact(const QString& name) const;  // the first number, 0 when missing
    double attacks() const { return fact(QStringLiteral("Attacks per Second")); }
    double physicalDps() const;
    double elementalDps() const;
};

Item readItem(const QString& text);
