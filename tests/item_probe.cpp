// Development only: compares readItem with real listings saved from the trade site.
//   item_probe <folder of fetch answers> [items.json: a list of copied texts] [folder for searches]
//   item_probe --clipboard   prints every item that is copied within 15 seconds
// The searches ask for each listing itself, so the trade site must find it again.
#include "item.h"
#include "price_check.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>

#include <cstdio>

using namespace Qt::StringLiterals;

int main(int argc, char* argv[]) {
    if (argc == 2 && QByteArrayView(argv[1]) == "--clipboard") {
        QGuiApplication app(argc, argv);
        PriceCheck price;
        QObject::connect(&price, &PriceCheck::itemChanged, &app, [&] {
            std::printf("copied: %s\n", qPrintable(price.item()[u"name"_s].toString()));
            std::fflush(stdout);
        });
        QTimer::singleShot(15000, &app, [&] { app.quit(); });
        return app.exec();
    }
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    app.setProperty("testing", true);
    PriceCheck price;
    price.setCloseness(2);
    const auto args = app.arguments();
    static const QRegularExpression link(u"\\[(?:[^\\[\\]|]*\\|)?([^\\[\\]|]*)\\]"_s);
    const auto open = [](const QString& path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()) : QJsonDocument();
    };
    int right = 0, wrong = 0;
    const QDir dir(args.value(1));
    for (const QString& file : dir.entryList({u"*.json"_s}))
        for (const auto& r : open(dir.filePath(file)).object()["result"_L1].toArray()) {
            const auto item = r["item"_L1].toObject();
            const auto clean = [&](QString t) { return t.replace(link, u"\\1"_s); };
            QString copy, kind;
            for (const auto& p : item["properties"_L1].toArray()) {
                const auto values = p["values"_L1].toArray();
                if (kind.isEmpty() && values.isEmpty()) kind = clean(p["name"_L1].toString());
                QStringList all;
                for (const auto& v : values) all << v[0].toString();
                if (!all.isEmpty()) copy += clean(p["name"_L1].toString()) + u": "_s + all.join(u", "_s) + u'\n';
            }
            static const QHash<QString, QString> plurals{{u"Body Armour"_s, u"Body Armours"_s}, {u"Boots"_s, u"Boots"_s}, {u"Gloves"_s, u"Gloves"_s}, {u"Tablet"_s, u"Tablet"_s}, {u"Focus"_s, u"Foci"_s}, {u"Staff"_s, u"Staves"_s}, {u"Quarterstaff"_s, u"Quarterstaves"_s}};
            copy = u"Item Class: %1\nRarity: %2\n%3\n%4\n--------\n"_s.arg(plurals.value(kind, kind + u's'), item["rarity"_L1].toString(), item["name"_L1].toString(), item["typeLine"_L1].toString()) + copy;
            if (const auto sockets = item["sockets"_L1].toArray(); !sockets.isEmpty()) copy += u"--------\nSockets: "_s + QString(u"S "_s).repeated(sockets.size()) + u'\n';
            copy += u"--------\nItem Level: %1\n"_s.arg(item["ilvl"_L1].toInt());
            for (const auto& [group, tag] : {std::pair{"implicitMods", " (implicit)"}, {"explicitMods", ""}, {"runeMods", " (rune)"}, {"enchantMods", " (enchant)"},
                                             {"fracturedMods", " (fractured)"}, {"desecratedMods", " (desecrated)"}, {"craftedMods", " (crafted)"}})
                for (const auto& m : item[QLatin1StringView(group)].toArray()) {
                    QStringList lines = m["description"_L1].toString().replace(link, u"\\1"_s).split(u'\n');
                    for (QString& l : lines) l += QLatin1StringView(tag);
                    copy += u"--------\n"_s + (m["mods"_L1][0]["tier"_L1].isString() ? u"{ Modifier (Tier: 1) }\n"_s : u"{ Modifier }\n"_s) + lines.join(u'\n') + u'\n';
                    const Item one = readItem(u"Item Class: Bows\nRarity: Rare\nA B\nRider Bow\n--------\nItem Level: 80\n--------\n{ Modifier }\n"_s + lines.join(u'\n'));
                    const QString id = m["hash"_L1].toString().sliced(5).section(u'.', 1);
                    const bool ok = one.mods.size() == 1 && !one.mods[0].ids.filter(id).isEmpty();
                    ++(ok ? right : wrong);
                    if (!ok) std::printf("%s: %s -> %s\n    found %s\n", qPrintable(file), qPrintable(lines.join(u" / "_s)), qPrintable(id), one.mods.isEmpty() ? "nothing" : qPrintable(one.mods[0].ids.join(u' ')));
                }
            if (item["corrupted"_L1].toBool()) copy += u"--------\nCorrupted\n"_s;
            if (args.size() > 3 && price.readText(copy)) {
                static int n = 0;
                price.setNeeded(99);
                QFile f(args[3] + u"/%1-%2.json"_s.arg(QFileInfo(file).baseName()).arg(n++));
                if (f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(QJsonObject{{"wanted"_L1, r["id"_L1]}, {"copy"_L1, copy}, {"query"_L1, price.tradeQuery()}}).toJson());
            }
        }
    std::printf("%d right, %d wrong\n", right, wrong);
    for (const auto& t : open(args.value(2)).array()) {
        const Item i = readItem(t.toString());
        std::printf("\n%s | %s | %s | %s | level %d stack %d sockets %d%s%s | pdps %.0f edps %.0f\n", qPrintable(i.itemClass), qPrintable(i.rarity), qPrintable(i.name), qPrintable(i.base), i.level, i.stack, i.sockets, i.corrupted ? " corrupted" : "", i.identified ? "" : " unidentified", i.physicalDps(), i.elementalDps());
        for (const auto& m : i.mods) std::printf("  [%d %s T%d] %s = %g%s %s\n", m.kind, qPrintable(m.note), m.tier, qPrintable(m.text), m.value, m.inverted ? " inverted" : "", m.ids.isEmpty() ? "NO MATCH" : qPrintable(m.ids.join(u' ')));
    }
}
