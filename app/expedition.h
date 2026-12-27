// The Expedition page: which rumour to take, what to chain, and tablets to buy.
#pragma once

#include "trade.h"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Expedition : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantMap facts READ facts CONSTANT)
    // Best rank first.
    Q_PROPERTY(QVariantList rumours READ rumours CONSTANT)
    Q_PROPERTY(QVariantList setups READ setups CONSTANT)
    Q_PROPERTY(int revision READ revision NOTIFY picksChanged)
    // The rumours picked, best first.
    Q_PROPERTY(QVariantList picks READ picks NOTIFY picksChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY messageChanged)

public:
    explicit Expedition(QObject* parent = nullptr);

    QVariantMap facts() const { return facts_; }
    QVariantList rumours() const { return rumours_; }
    QVariantList setups() const { return setups_; }
    int revision() const { return revision_; }
    QVariantList picks() const;
    QString message() const { return trade_.message(); }
    bool busy() const { return trade_.busy(); }

    Q_INVOKABLE bool picked(int i) const { return picked_.contains(i); }
    // A Logbook shows three rumours, so a fourth pick is ignored.
    Q_INVOKABLE void toggle(int i);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void search(int setup) { trade_.run(tradeQuery(setup)); }

    QJsonObject tradeQuery(int setup) const;

signals:
    void picksChanged();
    void messageChanged();

private:
    QVariantMap facts_;
    QVariantList rumours_, setups_;
    QList<int> picked_;
    int revision_ = 0;
    TradeSearch trade_;
};
