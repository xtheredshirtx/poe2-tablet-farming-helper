// One search on the official trade site, sent only when the user asks for it.
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QVariantMap>

#include <functional>

class TradeSearch : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    static QString league();
    // A roll row has id, inverted and, unless it has no number, value.
    static QJsonObject filter(const QVariantMap& roll);
    // Items of `type` with at least `needed` of `filters`; `name` picks a unique.
    static QJsonObject query(const QString& type, const QJsonArray& filters, int needed, const QString& name = {});

    QString message() const { return message_; }
    bool busy() const { return busy_; }
    void say(const QString& text, bool busy = false);
    // Opens the result page in the browser when something was found.
    void run(const QJsonObject& query);
    // Reports the ten cheapest through found() instead.
    void find(const QJsonObject& query);
    // Drops the answer that is still on its way.
    void forget();
    // Seconds until the trade site takes another search; usually 0.
    static int pause();
    static void openResults(const QString& id);

signals:
    void changed();
    void found(int total, const QString& id, const QJsonArray& listings);

private:
    void send(const QJsonObject& query, std::function<void(int total, const QString& id, const QStringList& items)> done);
    // Says what is wrong with an answer; false when it is fine.
    bool refused(QNetworkReply* reply, const QJsonObject& body);

    QString message_;
    bool busy_ = false;
    QPointer<QNetworkReply> waiting_;
    QNetworkAccessManager net_;
};

// Reads a JSON file built into the app.
QJsonObject builtIn(const QString& name);
