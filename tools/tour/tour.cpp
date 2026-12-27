#include "tour.h"

#include "crafting.h"
#include "filter_studio.h"
#include "game_popup.h"
#include "prices.h"
#include "price_check.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPointingDevice>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QThread>
#include <QtEndian>

#include <qpa/qwindowsysteminterface.h>

#include <cmath>
#include <functional>

using namespace Qt::StringLiterals;

namespace {

constexpr int kFps = 30;
constexpr QSize kVideo(1920, 1080);
constexpr QRect kStage(120, 16, 1680, 945);  // where the app is in the picture
constexpr QPointF kPopup(1010, 100);
constexpr double kReach = 0.75;  // seconds the pointer takes to get somewhere

double ease(double t) { t = qBound(0.0, t, 1.0); return t * t * (3 - 2 * t); }

// Without the scale of the screen, so a pixel stays a pixel.
QImage plain(QImage image) {
    image.setDevicePixelRatio(1);
    return image;
}

struct Voice {
    QByteArray samples;
    int rate = 22050;
    double seconds() const { return samples.size() / 2.0 / rate; }
};

Voice readVoice(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) qFatal("No voice: %s", qPrintable(path));
    const QByteArray all = f.readAll();
    Voice v;
    v.rate = qFromLittleEndian<qint32>(all.constData() + 24);
    if (qFromLittleEndian<qint16>(all.constData() + 22) != 1 || qFromLittleEndian<qint16>(all.constData() + 34) != 16) qFatal("Expected 16-bit mono: %s", qPrintable(path));
    const auto data = all.indexOf("data");
    v.samples = all.mid(data + 8, qFromLittleEndian<qint32>(all.constData() + data + 4));
    return v;
}

// Where the sentences end, in seconds, as voice.sh wrote it down.
QList<double> sentenceEnds(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QList<double> out;
    for (const auto& line : f.readAll().split('\n'))
        if (!line.trimmed().isEmpty()) out << line.trimmed().toDouble();
    return out;
}

// How long each voice clip was when the times of the steps below were chosen. They stretch with the voice.
const QHash<QString, double> kTuned{{u"dashboard"_s, 15.45}, {u"tablets"_s, 11.42}, {u"waystones"_s, 10.55}, {u"expedition"_s, 5.74}, {u"atlas"_s, 5.70}, {u"gear"_s, 9.06}, {u"crafting"_s, 8.49}, {u"items"_s, 8.89},
                                    {u"several"_s, 11.49}, {u"save"_s, 8.98}, {u"season"_s, 4.32}, {u"popup"_s, 10.43}, {u"recent"_s, 7.80}, {u"settings"_s, 5.43}};

// A place to point at, in the app or in the popup.
struct Spot {
    QQuickWindow* window = nullptr;
    QPointF at;
};

struct Step {
    double at = 0;  // seconds from the start of the scene
    std::function<Spot()> where;  // empty for steps without the pointer
    std::function<void()> then;
    bool click = true;
    double drag = 0;  // logical pixels to pull to the side
};

class Tour {
public:
    Tour(QQmlApplicationEngine& engine, const QString& folder, const QString& script);
    void run();

private:
    enum class Look { App, Title, Setup, Game, End };

    void scene(const QString& id, Look look, QList<Step> steps);
    void frame();
    void draw(QPainter& p);
    void drawApp(QPainter& p, double seen);
    void drawGame(QPainter& p);
    void drawCaption(QPainter& p);
    void mouse(QEvent::Type type, bool down);
    QPointF onVideo(const Spot& s) const;
    void settle(int ms) const;

    Spot named(const QString& text, int nth = 0) const;
    Spot slider(const QString& label) const;
    Step click(double at, const QString& text, int nth = 0) { return {at, [=, this] { return named(text, nth); }, {}, true, 0}; }
    Step point(double at, const QString& text, int nth = 0) { return {at, [=, this] { return named(text, nth); }, {}, false, 0}; }
    static Step doing(double at, std::function<void()> f) { return {at, {}, std::move(f), false, 0}; }

    QDir folder_;
    QList<QPair<QString, QString>> lines_;
    QQuickWindow* window_ = nullptr;
    QQuickWindow* popup_ = nullptr;
    FilterStudio* studio_;
    PriceCheck* price_;
    GamePopup* game_;
    QProcess ffmpeg_;
    QElapsedTimer clock_;
    QByteArray sound_;
    QString subtitles_;
    int frames_ = 0, subtitle_ = 0;
    bool waitForPrices_ = false;

    Look look_ = Look::Title, before_ = Look::Title;
    QStringList captions_;
    QList<double> captionEnds_;
    double now_ = 0, length_ = 0, pressed_ = -9, keys_ = -9;
    Spot pointer_, aim_;
    QPointF from_, cursor_{960, 1200};
    QImage backdrop_, last_, icon_, setup_[2];
};

Tour::Tour(QQmlApplicationEngine& engine, const QString& folder, const QString& script)
    : folder_(folder), studio_(engine.singletonInstance<FilterStudio*>("Farming", "FilterStudio")), price_(engine.singletonInstance<PriceCheck*>("Farming", "PriceCheck")),
      game_(engine.singletonInstance<GamePopup*>("Farming", "GamePopup")) {
    window_ = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    for (auto* w : QGuiApplication::topLevelWindows())
        if (w->objectName() == "pricePopup"_L1) popup_ = qobject_cast<QQuickWindow*>(w);
    QFile f(script);
    if (!f.open(QIODevice::ReadOnly)) qFatal("No script");
    for (const auto& line : QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts)) lines_ << qMakePair(line.section(u'|', 0, 0), line.section(u'|', 1).trimmed());
    icon_ = QImage(folder_.filePath(u"app-512.png"_s));
    for (int i : {0, 1}) setup_[i] = QImage(folder_.filePath(u"setup-%1.png"_s.arg(i + 1)));
}

void Tour::settle(int ms) const {
    QElapsedTimer t;
    t.start();
    while (t.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(5);
    }
}

// The nth visible item that says `text`, from the top.
Spot Tour::named(const QString& text, int nth) const {
    for (auto* window : {popup_, window_}) {
        if (!window->isVisible()) continue;
        QList<QPointF> found;
        const std::function<void(QQuickItem*)> look = [&](QQuickItem* item) {
            if (!item->isVisible() || item->opacity() < 0.05) return;
            const auto said = item->property("text").toString();
            if ((said == text || item->property("placeholderText").toString() == text) && item->width() > 0) {
                const QPointF at = item->mapToScene({item->width() / 2, item->height() / 2});
                bool shown = QRectF(0, 0, window->width(), window->height()).contains(at);
                for (auto* p = item->parentItem(); p && shown; p = p->parentItem())
                    if (p->clip()) shown = QRectF(0, 0, p->width(), p->height()).contains(p->mapFromScene(at));
                // A button and the text in it say the same.
                if (shown && std::ranges::none_of(found, [&](const QPointF& f) { return (f - at).manhattanLength() < 24; })) found << at;
            }
            for (auto* child : item->childItems()) look(child);
        };
        look(window->contentItem());
        std::ranges::sort(found, {}, [](const QPointF& p) { return p.y() * 10000 + p.x(); });
        if (nth < found.size()) return {window, found[nth]};
    }
    qWarning("Tour: nothing says \"%s\" (%d)", qPrintable(text), nth);
    return {window_, {720, 400}};
}

// The handle of the slider with this label.
Spot Tour::slider(const QString& label) const {
    Spot out{window_, {}};
    const std::function<bool(QQuickItem*)> look = [&](QQuickItem* item) {
        if (!item->isVisible()) return false;
        if (item->property("label").toString() == label && item->property("fillEnd").isValid()) {
            const double from = item->property("from").toDouble(), to = item->property("to").toDouble(), value = item->property("value").toDouble();
            out.at = item->mapToScene({6 + (value - from) / qMax(1e-6, to - from) * (item->width() - 12), item->height() - 16});
            return true;
        }
        return std::ranges::any_of(item->childItems(), look);
    };
    if (!look(window_->contentItem())) qWarning("Tour: no slider \"%s\"", qPrintable(label));
    return out;
}

QPointF Tour::onVideo(const Spot& s) const {
    const double k = kStage.width() / double(window_->width());
    if (s.window == popup_ && popup_) return kPopup + s.at * k;
    return QPointF(kStage.topLeft()) + s.at * k;
}

void Tour::mouse(QEvent::Type type, bool down) {
    if (!pointer_.window) return;
    // The way the system reports it, in real pixels, so every kind of button and slider reacts.
    const QPointF at = pointer_.at * pointer_.window->devicePixelRatio();
    static const auto* mouse = QPointingDevice::primaryPointingDevice();
    static QElapsedTimer since;
    if (!since.isValid()) since.start();
    QWindowSystemInterface::handleMouseEvent<QWindowSystemInterface::SynchronousDelivery>(pointer_.window, ulong(since.elapsed() + 10000), mouse, at, at + QPointF(pointer_.window->position()), down ? Qt::LeftButton : Qt::NoButton,
                                                                                          type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, type);
}

void Tour::scene(const QString& id, Look look, QList<Step> steps) {
    QString text;
    for (const auto& [name, words] : lines_)
        if (name == id) text = words;
    if (text.isEmpty()) qFatal("No line called %s", qPrintable(id));
    static const QRegularExpression choice(u"\\[([^\\]|]*)\\|[^\\]]*\\]"_s), end(u"(?<=[.!?])\\s+"_s);
    text.replace(choice, u"\\1"_s);
    const Voice voice = readVoice(folder_.filePath(u"voice/"_s + id + u".wav"_s));

    if (const double tuned = kTuned.value(id); tuned > 0)
        for (auto& s : steps) s.at *= voice.seconds() / tuned;

    // The voice starts a moment after the picture. Every clip ends in 0.4 seconds of silence.
    const double lead = 0.45, tail = look == Look::End ? 2.0 : 0.15, spoken = voice.seconds() - 0.4;
    length_ = lead + voice.seconds() + tail;
    for (const auto& s : steps) length_ = qMax(length_, s.at + 1.1);
    captions_ = text.split(end);
    captionEnds_.clear();
    double letters = 0, so = 0;
    const auto heard = sentenceEnds(folder_.filePath(u"voice/"_s + id + u".txt"_s));
    if (!heard.isEmpty() && heard.size() != captions_.size()) qFatal("The voice has %d sentences, not %d: %s", int(heard.size()), int(captions_.size()), qPrintable(id));
    double begins = lead;
    for (const auto& c : captions_) letters += c.size() + 9;
    const auto stamp = [](double t) {
        const int ms = int(std::round(t * 1000));
        return u"%1:%2:%3,%4"_s.arg(ms / 3600000, 2, 10, u'0').arg(ms / 60000 % 60, 2, 10, u'0').arg(ms / 1000 % 60, 2, 10, u'0').arg(ms % 1000, 3, 10, u'0');
    };
    const double start = frames_ / double(kFps);
    for (const auto& c : captions_) {
        so += c.size() + 9;
        const auto n = captionEnds_.size();
        captionEnds_ << lead + (n < heard.size() ? heard[n] : so / letters * spoken);
        subtitles_ += u"%1\n%2 --> %3\n%4\n\n"_s.arg(++subtitle_).arg(stamp(start + begins), stamp(start + captionEnds_.last()), c);
        begins = captionEnds_.last();
    }

    look_ = look;
    now_ = 0;
    pressed_ = -9;
    qsizetype next = 0;
    int phase = 0;  // of the step: 0 waiting, 1 on the way, 2 pressed
    double held = 0;
    const int first = frames_;
    while (now_ < length_) {
        if (next < steps.size()) {
            auto& s = steps[next];
            if (!s.where) {
                if (now_ >= s.at) {
                    s.then();
                    ++next;
                }
            } else if (phase == 0 && now_ >= s.at - kReach) {
                aim_ = s.where();
                from_ = cursor_;
                held = now_;
                phase = 1;
            } else if (phase == 1) {
                cursor_ = from_ + (onVideo(aim_) - from_) * ease((now_ - held) / kReach);
                pointer_ = aim_;
                if (now_ - held >= kReach) {
                    mouse(QEvent::MouseMove, false);
                    if (s.click) {
                        pressed_ = now_;
                        mouse(QEvent::MouseButtonPress, true);
                    }
                    held = now_;
                    phase = 2;
                }
            } else if (phase == 2) {
                const double lasts = s.drag != 0 ? 0.9 : s.click ? 0.1 : 0;
                if (s.drag != 0) {
                    pointer_.at = aim_.at + QPointF(s.drag * ease((now_ - held) / lasts), 0);
                    cursor_ = onVideo(pointer_);
                    mouse(QEvent::MouseMove, true);
                }
                if (now_ - held >= lasts) {
                    if (s.click) mouse(QEvent::MouseButtonRelease, false);
                    settle(1);
                    if (s.then) s.then();
                    phase = 0;
                    ++next;
                }
            }
        }
        frame();
        // Long waits for the trade site are cut out of the video.
        if (waitForPrices_ && price_->busy() && now_ > keys_ + 1.6) {
            QElapsedTimer t;
            t.start();
            while (price_->busy() && t.elapsed() < 90000) settle(50);
            waitForPrices_ = false;
        }
        now_ = (frames_ - first) / double(kFps);
    }
    before_ = look;

    // Put the voice under the frames that were just made.
    const qsizetype at = qsizetype((first / double(kFps) + lead) * voice.rate) * 2;
    if (sound_.size() < at) sound_.append(at - sound_.size(), '\0');
    sound_.append(voice.samples);
}

void Tour::drawApp(QPainter& p, double seen) {
    p.setOpacity(seen);
    p.drawImage(kStage, plain(window_->grabWindow()));
    p.setOpacity(1);
    p.setPen(QColor(244, 240, 230, 40));
    p.setBrush(Qt::NoBrush);
    p.drawRect(kStage.adjusted(-1, -1, 0, 0));
}

void Tour::drawGame(QPainter& p) {
    // A stand-in for the game: a blurred scene and an item box of our own.
    p.drawImage(kStage, backdrop_);
    p.fillRect(kStage, QColor(0, 0, 0, 90));
    p.setFont(QFont(u"Segoe UI Variable Text"_s, 13));
    p.setPen(QColor(255, 255, 255, 150));
    p.drawText(kStage.adjusted(20, 14, 0, 0), Qt::AlignLeft | Qt::AlignTop, u"Your game (illustration)"_s);

    const QRect box(500, 190, 440, 392);
    p.fillRect(box, QColor(8, 8, 9, 238));
    p.setPen(QColor(150, 120, 50));
    p.drawRect(box);
    p.fillRect(QRect(box.x() + 1, box.y() + 1, box.width() - 1, 74), QColor(70, 56, 18, 190));
    const auto line = [&](int y, const QString& text, const QColor& color, int size, const QString& family) {
        QFont f(family);
        f.setPixelSize(size);
        p.setFont(f);
        p.setPen(color);
        p.drawText(QRect(box.x(), box.y() + y, box.width(), 30), Qt::AlignCenter, text);
    };
    const QString serif = u"Georgia"_s, sans = u"Segoe UI"_s;
    line(8, u"Vortex Cord"_s, QColor(243, 217, 107), 23, serif);
    line(38, u"Ornate Belt"_s, QColor(243, 217, 107), 21, serif);
    line(88, u"Requires Level 59"_s, QColor(150, 146, 136), 16, sans);
    line(118, u"Has 2 Charm Slots"_s, QColor(150, 160, 245), 17, sans);
    p.fillRect(QRect(box.x() + 60, box.y() + 158, box.width() - 120, 1), QColor(150, 120, 50, 160));
    int y = 172;
    for (const auto& mod : {u"+161 to maximum Life"_s, u"+32% to Fire Resistance"_s, u"+28% to Cold Resistance"_s, u"+33 to Strength"_s, u"+94 to Stun Threshold"_s}) {
        line(y, mod, QColor(150, 160, 245), 18, sans);
        y += 34;
    }

    // The keys
    double x = 380;
    const double since = now_ - keys_;
    // Ctrl+C or Ctrl+Alt+C. The second one is pressed.
    int n = 0;
    for (const auto& key : {u"Ctrl"_s, u"C"_s, u"or"_s, u"Ctrl"_s, u"Alt"_s, u"C"_s}) {
        const bool down = ++n > 3 && since >= 0 && since < 0.35;
        if (n == 3) {
            QFont f(sans);
            f.setPixelSize(22);
            p.setFont(f);
            p.setPen(QColor(244, 240, 230, 200));
            p.drawText(QRectF(x - 6, 654, 52, 64), Qt::AlignCenter, key);
            x += 56;
            continue;
        }
        const double w = key.size() > 1 ? 104 : 76;
        const QRectF cap(x, down ? 659 : 654, w, 64);
        QPainterPath path;
        path.addRoundedRect(cap, 11, 11);
        p.fillPath(path, down ? QColor(244, 240, 230) : QColor(38, 38, 40, 240));
        p.setPen(QColor(244, 240, 230, 110));
        p.drawPath(path);
        QFont f(sans);
        f.setPixelSize(24);
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(down ? QColor(18, 18, 19) : QColor(244, 240, 230));
        p.drawText(cap, Qt::AlignCenter, key);
        x += w + 16;
    }
    if (popup_ && popup_->isVisible()) p.drawImage(kPopup, plain(popup_->grabWindow()));
}

void Tour::drawCaption(QPainter& p) {
    qsizetype i = 0;
    while (i < captions_.size() - 1 && now_ > captionEnds_[i]) ++i;
    if (now_ < 0.3 || now_ > captionEnds_.last() + 0.5) return;
    QFont f(u"Segoe UI Variable Text"_s);
    f.setPixelSize(34);
    p.setFont(f);
    p.setPen(QColor(244, 240, 230));
    p.drawText(QRect(160, 968, 1600, 108), Qt::AlignCenter | Qt::TextWordWrap, captions_[i]);
}

void Tour::draw(QPainter& p) {
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform | QPainter::TextAntialiasing);
    p.fillRect(QRect(QPoint(), kVideo), QColor(7, 7, 8));
    const auto heading = [&](const QString& text, int y, int size, const QColor& color, const QString& family) {
        QFont f(family);
        f.setPixelSize(size);
        p.setFont(f);
        p.setPen(color);
        p.drawText(QRect(0, y, kVideo.width(), size * 2), Qt::AlignHCenter | Qt::AlignTop, text);
    };
    const QColor ink(244, 240, 230), dim(169, 165, 155);
    if (look_ == Look::Title || look_ == Look::End) {
        QRadialGradient glow(960, 370, 620);
        glow.setColorAt(0, QColor(255, 160, 60, 46));
        glow.setColorAt(1, QColor(255, 160, 60, 0));
        p.fillRect(QRect(QPoint(), kVideo), glow);
        const double grow = 1 + now_ * 0.004;
        const double side = 470 * grow;
        p.drawImage(QRectF(960 - side / 2, 330 - side / 2, side, side), icon_);
        heading(u"Tablet Farming Helper"_s, 640, 78, ink, u"Georgia"_s);
        heading(look_ == Look::Title ? u"How it works, for Path of Exile 2"_s : u"A fan-made app, not affiliated with Grinding Gear Games"_s, 760, 30, dim, u"Segoe UI Variable Text"_s);
    } else if (look_ == Look::Setup) {
        const double flip = ease((now_ - length_ * 0.72) / 0.5);
        for (int i : {0, 1}) {
            p.setOpacity(i ? flip : 1 - flip);
            const QRectF to(960 - 612 * 0.9, 500 - 470 * 0.9, 612 * 1.8, 470 * 1.8);
            p.drawImage(to, setup_[i]);
        }
        p.setOpacity(1);
    } else if (look_ == Look::Game) {
        drawGame(p);
    } else {
        drawApp(p, before_ == Look::App ? 1 : ease(now_ / 0.5));
    }
    drawCaption(p);

    if (look_ == Look::App || look_ == Look::Game) {
        if (const double t = (now_ - pressed_) / 0.45; t >= 0 && t < 1) {
            p.setPen(QPen(QColor(255, 190, 80, int(230 * (1 - t))), 4));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(cursor_, 10 + 30 * t, 10 + 30 * t);
        }
        QPainterPath arrow;
        arrow.addPolygon(QPolygonF{{0, 0}, {0, 29}, {7, 22.5}, {11.5, 33}, {16.5, 31}, {12, 20.7}, {21, 20.7}, {0, 0}});
        p.translate(cursor_);
        p.setPen(QPen(Qt::black, 2));
        p.setBrush(Qt::white);
        p.drawPath(arrow);
        p.resetTransform();
    }
}

void Tour::frame() {
    // The app moves in real time, so a frame must not come early.
    do QCoreApplication::processEvents(QEventLoop::AllEvents, 4);
    while (clock_.elapsed() < 1000 / kFps);
    clock_.restart();
    QImage picture(kVideo, QImage::Format_RGB32);
    {
        QPainter p(&picture);
        draw(p);
    }
    ffmpeg_.write(reinterpret_cast<const char*>(picture.constBits()), picture.sizeInBytes());
    while (ffmpeg_.bytesToWrite() > picture.sizeInBytes() * 3)
        if (!ffmpeg_.waitForBytesWritten(20000)) qFatal("ffmpeg stopped");
    ++frames_;
}

void Tour::run() {
    window_->setProperty("testing", true);
    window_->resize(1440, 810);
    studio_->openPath(folder_.filePath(u"filters/My loot filter.filter"_s));
    Prices::shared().update();
    // Visit every page once, so nothing is built while recording.
    for (int page = 9; page >= 0; --page) {
        window_->setProperty("page", page);
        settle(600);
    }
    for (int i = 0; i < 300 && Prices::shared().busy(); ++i) settle(100);
    studio_->setView(0);
    window_->setProperty("page", 7);
    settle(1500);
    const QImage floor = plain(window_->grabWindow());
    backdrop_ = floor.copy(floor.width() / 4, floor.height() / 8, floor.width() / 2, floor.height() / 2).scaled(90, 50, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).scaled(840, 472, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    studio_->setView(4);
    window_->setProperty("page", 0);
    settle(800);

    ffmpeg_.setProcessChannelMode(QProcess::ForwardedChannels);
    ffmpeg_.start(u"ffmpeg"_s, {u"-hide_banner"_s, u"-loglevel"_s, u"error"_s, u"-y"_s, u"-f"_s, u"rawvideo"_s, u"-pix_fmt"_s, u"bgra"_s, u"-s"_s, u"1920x1080"_s, u"-r"_s, QString::number(kFps), u"-i"_s, u"-"_s,
                                u"-c:v"_s, u"libx264"_s, u"-preset"_s, u"veryfast"_s, u"-crf"_s, u"17"_s, u"-threads"_s, u"3"_s, u"-pix_fmt"_s, u"yuv420p"_s, folder_.filePath(u"picture.mp4"_s)});
    if (!ffmpeg_.waitForStarted()) qFatal("ffmpeg is not on the PATH");
    clock_.start();

    const auto drag = [this](double at, const QString& label, double by) { return Step{at, [=, this] { return slider(label); }, {}, true, by}; };
    scene(u"intro"_s, Look::Title, {});
    scene(u"install"_s, Look::Setup, {});
    cursor_ = {960, 700};
    scene(u"dashboard"_s, Look::App, {click(3.6, u"Ritual omens"_s), click(5.2, u"Grand Expedition"_s, 1), point(7.4, u"Profit an hour"_s), drag(11.2, u"Rarity of items found"_s, 60), point(15.4, u"Search trade"_s)});
    scene(u"tablets"_s, Look::App, {click(1.2, u"Tablets"_s), click(2.8, u"Ritual"_s), click(5.0, u"Ritual tribute"_s), click(6.6, u"Ritual omens"_s), click(9.4, u"All rolls"_s), point(11.8, u"Save"_s)});
    scene(u"waystones"_s, Look::App, {click(1.0, u"Waystones"_s), click(4.0, u"Loot"_s), click(5.8, u"Curses on you"_s), click(6.9, u"Lower maximum resistances"_s), click(9.0, u"Monsters are Evasive"_s), click(10.4, u"Monsters have (30-40)% increased Accuracy Rating"_s)});
    scene(u"expedition"_s, Look::App, {click(1.0, u"Expedition"_s), click(3.0, u"Unknown ruins..."_s), click(4.2, u"Sulphite!"_s)});
    scene(u"atlas"_s, Look::App, {click(1.0, u"Atlas"_s), click(2.4, u"Jado"_s), click(4.2, u"Ritual"_s)});
    scene(u"gear"_s, Look::App, {click(1.0, u"Gear"_s), click(3.6, u"Start from a ready-made search"_s), click(5.0, u"Rarity ring with resistances"_s), point(8.4, u"Lowest roll"_s)});
    scene(u"crafting"_s, Look::App, {click(1.0, u"Crafting"_s), click(4.4, u"Essences"_s), click(5.8, u"Currency"_s), click(7.4, u"Guides"_s)});
    scene(u"items"_s, Look::App, {click(1.0, u"Loot filter"_s), click(6.4, u"Find an item"_s), doing(7.0, [this] { studio_->setFind(u"div"_s); }), doing(7.3, [this] { studio_->setFind(u"divine orb"_s); }),
                                  {8.9, [this] { return named(studio_->itemRow(studio_->shownItems().value(0))[u"sound"_s].toString().section(u'.', 0, 0)); }, {}, true, 0}});
    scene(u"several"_s, Look::App, {click(1.0, u"Bell.mp3"_s), doing(1.9, [this] { studio_->setFind({}); studio_->setKind(int(studio_->kinds().indexOf(u"Omens"_s))); }),
                                    {3.4, [this] { return Spot{window_, named(u"Omen of Abyssal Echoes"_s).at * 1.0}; }, [this] { studio_->tick(studio_->shownItems().value(4)); }, false, 0}, click(4.6, u"Tick this group"_s),
                                    click(7.0, u"Change"_s), click(8.2, u"Flute.mp3"_s)});
    scene(u"save"_s, Look::App, {click(1.4, u"Save as a new filter"_s)});
    scene(u"season"_s, Look::App, {click(1.6, u"Season"_s)});
    keys_ = 999;
    cursor_ = {720, 470};
    const QString belt = uR"(Item Class: Belts
Rarity: Rare
Vortex Cord
Ornate Belt
--------
Requires: Level 59
--------
Item Level: 80
--------
{ Implicit Modifier — Charm }
Has 2(1-3) Charm Slots
--------
{ Prefix Modifier "Fecund" (Tier: 1) — Life }
+161(150-174) to maximum Life
{ Suffix Modifier "of the Volcano" (Tier: 3) — Elemental, Fire, Resistance }
+32(31-35)% to Fire Resistance
{ Suffix Modifier "of the Walrus" (Tier: 4) — Elemental, Cold, Resistance }
+28(26-30)% to Cold Resistance
{ Suffix Modifier "of the Titan" (Tier: 2) — Attribute }
+33(31-33) to Strength
{ Suffix Modifier "of Steel Skin" (Tier: 6) }
+94(73-97) to Stun Threshold
)"_s;
    const double copied = readVoice(folder_.filePath(u"voice/copy.wav"_s)).seconds() - 0.2;
    scene(u"copy"_s, Look::Game, {doing(copied, [=, this] {
                                      keys_ = now_;
                                      waitForPrices_ = true;
                                      game_->show();
                                      price_->copied(belt);
                                  }), doing(copied + 2.4, [] {})});
    keys_ = -9;
    scene(u"popup"_s, Look::Game, {point(2.8, u"Search again"_s), click(5.2, u"What to match"_s), click(7.2, u"80%"_s), doing(9.8, [this] { game_->close(); })});
    game_->close();
    // Two more, so the page has a list to show.
    for (const auto& name : {u"Rarity: Rare\nPhoenix Knot\nSapphire Ring"_s, u"Rarity: Unique\nThe Eternal Spark\nCrystal Focus"_s})
        price_->readText(u"Item Class: Rings\n"_s + name + u"\n--------\nItem Level: 80\n"_s);
    price_->readText(belt);
    cursor_ = {960, 700};
    scene(u"recent"_s, Look::App, {click(1.0, u"Price check"_s), point(2.9, u"Phoenix Knot"_s)});
    scene(u"settings"_s, Look::App, {click(1.0, u"Settings"_s), point(3.0, u"League"_s), point(5.0, u"Where it opens"_s)});
    scene(u"outro"_s, Look::End, {});

    ffmpeg_.closeWriteChannel();
    ffmpeg_.waitForFinished(120000);
    const int rate = readVoice(folder_.filePath(u"voice/intro.wav"_s)).rate;
    QByteArray head(44, '\0');
    const auto put = [&](int at, auto v) { qToLittleEndian(v, head.data() + at); };
    head.replace(0, 4, "RIFF").replace(8, 8, "WAVEfmt ").replace(36, 4, "data");
    put(4, quint32(36 + sound_.size())); put(16, quint32(16)); put(20, quint16(1)); put(22, quint16(1)); put(24, quint32(rate)); put(28, quint32(rate * 2)); put(32, quint16(2)); put(34, quint16(16)); put(40, quint32(sound_.size()));
    if (QFile f(folder_.filePath(u"voice.wav"_s)); f.open(QIODevice::WriteOnly)) f.write(head + sound_);
    if (QFile f(folder_.filePath(u"captions.srt"_s)); f.open(QIODevice::WriteOnly)) f.write(subtitles_.toUtf8());
    qWarning("Tour: %d frames, %.1f seconds", frames_, frames_ / double(kFps));
}

}  // namespace

void recordTour(QQmlApplicationEngine& engine, const QString& folder, const QString& script) { Tour(engine, folder, script).run(); }
