// The Tablets page: every roll each tablet can have, and a trade search built
// from the ones picked.
#pragma once

#include "trade.h"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Tablets : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList list READ list CONSTANT)
    Q_PROPERTY(int index READ index WRITE setIndex NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)
    Q_PROPERTY(int rowCount READ rowCount NOTIFY changed)
    // Read this in a binding that calls row(), so it updates.
    Q_PROPERTY(int revision READ revision NOTIFY rowsChanged)
    Q_PROPERTY(int picked READ picked NOTIFY rowsChanged)
    Q_PROPERTY(int needed READ needed WRITE setNeeded NOTIFY rowsChanged)
    // Ready-made searches for one way of farming: name, about, rolls, any, mine.
    Q_PROPERTY(QVariantList goals READ goals NOTIFY goalsChanged)
    Q_PROPERTY(int goal READ goal NOTIFY rowsChanged)
    // Look at every kind of tablet; possible while only shared rolls are picked.
    Q_PROPERTY(bool anyTablet READ anyTablet WRITE setAnyTablet NOTIFY rowsChanged)
    Q_PROPERTY(bool canBeAny READ canBeAny NOTIFY rowsChanged)
    // 0 does not matter, 1 not corrupted, 2 corrupted
    Q_PROPERTY(int corrupted READ corrupted WRITE setCorrupted NOTIFY rowsChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY messageChanged)

public:
    explicit Tablets(QObject* parent = nullptr);

    QVariantList list() const { return tablets_; }
    int index() const { return index_; }
    void setIndex(int i);
    QVariantMap current() const { return tablets_[index_].toMap(); }
    int rowCount() const { return static_cast<int>(rows().size()); }
    int revision() const { return revision_; }
    int picked() const;
    int needed() const { return qMin(neededs_.value(index_, 2), qMax(1, picked())); }
    void setNeeded(int n);
    QString message() const { return trade_.message(); }
    bool busy() const { return trade_.busy(); }

    Q_INVOKABLE QVariantMap row(int i) const { return rows().value(i); }
    Q_INVOKABLE void toggle(int i);
    Q_INVOKABLE void setRoll(int i, int value);
    Q_INVOKABLE void pickSuggested();
    Q_INVOKABLE void clear();
    Q_INVOKABLE void search() { trade_.run(tradeQuery()); }
    Q_INVOKABLE void searchUnique(int i) { trade_.run(uniqueQuery(i)); }

    QJsonObject tradeQuery() const;
    QJsonObject uniqueQuery(int i) const;

    QVariantList goals() const;
    int goal() const { return goals_.value(index_, -1); }
    bool anyTablet() const { return anyTablet_ && canBeAny(); }
    void setAnyTablet(bool on);
    bool canBeAny() const;
    int corrupted() const { return corrupted_; }
    void setCorrupted(int c);
    Q_INVOKABLE void useGoal(int i);
    // Keeps the picked rolls under a name, or replaces that one.
    Q_INVOKABLE void saveGoal(const QString& name);
    Q_INVOKABLE void removeGoal(int i);

signals:
    void goalsChanged();
    void changed();
    void rowsChanged();
    void messageChanged();

private:
    const QList<QVariantMap>& rows() const { return rows_[index_]; }
    void touch(int goal = -1);
    QList<QJsonObject> goalsHere() const;

    QVariantList tablets_;
    QList<QList<QVariantMap>> rows_;
    int index_ = 0, revision_ = 0, corrupted_ = 0;
    bool anyTablet_ = false;
    QList<int> goals_, neededs_;  // one for each tablet
    QJsonArray readyGoals_, mine_;
    TradeSearch trade_;
};
