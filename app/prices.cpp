#include "prices.h"

#include "trade.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QLocale>
#include <QNetworkReply>
#include <QTime>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

Prices& Prices::shared() {
    // The app owns it, so its network code stops before the app does.
    static auto* prices = [] {
        auto* p = new Prices;
        p->setParent(QCoreApplication::instance());
        return p;
    }();
    return *prices;
}

Prices::Prices()
    // poe2scout, 26 December 2026
    : all_{{u"Divine Orb"_s, 354.9}, {u"Omen of Whittling"_s, 1386.2}, {u"Simulacrum"_s, 3432}, {u"Orb of Annulment"_s, 129.8},
           {u"Chaos Orb"_s, 14.6}, {u"Exalted Orb"_s, 1}, {u"Regal Orb"_s, 1.03}},
      note_(u"Exalted Orbs, poe2scout, 26 December"_s) {}

QString Prices::text(double v) {
    if (v <= 0) return {};
    if (v < 0.95) return u"under 1 ex"_s;
    if (v < 2) return u"about 1 ex"_s;
    return QLocale(QLocale::English).toString(v, 'f', v < 100 ? 1 : 0) + u" ex"_s;
}

void Prices::update() {
    if (pending_ > 0) return;
    incoming_.clear();
    failed_ = false;
    for (const char* group : {"currency", "fragments", "ritual", "abyss", "essences", "delirium", "breach", "expedition",
                              "runes", "idol", "ultimatum", "vaultkeys", "incursion", "verisium", "vaal", "uncutgems", "lineagesupportgems"}) {
        QUrl url(u"https://api.poe2scout.com/poe2/Leagues/"_s + QString::fromLatin1(QUrl::toPercentEncoding(TradeSearch::league())) + u"/Currencies/ByCategory"_s);
        url.setQuery(QUrlQuery{{u"Category"_s, QString::fromLatin1(group)}, {u"ReferenceCurrency"_s, u"exalted"_s}, {u"PerPage"_s, u"250"_s}, {u"page"_s, u"1"_s}});
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::UserAgentHeader, "TabletFarmingHelper/2.1 (desktop app; user-initiated)");
        request.setTransferTimeout(20000);
        auto* reply = net_.get(request);
        ++pending_;
        connect(reply, &QNetworkReply::finished, this, [this, reply] {
            reply->deleteLater();
            const auto items = QJsonDocument::fromJson(reply->readAll()).object()["Items"_L1].toArray();
            if (reply->error() != QNetworkReply::NoError) failed_ = true;
            for (const auto& i : items)
                if (const double p = i["CurrentPrice"_L1].toDouble(); p > 0) incoming_[i["Text"_L1].toString()] = p;
            if (--pending_ > 0) return;
            QString problem;
            if (incoming_.value(u"Divine Orb"_s) > 0) {
                all_ = incoming_;
                all_.insert(u"Exalted Orb"_s, 1);
                live_ = true;
                note_ = u"Exalted Orbs, poe2scout, updated %1"_s.arg(QTime::currentTime().toString(u"HH:mm"_s));
                if (failed_) problem = u"Some prices could not be updated."_s;
            } else {
                problem = u"Prices could not be updated. Showing the last ones."_s;
            }
            emit changed();
            emit updated(problem);
        });
    }
    emit changed();
}
