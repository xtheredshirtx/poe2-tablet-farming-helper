// The Gear page: build a trade search for any item type from the modifiers it
// can really have.
#pragma once

#include "trade.h"

#include <QHash>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Gear : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList kinds READ kinds CONSTANT)
    Q_PROPERTY(int kind READ kind WRITE setKind NOTIFY changed)
    Q_PROPERTY(QStringList searches READ searches CONSTANT)
    Q_PROPERTY(QString note READ note NOTIFY changed)
    Q_PROPERTY(QString find READ find WRITE setFind NOTIFY listChanged)
    // Rows of the modifiers that match `find`.
    Q_PROPERTY(QList<int> shown READ shown NOTIFY listChanged)
    // Read this in a binding that calls row() or total(), so it updates.
    Q_PROPERTY(int revision READ revision NOTIFY picksChanged)
    Q_PROPERTY(QList<int> picks READ picks NOTIFY picksChanged)
    Q_PROPERTY(int needed READ needed WRITE setNeeded NOTIFY picksChanged)
    Q_PROPERTY(QVariantList totals READ totals NOTIFY changed)
    Q_PROPERTY(double maxPrice READ maxPrice WRITE setMaxPrice NOTIFY picksChanged)
    Q_PROPERTY(bool inDivines READ inDivines WRITE setInDivines NOTIFY picksChanged)
    Q_PROPERTY(bool allowCorrupted READ allowCorrupted WRITE setAllowCorrupted NOTIFY picksChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY picksChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY messageChanged)

public:
    // Rare items have at most three prefixes and three suffixes.
    static constexpr int kMostPicksNeeded = 6;

    explicit Gear(QObject* parent = nullptr);

    QVariantList kinds() const { return kinds_; }
    int kind() const { return kind_; }
    void setKind(int k);
    QStringList searches() const;
    QString note() const { return note_; }
    QString find() const { return find_; }
    void setFind(const QString& text);
    QList<int> shown() const { return shown_; }
    int revision() const { return revision_; }
    QList<int> picks() const { return picks_; }
    int needed() const { return qBound(1, needed_, qMax(1, static_cast<int>(qMin<qsizetype>(picks_.size(), kMostPicksNeeded)))); }
    void setNeeded(int n);
    QVariantList totals() const;
    double maxPrice() const { return maxPrice_; }
    void setMaxPrice(double p);
    bool inDivines() const { return inDivines_; }
    void setInDivines(bool on);
    bool allowCorrupted() const { return allowCorrupted_; }
    void setAllowCorrupted(bool on);
    bool empty() const { return picks_.isEmpty() && totalValues_.isEmpty(); }
    QString message() const { return trade_.message(); }
    bool busy() const { return trade_.busy(); }

    Q_INVOKABLE QVariantMap row(int i) const;
    Q_INVOKABLE void toggle(int i);
    Q_INVOKABLE void setRoll(int i, double value);
    Q_INVOKABLE double total(const QString& id) const { return totalValues_.value(id); }
    Q_INVOKABLE void setTotal(const QString& id, double value);
    Q_INVOKABLE void useSearch(int i);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void search() { trade_.run(tradeQuery()); }

    QJsonObject tradeQuery() const;

signals:
    void changed();
    void listChanged();
    void picksChanged();
    void messageChanged();

private:
    void refind();
    void touch();
    int rowOf(const QString& stat) const;

    QVariantList kinds_, searches_;
    QList<QList<QVariantMap>> rows_;
    QStringList categories_;
    QString note_, find_;
    QList<int> shown_, picks_;
    QHash<int, double> rolls_;
    QHash<QString, double> totalValues_;
    int kind_ = 0, needed_ = 1, revision_ = 0;
    double maxPrice_ = 0;
    bool inDivines_ = false, allowCorrupted_ = false;
    TradeSearch trade_;
};
