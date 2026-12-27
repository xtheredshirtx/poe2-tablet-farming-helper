// Choices that apply to the whole app, kept between starts.
#pragma once

#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class Options : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QStringList leagues READ leagues CONSTANT)
    Q_PROPERTY(QString league READ league WRITE setLeague NOTIFY changed)
    // 0 instant buyout, 1 instant and in person, 2 in person with the seller online
    Q_PROPERTY(int selling READ selling WRITE setSelling NOTIFY changed)
    Q_PROPERTY(bool popup READ popup WRITE setPopup NOTIFY changed)
    // 0 beside the pointer, 1 left edge, 2 right edge of the game
    Q_PROPERTY(int popupSide READ popupSide WRITE setPopupSide NOTIFY changed)

public:
    explicit Options(QObject* parent = nullptr) : QObject(parent) {}

    static QStringList leagues();
    static QString league();
    static int selling();
    static QString sellingId();  // as the trade site names it
    static bool popup();
    static int popupSide();
    void setLeague(const QString& name);
    void setSelling(int s);
    void setPopup(bool on);
    void setPopupSide(int side);

signals:
    void changed();
};
