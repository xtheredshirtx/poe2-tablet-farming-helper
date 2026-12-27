// The Crafting page: what an item can roll at its item level, its bases, what
// each essence gives it, currency with live prices, and guides.
#pragma once

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class Crafting : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList kinds READ kinds CONSTANT)
    Q_PROPERTY(int kind READ kind WRITE setKind NOTIFY changed)
    Q_PROPERTY(QString kindName READ kindName NOTIFY changed)
    Q_PROPERTY(int itemLevel READ itemLevel WRITE setItemLevel NOTIFY changed)
    Q_PROPERTY(QVariantList orbs READ orbs CONSTANT)
    Q_PROPERTY(int orb READ orb WRITE setOrb NOTIFY changed)
    Q_PROPERTY(QStringList sources READ sources NOTIFY changed)
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY changed)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY changed)
    Q_PROPERTY(QVariantList prefixes READ prefixes NOTIFY changed)
    Q_PROPERTY(QVariantList suffixes READ suffixes NOTIFY changed)
    Q_PROPERTY(int outOfReach READ outOfReach NOTIFY changed)
    Q_PROPERTY(QVariantList bases READ bases NOTIFY changed)
    Q_PROPERTY(QVariantList essences READ essences NOTIFY changed)
    Q_PROPERTY(QVariantList currency READ currency NOTIFY changed)
    Q_PROPERTY(int billRevision READ billRevision NOTIFY billChanged)
    Q_PROPERTY(QVariantList bill READ bill NOTIFY billChanged)
    Q_PROPERTY(QString billTotal READ billTotal NOTIFY billChanged)
    Q_PROPERTY(QString priceNote READ priceNote NOTIFY pricesChanged)
    Q_PROPERTY(bool pricesBusy READ pricesBusy NOTIFY pricesChanged)
    Q_PROPERTY(QVariantList guides READ guides CONSTANT)
    Q_PROPERTY(QString about READ about CONSTANT)

public:
    explicit Crafting(QObject* parent = nullptr);

    QVariantList kinds() const { return kinds_; }
    int kind() const { return kind_; }
    void setKind(int k);
    QString kindName() const { return kinds_.value(kind_).toMap()[QStringLiteral("name")].toString(); }
    int itemLevel() const { return itemLevel_; }
    void setItemLevel(int level);
    QVariantList orbs() const;
    int orb() const { return orb_; }
    void setOrb(int o);
    QStringList sources() const { return sources_; }
    QString source() const { return source_; }
    void setSource(const QString& s);
    QString search() const { return search_; }
    void setSearch(const QString& s);
    QVariantList prefixes() const { return prefixes_; }
    QVariantList suffixes() const { return suffixes_; }
    int outOfReach() const { return outOfReach_; }
    QVariantList bases() const { return bases_; }
    QVariantList essences() const { return essences_; }
    QVariantList currency() const { return currency_; }
    int billRevision() const { return billRevision_; }
    QVariantList bill() const;
    QString billTotal() const;
    QString priceNote() const;
    bool pricesBusy() const;
    QVariantList guides() const { return guides_; }
    QString about() const { return about_; }

    Q_INVOKABLE QString price(const QString& item) const;
    Q_INVOKABLE int inBill(const QString& item) const { return bill_.value(item); }
    Q_INVOKABLE void addToBill(const QString& item, int change);
    Q_INVOKABLE void clearBill();
    Q_INVOKABLE void updatePrices();
    // Fetches prices only when none were fetched since the app started.
    Q_INVOKABLE void needPrices();
    Q_INVOKABLE void openGuide(int i) const;

signals:
    void changed();
    void billChanged();
    void pricesChanged();

private:
    void rebuild();
    bool matches(std::initializer_list<QString> texts) const;

    QJsonObject data_;
    QVariantList kinds_, prefixes_, suffixes_, bases_, essences_, currency_, guides_;
    QStringList sources_;
    QString source_, search_, about_;
    QHash<QString, int> bill_;
    int kind_ = 0, itemLevel_ = 82, orb_ = 0, outOfReach_ = 0, billRevision_ = 0;
};
