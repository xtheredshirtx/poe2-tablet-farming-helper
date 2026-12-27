#include "clipboard_watch.h"

#define NOMINMAX
#include <windows.h>

ClipboardWatch::ClipboardWatch(QObject* parent) : QObject(parent) {
    connect(&timer_, &QTimer::timeout, this, &ClipboardWatch::look);
    timer_.start(60);
}

void ClipboardWatch::look() {
    const DWORD now = GetClipboardSequenceNumber();
    if (now == seen_) return;
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        seen_ = now;
        return;
    }
    if (!OpenClipboard(nullptr)) return;  // busy; the next look tries again
    QString text;
    if (const HANDLE data = GetClipboardData(CF_UNICODETEXT))
        if (const auto* chars = static_cast<const wchar_t*>(GlobalLock(data))) {
            const qsizetype most = static_cast<qsizetype>(GlobalSize(data) / sizeof(wchar_t));
            text = QString::fromWCharArray(chars, static_cast<qsizetype>(wcsnlen(chars, static_cast<std::size_t>(qMin<qsizetype>(most, 20000)))));
            GlobalUnlock(data);
        }
    CloseClipboard();
    seen_ = now;
    // Anything else the person copies is none of our business.
    if (text.trimmed().startsWith(QLatin1StringView("Item Class: "))) emit copied(text);
}
