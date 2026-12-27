// The price check that appears over the game. It never takes the keyboard from
// the game, and closes with Escape or a click anywhere else.
#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

class GamePopup : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool open READ open NOTIFY changed)
    // Stays when the person clicks in the game.
    Q_PROPERTY(bool pinned READ pinned WRITE setPinned NOTIFY changed)

public:
    explicit GamePopup(QObject* parent = nullptr);
    ~GamePopup() override;

    bool open() const { return open_; }
    bool pinned() const { return pinned_; }
    void setPinned(bool on);

    Q_INVOKABLE void attach(QWindow* window);
    // Shows it if the game is in front.
    Q_INVOKABLE bool offer();
    Q_INVOKABLE void close();
    void show();

    bool nativeEventFilter(const QByteArray& type, void* message, qintptr* result) override;

signals:
    void changed();

private:
    void watch();
    void place();

    QPointer<QWindow> window_;
    QTimer timer_;
    bool open_ = false, pinned_ = false, wasDown_ = false, escape_ = false;
};
