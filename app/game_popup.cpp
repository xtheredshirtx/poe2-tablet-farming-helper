#include "game_popup.h"

#include "options.h"

#include <QCursor>
#include <QGuiApplication>
#include <QScreen>

#define NOMINMAX
#include <windows.h>

namespace {

constexpr int kEscape = 0x7F01;

bool isGame(HWND window) {
    wchar_t title[64] = {}, kind[64] = {};
    GetWindowTextW(window, title, 64);
    GetClassNameW(window, kind, 64);
    // A browser tab about the game has a similar title, but not this class.
    return wcscmp(kind, L"POEWindowClass") == 0 || wcscmp(title, L"Path of Exile 2") == 0;
}

}  // namespace

GamePopup::GamePopup(QObject* parent) : QObject(parent) {
    connect(&timer_, &QTimer::timeout, this, &GamePopup::watch);
    qApp->installNativeEventFilter(this);
}

GamePopup::~GamePopup() {
    if (escape_) UnregisterHotKey(nullptr, kEscape);
    if (qApp) qApp->removeNativeEventFilter(this);
}

void GamePopup::attach(QWindow* window) {
    window_ = window;
    // Without this, showing a window makes it the active one, even if it takes no focus.
    window->setProperty("_q_showWithoutActivating", true);
}

bool GamePopup::offer() {
    if (!Options::popup() || !isGame(GetForegroundWindow())) return false;
    show();
    return true;
}

void GamePopup::show() {
    if (!window_) return;
    if (!open_ || !pinned_) place();
    if (open_) return;
    open_ = true;
    window_->show();
    // While it is open, Escape closes it instead of opening the game's menu.
    if (!qApp->property("testing").toBool()) escape_ = RegisterHotKey(nullptr, kEscape, MOD_NOREPEAT, VK_ESCAPE);
    wasDown_ = true;  // a button that is already down does not count as a click
    timer_.start(30);
    emit changed();
}

void GamePopup::place() {
    const QPoint at = QCursor::pos();
    const QScreen* screen = QGuiApplication::screenAt(at);
    if (!screen) screen = QGuiApplication::primaryScreen();
    QRect room = screen->availableGeometry();
    // In a window, "the edge" is the edge of the game.
    RECT game;
    if (const HWND front = GetForegroundWindow(); isGame(front) && GetWindowRect(front, &game)) {
        const double scale = screen->devicePixelRatio();
        const QPoint origin = screen->geometry().topLeft();
        // Qt keeps a screen's corner in real pixels and scales what is inside it.
        const QRect inside(origin + QPoint(int((game.left - origin.x()) / scale), int((game.top - origin.y()) / scale)), QSize(int((game.right - game.left) / scale), int((game.bottom - game.top) / scale)));
        if (const QRect both = room.intersected(inside); both.width() > window_->width() + 40 && both.height() > 400) room = both;
    }
    window_->setHeight(qMin(720, room.height() - 24));
    const int w = window_->width(), h = window_->height(), gap = 36;
    int x = 0;
    switch (Options::popupSide()) {
        case 1: x = room.left() + 12; break;
        case 2: x = room.right() - w - 12; break;
        // Beside the pointer, on the side with more room, so the item stays in view.
        default: x = at.x() > room.center().x() ? at.x() - w - gap : at.x() + gap;
    }
    x = qBound(room.left() + 8, x, qMax(room.left() + 8, room.right() - w - 8));
    const int y = qBound(room.top() + 8, at.y() - h / 3, qMax(room.top() + 8, room.bottom() - h - 8));
    window_->setPosition(x, y);
}

void GamePopup::watch() {
    if (!window_) return;
    const bool down = (GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000;
    const bool click = down && !wasDown_;
    wasDown_ = down;
    if (click && !pinned_ && !window_->geometry().contains(QCursor::pos())) return close();
    // Another program came to the front, such as the browser with the trade site.
    if (const HWND front = GetForegroundWindow(); front && !isGame(front) && front != reinterpret_cast<HWND>(window_->winId()) && !qApp->property("testing").toBool()) close();
}

void GamePopup::close() {
    if (!open_) return;
    open_ = false;
    timer_.stop();
    if (escape_) UnregisterHotKey(nullptr, kEscape);
    escape_ = false;
    if (window_) window_->hide();
    emit changed();
}

void GamePopup::setPinned(bool on) {
    pinned_ = on;
    emit changed();
}

bool GamePopup::nativeEventFilter(const QByteArray&, void* message, qintptr*) {
    const auto* m = static_cast<const MSG*>(message);
    if (m->message != WM_HOTKEY || m->wParam != kEscape) return false;
    close();
    return true;
}
