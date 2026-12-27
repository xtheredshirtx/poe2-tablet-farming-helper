// Reading Craft of Exile's data.json and english.json; shared by the tools here.
#pragma once

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

inline QJsonDocument load(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) qFatal("Cannot read %s", qPrintable(path));
    QByteArray text = f.readAll();
    text = text.mid(text.indexOf('=') + 1).trimmed();
    if (text.endsWith(';')) text.chop(1);
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(text, &error);
    if (doc.isNull()) qFatal("%s: %s", qPrintable(path), qPrintable(error.errorString()));
    return doc;
}

inline QJsonArray words;
inline QString word(const QJsonValue& label) { return label.isDouble() ? words[label.toInt()].toString() : label.toString(); }

// "[Critical|Critical Hit] Chance" becomes "Critical Hit Chance".
inline QString plain(QString text) {
    static const QRegularExpression link(u"\\[(?:[^\\[\\]|]*\\|)?([^\\[\\]|]*)\\]"_s), space(u"\\s+"_s);
    return text.replace(link, u"\\1"_s).replace(u"\\n"_s, u" "_s).replace(space, u" "_s).trimmed();
}

inline QString number(double v) { return QString::number(v, 'g', 6); }

inline QHash<int, QJsonObject> byId(const QJsonValue& entries) {
    QHash<int, QJsonObject> out;
    for (const auto& e : entries["entries"_L1].toArray()) out.insert(e["id"_L1].toInt(), e.toObject());
    return out;
}

// Craft of Exile's names for where a modifier comes from; 6 is ordinary.
inline const QHash<int, QString> sources{{6, {}}, {1000, u"Desecrated"_s}, {1002, u"Chronomancy"_s}, {1003, u"Soul"_s}, {1004, u"Berserking"_s},
    {1005, u"Marksman"_s}, {1006, u"Decay"_s}, {1007, u"Destruction"_s}, {1009, u"Genesis Tree"_s}, {1010, u"Otherworldly"_s}, {1011, u"Bloodmarked"_s}};
