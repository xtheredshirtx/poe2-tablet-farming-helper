// The Waystones page: which modifiers pay, which ones your build should skip,
// and what a set of up to eight adds up to.
#pragma once

#include <QObject>
#include <QSet>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Waystones : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QStringList goals READ goals CONSTANT)
    Q_PROPERTY(int goal READ goal WRITE setGoal NOTIFY changed)
    Q_PROPERTY(QStringList tiers READ tiers CONSTANT)
    Q_PROPERTY(int tier READ tier WRITE setTier NOTIFY changed)
    Q_PROPERTY(QVariantList dangers READ dangers NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(int rowCount READ rowCount NOTIFY changed)
    Q_PROPERTY(QVariantMap total READ total NOTIFY changed)
    Q_PROPERTY(QStringList notes READ notes CONSTANT)

public:
    explicit Waystones(QObject* parent = nullptr);

    QStringList goals() const;
    int goal() const { return goal_; }
    void setGoal(int g);
    QStringList tiers() const;
    int tier() const { return tier_; }
    void setTier(int t);
    QVariantList dangers() const;
    int revision() const { return revision_; }
    int rowCount() const { return static_cast<int>(rows_.size()); }
    QVariantMap total() const;
    QStringList notes() const { return notes_; }

    Q_INVOKABLE QVariantMap row(int i) const { return rows_.value(i); }
    Q_INVOKABLE void toggleDanger(const QString& tag);
    Q_INVOKABLE void toggle(int i);
    Q_INVOKABLE void clear();

signals:
    void changed();

private:
    struct Rewards {
        int waystones = 0, pack = 0, rarity = 0, rares = 0, effectiveness = 0;
    };
    struct Modifier {
        QString name, slot, danger;
        // For each Waystone tier group; empty text means it cannot roll there.
        QString harm[3];
        Rewards gives[3];
    };
    void rebuild();

    QList<Modifier> modifiers_;
    QList<QVariantMap> rows_;
    QSet<QString> avoided_, picked_;
    QStringList notes_;
    int goal_ = 0, tier_ = 2, revision_ = 0;
};
