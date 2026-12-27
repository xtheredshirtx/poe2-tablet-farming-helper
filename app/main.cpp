#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

#include <functional>
#include <memory>

#define NOMINMAX
#include <windows.h>

#include "atlas.h"
#include "crafting.h"
#include "expedition.h"
#include "farms.h"
#include "filter_studio.h"
#include "game_popup.h"
#include "gear.h"
#include "price_check.h"
#include "tablets.h"
#include "waystones.h"
#ifdef TOUR
#include "tour.h"
#endif

using namespace Qt::StringLiterals;

namespace {

QQuickItem* findItem(QQuickItem* from, const QString& name) {
    if (from->objectName() == name) return from;
    for (auto* child : from->childItems())
        if (auto* found = findItem(child, name)) return found;
    return nullptr;
}

}  // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("Tablet Farming Helper");
    app.setOrganizationName("TabletFarmingHelper");
    app.setApplicationVersion(APP_VERSION);
    // The installer waits while this exists (AppMutex in installer/setup.iss).
    CreateMutexW(nullptr, FALSE, L"TabletFarmingHelper");
    const bool second = GetLastError() == ERROR_ALREADY_EXISTS;
    QQuickStyle::setStyle("Basic");

    QQmlApplicationEngine engine;
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);

    // Development only: --shots <folder> [filter] [1440x900] saves pictures of each page.
    const auto args = app.arguments();
    const auto shots = args.indexOf("--shots");
#ifdef TOUR
    const auto tour = args.indexOf("--tour");  // <folder> <script.txt>
#else
    constexpr qsizetype tour = -1;
#endif
    if (shots > 0 || tour > 0) {
        app.setApplicationName("Tablet Farming Helper test");
        app.setProperty("testing", true);
    }
    // Two copies would open two popups, so a second start shows the first.
    if (second && shots < 0 && tour < 0)
        if (const HWND first = FindWindowW(nullptr, L"Tablet Farming Helper")) {
            if (IsIconic(first)) ShowWindow(first, SW_RESTORE);
            SetForegroundWindow(first);
            return 0;
        }
    engine.loadFromModule("Farming", "Main");
    if (engine.rootObjects().isEmpty()) return 1;
    auto* price = engine.singletonInstance<PriceCheck*>("Farming", "PriceCheck");
    auto* popup = engine.singletonInstance<GamePopup*>("Farming", "GamePopup");
    QObject::connect(price, &PriceCheck::arrived, popup, &GamePopup::offer);

#ifdef TOUR
    if (tour > 0 && args.size() > tour + 2) {
        recordTour(engine, args[tour + 1], args[tour + 2]);
        return 0;
    }
#endif
    if (shots > 0 && args.size() > shots + 1) {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        auto* studio = engine.singletonInstance<FilterStudio*>("Farming", "FilterStudio");
        window->setProperty("testing", true);
        if (args.size() > shots + 2) studio->openPath(args[shots + 2]);
        const QDir dir(args[shots + 1]);
        const auto at = [&](int ms, auto f) { QTimer::singleShot(ms, window, f); };
        auto* farms = engine.singletonInstance<Farms*>("Farming", "Farms");
        const auto write = [=](const char* name, const QJsonObject& query) {
            if (QFile f(dir.filePath(name)); f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(query).toJson(QJsonDocument::Compact));
        };
        for (int i = 0; i < 6; ++i) {
            farms->setIndex(i);
            write(qPrintable(QString("query-%1.json").arg(i)), farms->tradeQuery());
        }
        farms->setIndex(0);
        auto* tablets = engine.singletonInstance<Tablets*>("Farming", "Tablets");
        write("query-picks.json", tablets->tradeQuery());
        tablets->setIndex(1);
        write("query-unique.json", tablets->uniqueQuery(0));
        tablets->setIndex(0);
        write("query-expedition.json", engine.singletonInstance<Expedition*>("Farming", "Expedition")->tradeQuery(2));
        if (args.size() > shots + 3) {
            const auto size = args[shots + 3].split('x');
            window->resize(size.value(0).toInt(), size.value(1).toInt());
        }
        auto* waystones = engine.singletonInstance<Waystones*>("Farming", "Waystones");
        auto* expedition = engine.singletonInstance<Expedition*>("Farming", "Expedition");
        auto* atlas = engine.singletonInstance<Atlas*>("Farming", "Atlas");
        auto* gear = engine.singletonInstance<Gear*>("Farming", "Gear");
        auto* crafting = engine.singletonInstance<Crafting*>("Farming", "Crafting");
        const auto popupWindow = [] {
            for (auto* w : QGuiApplication::topLevelWindows())
                if (w->objectName() == "pricePopup") return qobject_cast<QQuickWindow*>(w);
            return static_cast<QQuickWindow*>(nullptr);
        };
        const auto grab = [=](const char* name) { (QByteArrayView(name).contains("popup") ? popupWindow() : window)->grabWindow().save(dir.filePath(name)); };
        const auto page = [=](int n) { window->setProperty("page", n); };
        const auto copied = [=](int n) {
            QFile f(dir.filePath(QString("item-%1.txt").arg(n)));
            if (!f.open(QIODevice::ReadOnly) || !price->readText(QString::fromUtf8(f.readAll()))) qWarning("No item %d", n);
        };
        const auto section = [=](const char* choice, int n) {
            if (auto* item = findItem(window->contentItem(), choice)) item->setProperty("index", n);
            else qWarning("No section called %s", choice);
        };
        // Each step sets up a page and takes its picture after the scene settles.
        const QList<std::pair<const char*, std::function<void()>>> steps{
            {"1-dashboard.png", [=] { page(0); }},
            // Item texts to copy come from files called item-*.txt in the picture folder.
            // Only the first is searched for.
            {"1a-price-empty.png", [=] { page(8); }},
            {"1b-price-item.png", [=] { copied(0); }},
            {"1c-price-found.png", [=] { price->search(); }},
            {"1c2-popup.png", [=] {
                 // The game must stay the active window, so nothing here may become it.
                 SetActiveWindow(reinterpret_cast<HWND>(window->winId()));
                 const HWND before = GetActiveWindow();
                 popup->show();
                 const auto style = GetWindowLongPtrW(reinterpret_cast<HWND>(popupWindow()->winId()), GWL_EXSTYLE);
                 qWarning("popup: active window %s, no-activate %d, on top %d", before && GetActiveWindow() == before ? "kept" : "LOST", (style & WS_EX_NOACTIVATE) != 0, (style & WS_EX_TOPMOST) != 0);
             }},
            {"1c3-popup-match.png", [=] { if (popupWindow()) popupWindow()->setProperty("tab", 1); }},
            {"1d-price-unique.png", [=] { popup->close(); copied(1); }},
            {"1e-price-currency.png", [=] { copied(2); }},
            {"1f-settings.png", [=] { page(9); }},
            {"2-tablets.png", [=] { page(1); tablets->setIndex(1); }},
            {"2a-tablet-goal.png", [=] { tablets->useGoal(0); }},
            {"2b-tablet-rolls.png", [=] { section("tabletSection", 1); }},
            {"3-tablets-temple.png", [=] { tablets->setIndex(7); tablets->clear(); }},
            {"4-tablets-expedition.png", [=] { tablets->setIndex(0); tablets->setRoll(0, 20); }},
            {"5-tablets-unique.png", [=] { tablets->setIndex(6); section("tabletSection", 2); }},
            {"6-waystones-empty.png", [=] { page(2); }},
            {"7-waystones-safe.png", [=] { for (int i : {0, 2, 4, 5, 7}) waystones->toggle(i); }},
            {"8-waystones-risky.png", [=] { waystones->setGoal(1); waystones->toggle(waystones->rowCount() - 1); }},
            {"8a-expedition.png", [=] { page(3); }},
            {"8b-expedition-picks.png", [=] { for (int i : {14, 0, 7}) expedition->toggle(i); }},
            {"8c-expedition-runes.png", [=] { section("expeditionSection", 1); }},
            {"8d-expedition-setups.png", [=] { section("expeditionSection", 2); }},
            {"8e-atlas.png", [=] { page(4); }},
            {"8f-atlas-plan.png", [=] { atlas->setPlan(4); for (int i : {1, 9, 0, 10, 5}) atlas->toggle(i); }},
            {"8g-atlas-jado.png", [=] { atlas->setMaster(2); }},
            {"8h-gear.png", [=] { page(5); }},
            {"8i-gear-gloves.png", [=] { gear->useSearch(5); }},
            {"8j-gear-bow.png", [=] { gear->useSearch(6); gear->setKind(0); gear->setTotal("pdps", 350); gear->setMaxPrice(5); gear->setInDivines(true); write("query-gear-bow.json", gear->tradeQuery()); }},
            {"8k-gear-find.png", [=] { gear->useSearch(1); write("query-gear-ring.json", gear->tradeQuery()); gear->setFind("resist"); }},
            {"9-crafting.png", [=] { gear->setFind({}); page(6); }},
            {"10-crafting-boots.png", [=] {
                 for (int i = 0; i < crafting->kinds().size(); ++i)
                     if (crafting->kinds()[i].toMap()["name"].toString() == "Boots, evasion, energy shield") crafting->setKind(i);
                 crafting->setItemLevel(60);
                 crafting->setOrb(2);
                 const auto rows = crafting->prefixes();
                 if (auto* pool = findItem(window->contentItem(), "prefixPool"); pool && !rows.isEmpty()) pool->setProperty("openId", rows.first().toMap()["id"]);
             }},
            {"11-crafting-desecrated.png", [=] { crafting->setSource("Desecrated"); crafting->setItemLevel(82); crafting->setOrb(0); }},
            {"12-crafting-bases.png", [=] { section("craftingSection", 1); }},
            {"13-crafting-essences.png", [=] { section("craftingSection", 2); }},
            {"14-crafting-currency.png", [=] {
                 section("craftingSection", 3);
                 crafting->addToBill("Chaos Orb", 12);
                 crafting->addToBill("Omen of Whittling", 2);
                 crafting->addToBill("Orb of Annulment", 1);
             }},
            {"15-crafting-guides.png", [=] { section("craftingSection", 4); }},
            {"15a-items.png", [=] { page(7); studio->setView(4); }},
            {"15b-items-one.png", [=] { studio->setFind("divine orb"); studio->choose(studio->shownItems().value(0)); }},
            {"15c-items-many.png", [=] {
                 studio->setFind("");
                 studio->setKind(int(studio->kinds().indexOf("Omens")));
                 for (int i : {0, 1, 2}) studio->tick(studio->shownItems().value(i));
                 studio->setSound(studio->soundFiles().value(0));
                 studio->setColor("background", QColor(20, 60, 140));
             }},
            {"15d-item-sound.png", [=] { if (auto* e = findItem(window->contentItem(), "lookEditor")) e->setProperty("chooser", "sounds"); }},
            {"15e-groups-many.png", [=] {
                 if (auto* e = findItem(window->contentItem(), "lookEditor")) e->setProperty("chooser", "");
                 studio->undo(); studio->undo(); studio->setKind(0); studio->setView(1); studio->tick(3); studio->tick(4);
             }},
            {"16-filter.png", [=] { studio->untick(); studio->setView(0); studio->setIndex(5); }},
            {"17-by-value.png", [=] { studio->setByValue(true); studio->setIndex(2); }},
            {"18-rules.png", [=] { studio->setByValue(false); studio->setView(1); }},
            {"19-rules-find.png", [=] { studio->setFind("divine orb"); }},
            {"20-rule-own.png", [=] { studio->giveOwnRule("Divine Orb"); studio->setColor("background", QColor(20, 60, 140)); }},
            {"20a-colors.png", [=] { if (auto* e = findItem(window->contentItem(), "lookEditor")) e->setProperty("chooser", "colors"); }},
            {"20b-picker.png", [=] { if (auto* e = findItem(window->contentItem(), "lookEditor")) e->setProperty("chooser", "sounds"); }},
            {"20c-unsaved.png", [=] {
                 if (auto* e = findItem(window->contentItem(), "lookEditor")) e->setProperty("chooser", "");
                 window->setProperty("testing", false);
                 window->close();
                 window->setProperty("testing", true);
             }},
            {"21-sounds.png", [=] { studio->setView(2); }},
            {"22-sounds-clean.png", [=] { studio->keepOneLook(false); }},
            {"23-season.png", [=] {
                 studio->setView(3);
                 // Any other filter in the test folder will do.
                 for (const QString& other : studio->files())
                     if (other != studio->name()) {
                         studio->bringLook(other, true, true, true, false);
                         // From a subfolder, so saving must copy it beside the filter.
                         for (const QString& sound : studio->soundFiles())
                             if (sound.startsWith("library")) studio->replaceSound(studio->sounds().first().toMap()["file"].toString(), sound);
                         return;
                     }
             }},
        };
        // The next step starts only after this picture is saved.
        const auto run = std::make_shared<std::function<void(qsizetype)>>();
        *run = [=](qsizetype i) {
            if (i == steps.size()) {
                studio->saveCopy();
                return QCoreApplication::quit();
            }
            steps[i].second();
            // Live prices arrive on the last one.
            const QLatin1StringView step(steps[i].first);
            at(step == "1c-price-found.png"_L1 ? 40000 : step == "17-by-value.png"_L1 ? 7000 : 2000, [=] { grab(steps[i].first); (*run)(i + 1); });
        };
        at(500, [=] { (*run)(0); });
    }
    return app.exec();
}
