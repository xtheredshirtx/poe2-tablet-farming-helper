// The Dashboard: which farm is chosen, the rolls wanted, and the trade search.
#pragma once

#include "trade.h"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Farms : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList list READ list CONSTANT)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)
    Q_PROPERTY(QVariantList rolls READ rolls NOTIFY rollsChanged)
    Q_PROPERTY(int needed READ needed WRITE setNeeded NOTIFY rollsChanged)
    Q_PROPERTY(QString footnote READ footnote CONSTANT)
    Q_PROPERTY(QString estimates READ estimates CONSTANT)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY messageChanged)

public:
    explicit Farms(QObject* parent = nullptr);

    QVariantList list() const { return farms_; }
    int index() const { return index_; }
    void setIndex(int i);
    QVariantMap current() const { return farms_.at(index_).toMap(); }
    QVariantList rolls() const;
    int needed() const { return needed_; }
    void setNeeded(int n);
    QString footnote() const { return footnote_; }
    QString estimates() const { return estimates_; }
    QString message() const { return trade_.message(); }
    bool busy() const { return trade_.busy(); }

    Q_INVOKABLE void setRoll(int row, int value);
    Q_INVOKABLE void copyChecklist();
    // Sends one search to the official trade site and opens the result.
    Q_INVOKABLE void searchTrade() { trade_.run(tradeQuery()); }

    QJsonObject tradeQuery() const;

signals:
    void changed();
    void rollsChanged();
    void messageChanged();

private:
    QVariantList farms_;
    QString footnote_, estimates_;
    int index_ = 0;
    int needed_ = 2;
    TradeSearch trade_;
};
