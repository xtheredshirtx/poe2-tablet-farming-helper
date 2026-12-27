// The Atlas page: the three Masters, their options, and the four you plan to take.
#pragma once

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Atlas : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList masters READ masters CONSTANT)
    Q_PROPERTY(int master READ master WRITE setMaster NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)
    Q_PROPERTY(QStringList rules READ rules CONSTANT)
    // What the player is farming; -1 for none. It marks the options that suit it.
    Q_PROPERTY(QVariantList plans READ plans CONSTANT)
    Q_PROPERTY(int plan READ plan WRITE setPlan NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QStringList picks READ picks NOTIFY changed)

public:
    explicit Atlas(QObject* parent = nullptr);

    QVariantList masters() const { return masters_; }
    int master() const { return master_; }
    void setMaster(int m);
    QVariantMap current() const { return masters_[master_].toMap(); }
    QStringList rules() const { return rules_; }
    QVariantList plans() const { return plans_; }
    int plan() const { return plan_; }
    void setPlan(int p);
    int revision() const { return revision_; }
    QStringList picks() const { return picks_[master_]; }

    Q_INVOKABLE QVariantMap option(int i) const;
    Q_INVOKABLE void toggle(int i);
    Q_INVOKABLE void clear();

signals:
    void changed();

private:
    bool suits(const QString& option) const;
    void save();

    QVariantList masters_, plans_;
    QList<QVariantList> options_;
    QList<QStringList> picks_;
    QStringList rules_;
    int master_ = 0, plan_ = -1, revision_ = 0;
};
