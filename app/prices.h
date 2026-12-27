// Currency prices from poe2scout, shared by every page. Updated only on request.
#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>

class Prices : public QObject {
    Q_OBJECT
public:
    static Prices& shared();

    // Exalted Orbs; 0 when unknown.
    double of(const QString& item) const { return all_.value(item, 0); }
    const QHash<QString, double>& all() const { return all_; }
    // For example "355 ex"; empty when unknown.
    static QString text(double exalted);
    QString note() const { return note_; }
    bool busy() const { return pending_ > 0; }
    bool live() const { return live_; }
    void update();

signals:
    void changed();
    // `problem` is empty when every price arrived.
    void updated(const QString& problem);

private:
    Prices();

    QHash<QString, double> all_, incoming_;
    QString note_;
    int pending_ = 0;
    bool failed_ = false, live_ = false;
    QNetworkAccessManager net_;
};
