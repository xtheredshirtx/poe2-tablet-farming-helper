// Writes app/data/trade_stats.json: every modifier text the trade site knows with
// its IDs, and every base type. The Price check page reads copied items with it.
//   make_stat_data <trade2_stats.json> <trade2_items.json> <trade_stats.json>
#include <QCoreApplication>
#include <QMap>

#include "source_files.h"

int main(int argc, char* argv[]) {
    const QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() != 4) qFatal("make_stat_data <trade2_stats.json> <trade2_items.json> <trade_stats.json>");

    // "(Local)", "(Jewel)" and so on are notes of the trade site, never part of an item.
    static const QRegularExpression note(u" \\((?:Local|Global|Jewel|Charm|Flask|Gold Piles)\\)$"_s);
    QMap<QString, QJsonArray> stats;
    for (const auto& group : load(args[1])["result"_L1].toArray()) {
        if (group["id"_L1] == "pseudo"_L1 || group["id"_L1] == "sanctum"_L1) continue;
        for (const auto& s : group["entries"_L1].toArray()) {
            const QJsonObject stat = s.toObject();
            const QString text = stat["text"_L1].toString().remove(note);
            if (stat.contains("option"_L1)) {
                for (const auto& o : stat["option"_L1]["options"_L1].toArray())
                    stats[QString(text).replace(u'#', o["text"_L1].toString())] << QString(stat["id"_L1].toString() + u'|' + o["id"_L1].toVariant().toString());
            } else {
                stats[text] << stat["id"_L1];
            }
        }
    }
    QStringList bases;
    for (const auto& group : load(args[2])["result"_L1].toArray())
        for (const auto& i : group["entries"_L1].toArray()) bases << i["type"_L1].toString();
    bases.sort();
    bases.removeDuplicates();

    QJsonObject all;
    for (auto it = stats.begin(); it != stats.end(); ++it) all[it.key()] = it.value();
    QFile f(args[3]);
    if (!f.open(QIODevice::WriteOnly)) qFatal("Cannot write %s", qPrintable(args[3]));
    f.write(QJsonDocument(QJsonObject{{"stats"_L1, all}, {"bases"_L1, QJsonArray::fromStringList(bases)}}).toJson(QJsonDocument::Compact));
    std::printf("%d texts, %d bases\n", int(all.size()), int(bases.size()));
}
