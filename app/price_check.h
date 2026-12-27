// The Price check page: reads an item copied in the game and compares it with
// what similar items are listed for.
#pragma once

#include "clipboard_watch.h"
#include "item.h"
#include "trade.h"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class PriceCheck : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // name, base, rarity, about, detailed, and `problem` when it cannot be searched.
    Q_PROPERTY(QVariantMap item READ item NOTIFY itemChanged)
    // The items checked since the start, newest first: name, rarity, headline.
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)
    Q_PROPERTY(int at READ at NOTIFY recentChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY itemChanged)
    Q_PROPERTY(int rows READ rows NOTIFY itemChanged)
    // Read this in a binding that calls row(), so it updates.
    Q_PROPERTY(int revision READ revision NOTIFY picksChanged)
    Q_PROPERTY(int ticked READ ticked NOTIFY picksChanged)
    Q_PROPERTY(int needed READ needed WRITE setNeeded NOTIFY picksChanged)
    Q_PROPERTY(bool canLoosen READ canLoosen NOTIFY picksChanged)
    Q_PROPERTY(int closeness READ closeness WRITE setCloseness NOTIFY picksChanged)
    Q_PROPERTY(bool automatic READ automatic WRITE setAutomatic NOTIFY automaticChanged)
    // Set by the page while it is showing.
    Q_PROPERTY(bool open READ open WRITE setOpen NOTIFY openChanged)
    // An item was copied while another page was showing.
    Q_PROPERTY(bool fresh READ fresh NOTIFY openChanged)
    // headline, detail, warning, stale
    Q_PROPERTY(QVariantMap result READ result NOTIFY resultChanged)
    Q_PROPERTY(QVariantList listings READ listings NOTIFY resultChanged)
    Q_PROPERTY(bool hasPage READ hasPage NOTIFY resultChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY messageChanged)

public:
    static constexpr int kMostRecent = 20;
    static constexpr int kCloseness[] = {80, 90, 100};

    explicit PriceCheck(QObject* parent = nullptr);

    QVariantMap item() const { return shown_; }
    QVariantList recent() const;
    int at() const { return at_; }
    bool empty() const { return !item_.valid(); }
    int rows() const { return static_cast<int>(rows_.size()); }
    int revision() const { return revision_; }
    int ticked() const;
    int needed() const { return qBound(1, needed_, qMax(1, ticked())); }
    void setNeeded(int n);
    bool canLoosen() const;
    int closeness() const { return closeness_; }
    void setCloseness(int i);
    bool automatic() const { return automatic_; }
    void setAutomatic(bool on);
    bool open() const { return open_; }
    void setOpen(bool on);
    bool fresh() const { return fresh_; }
    QVariantMap result() const { return result_; }
    QVariantList listings() const { return listings_; }
    bool hasPage() const { return !resultId_.isEmpty(); }
    QString message() const { return trade_.message(); }
    bool busy() const { return trade_.busy(); }

    Q_INVOKABLE QVariantMap row(int i) const;
    Q_INVOKABLE void toggle(int i);
    Q_INVOKABLE void setLeast(int i, double value);
    // One sensible step up or down, for the buttons of the popup.
    Q_INVOKABLE void nudge(int i, int by);
    Q_INVOKABLE void search();
    // One step looser, then searches again.
    Q_INVOKABLE void loosen();
    Q_INVOKABLE void goTo(int i);
    // Called with every copied item, also when it is the same one again.
    void copied(const QString& text);
    Q_INVOKABLE void openPage() { TradeSearch::openResults(resultId_); }
    // False when the text is not an item.
    Q_INVOKABLE bool readText(const QString& text);

    QJsonObject tradeQuery() const;
    void showListings(int total, const QString& id, const QJsonArray& answers);

signals:
    // Another item was copied; the popup offers itself then.
    void arrived();
    void recentChanged();
    void itemChanged();
    void picksChanged();
    void automaticChanged();
    void openChanged();
    void resultChanged();
    void messageChanged();

private:
    struct Row {
        enum Kind { Total, Number, Mod, Base, Corrupted };
        Kind kind = Mod;
        QString text, note;
        QStringList ids;  // trade stats; the filter name for a Number
        QString group;  // filter group of a Number
        double value = 0, least = 0;
        bool number = false, inverted = false, on = false, typed = false;
    };

    void build();
    void addNumber(const QString& group, const QString& id, const QString& text, double value, bool on);
    void follow();
    void touch();
    void showCurrency();
    void restore(int i);

    // Everything about one item, so going back to it finds it as it was.
    struct Check {
        Item item;
        QString text, category, resultId;
        QVariantMap shown, result;
        QVariantList listings;
        QList<Row> rows;
        int needed = 1;
    };
    Check now() const { return {item_, text_, category_, resultId_, shown_, result_, listings_, rows_, needed_}; }

    Item item_;
    QString text_, category_, resultId_;
    QVariantMap shown_, result_;
    QVariantList listings_;
    QList<Row> rows_;
    int needed_ = 1, closeness_ = 1, revision_ = 0;
    QList<Check> seen_;
    int at_ = 0;
    ClipboardWatch* clipboard_ = nullptr;
    QTimer resume_;
    bool automatic_ = false, open_ = false, fresh_ = false;
    TradeSearch trade_;
};
