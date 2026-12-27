#include "trade.h"

#include "options.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QFile>
#include <QJsonDocument>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace {

QUrl tradeUrl(const QString& path) { return QUrl(u"https://www.pathofexile.com/"_s + path); }
QDateTime pausedUntil;  // shared by every page, because the site limits the PC

QNetworkRequest ask(const QUrl& url) {
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, "TabletFarmingHelper/2.1 (unofficial open-source helper; user-initiated searches only)");
    request.setTransferTimeout(45000);  // broad searches can take 20 seconds
    return request;
}

QString league() { return QString::fromLatin1(QUrl::toPercentEncoding(TradeSearch::league())); }

// The site answers with its limits, "5:10:60,15:60:300", and what was used of each.
// Stopping one short keeps the person from being locked out for minutes.
void mindLimits(const QNetworkReply* reply) {
    const auto limits = reply->rawHeader("X-Rate-Limit-Ip").split(','), used = reply->rawHeader("X-Rate-Limit-Ip-State").split(',');
    for (qsizetype i = 0; i < qMin(limits.size(), used.size()); ++i) {
        const auto limit = limits[i].split(':'), now = used[i].split(':');
        if (limit.size() < 2 || limit[0].toInt() < 2 || now[0].toInt() < limit[0].toInt() - 1) continue;
        pausedUntil = qMax(pausedUntil, QDateTime::currentDateTime().addSecs(limit[1].toInt()));
    }
}

}  // namespace

QJsonObject builtIn(const QString& name) {
    QFile f(u":/data/"_s + name);
    if (!f.open(QIODevice::ReadOnly)) qFatal("Missing built-in file: %s", qPrintable(name));
    return QJsonDocument::fromJson(f.readAll()).object();
}

QString TradeSearch::league() { return Options::league(); }

QJsonObject TradeSearch::filter(const QVariantMap& roll) {
    QJsonObject out{{"id"_L1, roll[u"id"_s].toString()}, {"disabled"_L1, false}};
    if (roll.contains(u"value"_s)) {
        // The site stores "25% reduced" as -25% increased, so "at least 25" is "at most -25".
        const int n = roll[u"value"_s].toInt();
        out["value"_L1] = roll[u"inverted"_s].toBool() ? QJsonObject{{"max"_L1, -n}} : QJsonObject{{"min"_L1, n}};
    }
    return out;
}

QJsonObject TradeSearch::query(const QString& type, const QJsonArray& filters, int needed, const QString& name) {
    QJsonObject stats{{"type"_L1, "count"_L1}, {"value"_L1, QJsonObject{{"min"_L1, needed}}}, {"filters"_L1, filters}};
    if (filters.isEmpty()) stats = {{"type"_L1, "and"_L1}, {"filters"_L1, filters}};
    QJsonObject query{{"status"_L1, QJsonObject{{"option"_L1, Options::sellingId()}}}, {"type"_L1, type}, {"stats"_L1, QJsonArray{stats}}};
    if (!name.isEmpty()) query["name"_L1] = name;
    return {{"query"_L1, query}, {"sort"_L1, QJsonObject{{"price"_L1, "asc"_L1}}}};
}

void TradeSearch::say(const QString& text, bool busy) {
    message_ = text;
    busy_ = busy;
    emit changed();
}

bool TradeSearch::refused(QNetworkReply* reply, const QJsonObject& body) {
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 429) {
        const int seconds = qMax(60, reply->rawHeader("Retry-After").toInt());
        pausedUntil = QDateTime::currentDateTime().addSecs(seconds);
        say(u"The trade site asked for a pause. Try again in %1 seconds."_s.arg(seconds));
        return true;
    }
    if (const QString why = body["error"_L1]["message"_L1].toString(); !why.isEmpty()) {
        say(u"The trade site refused the search: %1"_s.arg(why));
        return true;
    }
    if (reply->error() == QNetworkReply::NoError) return false;
    say(u"The trade site did not answer. Check your connection and try again."_s);
    return true;
}

void TradeSearch::send(const QJsonObject& query, std::function<void(int, const QString&, const QStringList&)> done) {
    if (busy_) return;
    if (const int wait = pause(); wait > 0)
        return say(u"The trade site limits how often anyone can search. Try again in %1 seconds."_s.arg(wait));
    auto request = ask(tradeUrl(u"api/trade2/search/poe2/"_s + ::league()));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    say(u"Searching..."_s, true);
    auto* reply = net_.post(request, QJsonDocument(query).toJson(QJsonDocument::Compact));
    waiting_ = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, done] {
        reply->deleteLater();
        mindLimits(reply);
        if (reply != waiting_) return;
        const auto body = QJsonDocument::fromJson(reply->readAll()).object();
        if (refused(reply, body)) return;
        done(body["total"_L1].toInt(), body["id"_L1].toString(), body["result"_L1].toVariant().toStringList());
    });
}

void TradeSearch::run(const QJsonObject& query) {
    send(query, [this](int total, const QString& id, const QStringList&) {
        if (total == 0) return say(u"Nothing listed. Lower a roll, or ask for fewer matches."_s);
        say(total >= 10000 ? u"More than 10,000 found. Opened in your browser."_s : u"%L1 found. Opened in your browser."_s.arg(total));
        openResults(id);
    });
}

void TradeSearch::find(const QJsonObject& query) {
    send(query, [this](int total, const QString& id, const QStringList& items) {
        if (items.isEmpty()) {
            say({});
            emit found(0, id, {});
            return;
        }
        auto* reply = net_.get(ask(tradeUrl(u"api/trade2/fetch/%1?query=%2&realm=poe2"_s.arg(items.first(qMin<qsizetype>(10, items.size())).join(u','), id))));
        waiting_ = reply;
        connect(reply, &QNetworkReply::finished, this, [this, reply, total, id] {
            reply->deleteLater();
            mindLimits(reply);
            if (reply != waiting_) return;
            const auto body = QJsonDocument::fromJson(reply->readAll()).object();
            if (refused(reply, body)) return;
            say({});
            emit found(total, id, body["result"_L1].toArray());
        });
    });
}

int TradeSearch::pause() { return pausedUntil.isValid() ? static_cast<int>(qMax<qint64>(0, (QDateTime::currentDateTime().msecsTo(pausedUntil) + 999) / 1000)) : 0; }

void TradeSearch::forget() {
    waiting_.clear();
    say({});
}

void TradeSearch::openResults(const QString& id) {
    if (!id.isEmpty()) QDesktopServices::openUrl(tradeUrl(u"trade2/search/poe2/"_s + ::league() + u'/' + id));
}
