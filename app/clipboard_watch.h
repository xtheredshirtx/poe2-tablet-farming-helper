// Tells when the game puts an item on the clipboard.
//
// Windows lets one program at a time use the clipboard, and clipboard histories
// often hold it for a moment. Qt gives up then and the item is lost, so this
// watches the clipboard's own counter and keeps trying until it could read.
#pragma once

#include <QObject>
#include <QTimer>

class ClipboardWatch : public QObject {
    Q_OBJECT
public:
    explicit ClipboardWatch(QObject* parent = nullptr);

signals:
    void copied(const QString& text);

private:
    void look();

    QTimer timer_;
    unsigned long seen_ = 0;
};
