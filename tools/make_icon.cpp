// Draws app/icon/app.ico and the pictures of the installer from the 3D tablet.
// make_icon <output folder>. The results are kept with the source, so run it only to change the look.
#include <QBuffer>
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QRadialGradient>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QTimer>
#include <QVector2D>
#include <QtEndian>

#include <functional>
#include <memory>

namespace {

constexpr int kDrawn = 1536;  // drawn large and scaled down, which smooths the edges

struct Shot {
    int size;
    double fat;  // thicker carving keeps the glyph readable when it is small
    double turn, lean, zoom;
};
const QList<Shot> shots{
    {256, .004, -.36, .1, 1.2}, {128, .008, -.36, .1, 1.2}, {64, .013, -.32, .08, 1.21},
    {48, .017, -.28, .06, 1.21}, {40, .02, -.2, .04, 1.22},    {32, .024, 0, 0, 1.23},
    {24, .03, 0, 0, 1.24},       {20, .034, 0, 0, 1.25},      {16, .038, 0, 0, 1.26}};

QByteArray bitmapEntry(const QImage& picture) {
    const QImage image = picture.convertToFormat(QImage::Format_ARGB32);
    const int n = image.width(), maskRow = (n + 31) / 32 * 4;
    QByteArray out(40, '\0');
    const auto put = [&](int at, quint32 v) { qToLittleEndian(v, out.data() + at); };
    put(0, 40); put(4, quint32(n)); put(8, quint32(n * 2)); put(12, 1 | 32 << 16);
    for (int y = n; y-- > 0;) out.append(reinterpret_cast<const char*>(image.constScanLine(y)), n * 4);
    for (int y = n; y-- > 0;) {
        QByteArray row(maskRow, '\0');
        for (int x = 0; x < n; ++x)
            if (qAlpha(image.pixel(x, y)) == 0) row[x / 8] = char(row[x / 8] | 0x80 >> x % 8);
        out += row;
    }
    return out;
}

bool saveIcon(const QString& path, const QList<QImage>& images) {
    QByteArray head(6 + 16 * images.size(), '\0'), body;
    head[2] = 1;
    head[4] = char(images.size());
    for (qsizetype i = 0; i < images.size(); ++i) {
        QByteArray entry;
        if (images[i].width() >= 256) {
            QBuffer buffer(&entry);
            images[i].save(&buffer, "PNG");
        } else {
            entry = bitmapEntry(images[i]);
        }
        char* e = head.data() + 6 + 16 * i;
        e[0] = e[1] = char(images[i].width() & 255);
        e[4] = 1;
        e[6] = 32;
        qToLittleEndian(quint32(entry.size()), e + 8);
        qToLittleEndian(quint32(head.size() + body.size()), e + 12);
        body += entry;
    }
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(head + body) == head.size() + body.size();
}

QImage smaller(const QImage& image, int size) { return image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation); }

// The stone over a dark floor glow, for the side of the installer.
QImage banner(const QImage& stone, QSize size) {
    QImage out(size, QImage::Format_RGB32);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.fillRect(out.rect(), QColor(0x12, 0x12, 0x13));  // WizardBackColor, so the picture has no visible edge
    const double w = size.width();
    p.save();
    p.translate(w / 2, size.height() * .47);
    p.scale(1, 1.7);
    QRadialGradient glow(0, 0, w / 2);
    glow.setColorAt(0, QColor(255, 160, 60, 90));
    glow.setColorAt(1, QColor(255, 160, 60, 0));
    p.fillRect(QRectF(-w / 2, -w / 2, w, w), glow);
    p.restore();
    const int side = int(w * 1.12);
    p.drawImage(QPointF((w - side) / 2, size.height() * .47 - side / 2.), smaller(stone, side));
    return out;
}

}  // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    if (argc < 2) return 2;
    const QDir folder(QString::fromLocal8Bit(argv[1]));

    QQuickWindow window;
    window.setColor(Qt::transparent);
    window.resize(64, 64);
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        ShaderEffect {
            property real glyphFrom: 0
            property real glyphTo: 0
            property real blend: 1
            property vector2d size: Qt.vector2d(width, height)
            property vector2d rot
            property vector3d glowColor: Qt.vector3d(1, 0.5, 0.13)
            property real clock: 0
            property real off: 0
            property real sc: 1
            property real lit: 0
            property real up: -0.092
            fragmentShader: "qrc:/shaders/icon.frag.qsb"
        })", {});
    auto* stone = qobject_cast<QQuickItem*>(component.create());
    if (!stone) { qWarning() << component.errors(); return 1; }
    stone->setParentItem(window.contentItem());
    stone->setSize({kDrawn, kDrawn});
    window.show();

    QList<QImage> images;
    const auto next = std::make_shared<std::function<void()>>();
    *next = [&, next] {
        const Shot& s = shots[images.size()];
        stone->setProperty("lit", s.fat);
        stone->setProperty("rot", QVector2D(float(s.turn), float(s.lean)));
        stone->setProperty("sc", s.zoom);
        const auto grab = stone->grabToImage({kDrawn, kDrawn});
        QObject::connect(grab.data(), &QQuickItemGrabResult::ready, &app, [&, grab, next, s] {
            const QImage big = grab->image();
            images << smaller(big, s.size);
            if (images.size() < shots.size()) return (*next)();
            app.exit(0);
        });
        if (images.isEmpty())
            QObject::connect(grab.data(), &QQuickItemGrabResult::ready, &app, [&, grab] {
                const QImage big = grab->image();
                smaller(big, 512).save(folder.filePath("app-512.png"));
                // Inno Setup picks the size that fits the scaling of the screen.
                for (int scale : {100, 150, 200, 250}) {
                    banner(big, {164 * scale / 100, 314 * scale / 100}).save(folder.filePath(QString("side-%1.bmp").arg(scale)));
                    smaller(big, 58 * scale / 100).convertToFormat(QImage::Format_ARGB32).save(folder.filePath(QString("corner-%1.png").arg(scale)));
                }
            });
    };
    QTimer::singleShot(300, &app, [&] { (*next)(); });
    if (const int code = app.exec()) return code;
    return saveIcon(folder.filePath("app.ico"), images) ? 0 : 1;
}
