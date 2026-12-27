#include "filter_studio.h"

#include "prices.h"

#include <QAudioOutput>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <map>
#include <unordered_set>

using namespace Qt::StringLiterals;

namespace {

struct Drop {
    const char* name;
    const char* itemClass;
};
constexpr Drop kDrops[] = {
    {"Divine Orb", "Stackable Currency"}, {"Omen of Whittling", "Omen"},
    {"Simulacrum", "Map Fragments"}, {"Orb of Annulment", "Stackable Currency"},
    {"Chaos Orb", "Stackable Currency"}, {"Exalted Orb", "Stackable Currency"},
    {"Regal Orb", "Stackable Currency"}, {"Irradiated Tablet", "Tablet"},
    {"Waystone (Tier 16)", "Waystones"}};

loot::Item itemFor(const Drop& d) {
    loot::Item item{d.name, d.itemClass, "Normal", {}, {}};
    item.numbers = {{"AreaLevel", 80}, {"ItemLevel", 80}, {"StackSize", 1}, {"Quality", 0}, {"Sockets", 0}};
    if (item.itemClass == "Waystones") item.numbers["WaystoneTier"] = 16;
    for (const char* f : {"Corrupted", "Mirrored", "Identified", "TwiceCorrupted", "AnyEnchantment", "IsVaalUnique", "HasVaalUniqueMod"})
        item.flags[f] = false;
    return item;
}

QColor toColor(const std::optional<loot::Color>& c, const QColor& fallback) {
    return c ? QColor(qBound(0, c->r, 255), qBound(0, c->g, 255), qBound(0, c->b, 255), qBound(0, c->a, 255)) : fallback;
}

QString text(const std::string& s) { return QString::fromStdString(s); }

// "UnidentifiedItemTier" becomes "unidentified item tier".
QString spoken(const QString& key) {
    QString out;
    for (const QChar c : key) out += c.isUpper() ? (out.isEmpty() ? QString() : u" "_s) + c.toLower() : QString(c);
    return out;
}

QString listed(const std::vector<std::string>& names, std::size_t most) {
    QStringList out;
    for (std::size_t i = 0; i < std::min(names.size(), most); ++i) out << text(names[i]);
    return out.join(u", "_s) + (names.size() > most ? u" and %1 more"_s.arg(names.size() - most) : QString());
}

// Kinds of drops, in the order they are listed. A section of the filter belongs
// to the first one with a word in its title; the rest are gear bases.
struct Kind {
    const char* name;
    const char* words;
};
constexpr Kind kKinds[] = {{"Currency", "currency,gold"}, {"Omens", "omen"}, {"Essences", "essence"}, {"Runes and Soul Cores", "socketable,rune"}, {"Liquid Emotions", "emotion"},
    {"Catalysts", "catalyst"}, {"Maps, tablets and fragments", "map,tablet,fragment,splinter,waystone"}, {"Gems", "gems"}, {"Uniques", "unique"}, {"Jewels and Relics", "jewels,relic"},
    {"Flasks and Charms", "flask,charm"}, {"New items", "unknown"}, {"Gear bases", ""}};
constexpr int kGear = static_cast<int>(std::size(kKinds)) - 1;

int kindOf(const std::string& section) {
    const QString title = QString::fromStdString(section).toLower();
    // Item classes like "Rings" can share a word with a kind, so gear titles go first.
    if (title.contains(u"magic crafting"_s) || title.contains(u"rare - "_s)) return kGear;
    // "Currency - SPECIAL: Omen (ritual)" is about omens, so currency is asked last.
    for (int n = 1; n <= kGear; ++n)
        for (const int k = n % kGear; const QString& word : QString::fromLatin1(kKinds[k].words).split(u','))
            if (title.contains(word)) return k;
    return kGear;
}

std::filesystem::path native(const QString& p) { return std::filesystem::path(p.toStdWString()); }

}  // namespace

FilterStudio::FilterStudio(QObject* parent) : QObject(parent) {
    player_.setAudioOutput(new QAudioOutput(this));
    connect(&player_, &QMediaPlayer::errorOccurred, this, [this] { say(u"That sound could not be played."_s); });
    connect(&Prices::shared(), &Prices::changed, this, &FilterStudio::changed);
    connect(&Prices::shared(), &Prices::updated, this, [this](const QString& problem) {
        if (!problem.isEmpty()) say(problem);
        if (!open()) return;
        if (byValue_ && !edited_) rebuildByValue();
        refresh();
    });

    QString start = QSettings().value(u"filter"_s).toString();
    if (!QFileInfo::exists(start)) {
        const QDir game(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + u"/My Games/Path of Exile 2"_s);
        const auto found = game.entryInfoList({u"*.filter"_s}, QDir::Files, QDir::Time);
        start = found.isEmpty() ? QString() : found.first().absoluteFilePath();
    }
    if (!start.isEmpty()) openPath(start);
}

QString FilterStudio::name() const { return QFileInfo(path_).completeBaseName(); }

void FilterStudio::say(const QString& text) {
    message_ = text;
    emit messageChanged();
}

void FilterStudio::openFile(const QString& name) { openPath(QFileInfo(path_).dir().filePath(name + u".filter"_s)); }

void FilterStudio::openPath(const QString& path) {
    try {
        filter_ = loot::Filter::load(native(path));
    } catch (const std::exception& e) {
        return say(QString::fromUtf8(e.what()));
    }
    path_ = path;
    undo_.clear();
    redo_.clear();
    itemTicks_.clear();
    ruleTicks_.clear();
    item_ = 0;
    edited_ = false;
    byValue_ = false;
    suffix_.clear();
    season_.clear();
    rule_ = 0;
    QSettings().setValue(u"filter"_s, path);
    const QDir dir = QFileInfo(path).dir();
    files_.clear();
    for (const auto& f : dir.entryInfoList({u"*.filter"_s}, QDir::Files, QDir::Time)) files_ << f.completeBaseName();
    const QStringList kinds{u"*.mp3"_s, u"*.wav"_s, u"*.ogg"_s};
    soundFiles_ = dir.entryList(kinds, QDir::Files, QDir::Name);
    // The game needs sounds beside the filter; ones in subfolders are offered
    // too and copied over when the filter is saved.
    library_.clear();
    for (const QString& sub : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
        for (const auto& f : QDir(dir.filePath(sub)).entryInfoList(kinds, QDir::Files, QDir::Name))
            if (!soundFiles_.contains(f.fileName()) && !library_.contains(f.fileName())) library_[f.fileName()] = f.absoluteFilePath();
    QStringList extra = library_.keys();
    extra.sort(Qt::CaseInsensitive);
    soundFiles_ << extra;
    // Sounds added by hand are offered again next time.
    for (const QString& file : QSettings().value(u"sounds"_s).toStringList()) {
        const QFileInfo info(file);
        if (!info.exists() || soundFiles_.contains(info.fileName())) continue;
        library_[info.fileName()] = file;
        soundFiles_ << info.fileName();
    }
    say({});
    refresh();
}

QVariantMap FilterStudio::totals() const {
    const auto& f = byValue_ ? valued_ : filter_;
    const auto shown = std::count_if(f.rules().begin(), f.rules().end(), [](const auto& r) { return r.show; });
    return {{u"shown"_s, static_cast<int>(shown)},
            {u"hidden"_s, static_cast<int>(f.rules().size() - static_cast<std::size_t>(shown))},
            {u"several"_s, static_cast<int>(f.rulesWithSeveralSounds().size())}};
}

void FilterStudio::refresh() {
    const auto& f = byValue_ ? valued_ : filter_;
    drops_.clear();
    dropRules_.clear();
    std::vector<loot::Match> found;
    for (const auto& d : kDrops) found.push_back(f.match(itemFor(d)));

    for (std::size_t i = 0; i < std::size(kDrops); ++i) {
        const auto& m = found[i];
        const auto& s = m.style;
        const QString name = QString::fromLatin1(kDrops[i].name);
        const double worth = price(name);
        // Edit the rule that sets the look, not a later one that only adds to it.
        dropRules_.push_back(m.rules.empty() ? std::nullopt : std::optional(m.rules.back()));

        QStringList notes;
        if (!m.shown) notes << u"Your filter hides this drop."_s;
        if (s.sounds.size() > 1) notes << u"This rule has %1 sounds. It should have one."_s.arg(s.sounds.size());
        for (std::size_t j = 0; j < std::size(kDrops) && !byValue_; ++j) {
            const QString other = QString::fromLatin1(kDrops[j].name);
            const double theirs = price(other);
            if (i == j || worth <= 0 || theirs < worth * 5) continue;
            const auto& t = found[j].style;
            if (s.text == t.text && s.background == t.background) {
                notes.prepend(u"Drops in the same colours as %1, worth %2."_s.arg(other, Prices::text(theirs)));
                break;
            }
            if (!s.sounds.empty() && !t.sounds.empty() && s.sounds[0].file == t.sounds[0].file) {
                notes.prepend(u"Plays the same sound as %1, worth %2."_s.arg(other, Prices::text(theirs)));
                break;
            }
        }
        if (QString::fromLatin1(kDrops[i].itemClass) == "Tablet"_L1)
            notes.prepend(u"Its price depends on the rolls, which a filter cannot judge."_s);
        const int covers = dropRules_.back() ? static_cast<int>(f.values(*dropRules_.back(), "BaseType").size()) : 0;
        const QString own = dropRules_.back() ? text(f.rules()[*dropRules_.back()].only) : QString();
        QStringList members;
        if (dropRules_.back())
            if (const auto items = f.exactItems(*dropRules_.back()); std::find(items.begin(), items.end(), kDrops[i].name) != items.end()) members << name;

        drops_ << QVariantMap{
            {u"name"_s, name}, {u"price"_s, worth}, {u"priceText"_s, Prices::text(worth)}, {u"shown"_s, m.shown},
            {u"text"_s, toColor(s.text, QColor(200, 200, 200))}, {u"border"_s, toColor(s.border, Qt::transparent)},
            {u"background"_s, toColor(s.background, QColor(0, 0, 0, 200))}, {u"size"_s, s.fontSize.value_or(32)},
            {u"beam"_s, m.shown ? QString::fromStdString(s.beam) : QString()}, {u"sounds"_s, static_cast<int>(s.sounds.size())},
            {u"sound"_s, s.sounds.empty() ? QString() : QString::fromStdString(s.sounds[0].file)},
            {u"volume"_s, s.sounds.empty() ? 0 : s.sounds[0].volume}, {u"note"_s, notes.mid(0, 2).join(u' ')},
            {u"covers"_s, covers}, {u"only"_s, own}, {u"members"_s, members}, {u"title"_s, name}};
    }
    rule_ = qBound(0, rule_, qMax(0, static_cast<int>(f.rules().size()) - 1));
    ruleTicks_.removeIf([&](int n) { return n >= static_cast<int>(f.rules().size()); });
    listItems();
    ++revision_;
    refind();
    emit changed();
    emit itemsChanged();
}

void FilterStudio::setIndex(int i) {
    if (i < 0 || i >= drops_.size() || i == index_) return;
    index_ = i;
    emit changed();
}

void FilterStudio::rebuildByValue() {
    valued_ = filter_;
    const auto& prices = Prices::shared().all();
    const double divine = Prices::shared().of(u"Divine Orb"_s);
    const auto names = filter_.exactBaseTypes();
    const std::unordered_set<std::string> known(names.begin(), names.end());

    // Reuse sounds already in the filter, best first.
    const auto soundOf = [&](const char* drop) {
        for (const auto& d : kDrops)
            if (std::string_view(d.name) == drop)
                if (const auto s = filter_.match(itemFor(d)).style.sounds; !s.empty()) return s[0].file;
        return std::string();
    };
    struct Tier {
        const char* title;
        double from;
        std::string sound;
        int volume;
        const char* look;
    };
    const Tier tiers[] = {
        {"under 5 Exalted", 0, "", 0, "\tStackSize <= 4\n\tSetFontSize 32\n\tSetTextColor 196 190 178 255\n\tSetBorderColor 84 80 74 255\n\tSetBackgroundColor 22 21 20 230\n\tDisableDropSound\n"},
        {"5 Exalted or more", 5, soundOf("Divine Orb"), 150, "\tSetFontSize 38\n\tSetTextColor 255 255 255 255\n\tSetBorderColor 130 80 190 255\n\tSetBackgroundColor 62 20 96 255\n\tPlayEffect Blue\n\tMinimapIcon 2 Blue Circle\n"},
        {"a quarter of a Divine or more", divine * 0.25, soundOf("Orb of Annulment"), 240, "\tSetFontSize 42\n\tSetTextColor 255 255 255 255\n\tSetBorderColor 255 255 255 255\n\tSetBackgroundColor 185 0 120 255\n\tPlayEffect Purple\n\tMinimapIcon 1 Purple Diamond\n"},
        {"a Divine or more", divine * 0.95, soundOf("Simulacrum"), 300, "\tSetFontSize 45\n\tSetTextColor 255 0 0 255\n\tSetBorderColor 255 0 0 255\n\tSetBackgroundColor 255 255 255 255\n\tPlayEffect Red\n\tMinimapIcon 0 Red Star\n"}};

    for (std::size_t t = 0; t < std::size(tiers); ++t) {
        std::vector<std::string> members;
        for (auto it = prices.cbegin(); it != prices.cend(); ++it) {
            const auto name = it.key().toStdString();
            const bool above = it.value() >= tiers[t].from;
            const bool below = t + 1 == std::size(tiers) || it.value() < tiers[t + 1].from;
            if (it.value() > 0 && above && below && known.contains(name)) members.push_back(name);
        }
        if (members.empty()) continue;
        std::sort(members.begin(), members.end());
        std::string rule = std::string("Show # Tablet Farming Helper: worth ") + tiers[t].title + "\n\tBaseType ==";
        for (const auto& m : members) rule += " \"" + m + "\"";
        rule += std::string("\n") + tiers[t].look;
        if (!tiers[t].sound.empty())
            rule += "\tCustomAlertSound \"" + tiers[t].sound + "\" " + std::to_string(tiers[t].volume) + "\n";
        valued_.insertFirst(rule);
    }
}

void FilterStudio::setByValue(bool on) {
    if (on == byValue_ || !open()) return;
    undo_.clear();
    redo_.clear();
    if (on) {
        rebuildByValue();
        if (!Prices::shared().live()) updatePrices();
    }
    byValue_ = on;
    refresh();
}

void FilterStudio::rememberForUndo() {
    undo_.push_back({active(), edited_, suffix_, season_});
    if (undo_.size() > 30) undo_.erase(undo_.begin());
    redo_.clear();
}

std::optional<std::size_t> FilterStudio::target() const {
    if (!open()) return std::nullopt;
    if (view_ == 1) return rule_ < static_cast<int>(shownFilter().rules().size()) ? std::optional(static_cast<std::size_t>(rule_)) : std::nullopt;
    return index_ < static_cast<int>(dropRules_.size()) ? dropRules_[static_cast<std::size_t>(index_)] : std::nullopt;
}

QString FilterStudio::ruleTitle(std::size_t rule) const {
    const auto& f = shownFilter();
    if (const auto& only = f.rules()[rule].only; !only.empty()) return text(only);
    if (auto items = f.values(rule, "BaseType"); !items.empty()) {
        // What was searched for comes first.
        if (!find_.isEmpty()) std::ranges::stable_partition(items, [&](const auto& i) { return text(i).contains(find_, Qt::CaseInsensitive); });
        return listed(items, 2);
    }
    if (const auto classes = f.values(rule, "Class"); !classes.empty()) return listed(classes, 2);
    return u"Any item"_s;
}

QString FilterStudio::ruleDetail(std::size_t rule) const {
    QStringList out;
    const auto& f = shownFilter();
    const bool named = !f.values(rule, "BaseType").empty();
    for (const auto& w : f.conditions(rule)) {
        const QString key = text(w[0]);
        const bool op = w.size() > 1 && !w[1].empty() && std::string_view("=<>!").find(w[1][0]) != std::string_view::npos;
        std::vector<std::string> args(w.begin() + (op ? 2 : 1), w.end());
        const QString how = op ? text(w[1]) : QString();
        if (key == "Continue"_L1) out << u"other rules can still apply"_s;
        else if (key == "BaseType"_L1 || key == "AlwaysShow"_L1) continue;
        else if (key == "Class"_L1) { if (named) out << listed(args, 2).toLower(); }
        else if (key == "Rarity"_L1) out << listed(args, 4).toLower() + (how == ">="_L1 ? u" or better"_s : how == "<="_L1 ? u" or lower"_s : QString());
        else if (args.size() == 1 && args[0] == "True") out << spoken(key);
        else if (args.size() == 1 && args[0] == "False") out << u"not "_s + spoken(key);
        else if (key.startsWith("Has"_L1)) out << u"special modifiers"_s;
        else {
            const QString n = listed(args, 1);
            out << spoken(key) + u' ' + (how == ">="_L1 ? n + u" or more"_s : how == "<="_L1 ? n + u" or less"_s : how == ">"_L1 ? u"above "_s + n : how == "<"_L1 ? u"below "_s + n : n);
        }
    }
    return out.join(u", "_s);
}

QVariantMap FilterStudio::ruleRow(int rule) const {
    const auto& f = shownFilter();
    if (rule < 0 || rule >= static_cast<int>(f.rules().size())) return {};
    const auto n = static_cast<std::size_t>(rule);
    const auto s = f.style(n);
    const auto& r = f.rules()[n];
    return {{u"title"_s, ruleTitle(n)}, {u"detail"_s, ruleDetail(n)}, {u"section"_s, r.only.empty() ? text(r.section) : u"Made for one item"_s}, {u"shown"_s, r.show}, {u"ticked"_s, ruleTicks_.contains(rule)},
            {u"text"_s, toColor(s.text, QColor(200, 200, 200))}, {u"border"_s, toColor(s.border, Qt::transparent)}, {u"background"_s, toColor(s.background, QColor(0, 0, 0, 200))},
            {u"beam"_s, text(s.beam)}, {u"sound"_s, s.sounds.empty() ? QString() : text(s.sounds[0].file)}, {u"sounds"_s, static_cast<int>(s.sounds.size())}};
}

QVariantMap FilterStudio::ruleLook(int rule) const {
    auto out = ruleRow(rule);
    if (out.isEmpty()) return out;
    const auto& f = shownFilter();
    const auto n = static_cast<std::size_t>(rule);
    const auto s = f.style(n);
    QStringList members;
    for (const auto& i : f.exactItems(n)) members << text(i);
    members.sort(Qt::CaseInsensitive);
    out[u"name"_s] = out[u"title"_s];
    out[u"size"_s] = s.fontSize.value_or(32);
    out[u"volume"_s] = s.sounds.empty() ? 0 : s.sounds[0].volume;
    out[u"members"_s] = members;
    // The one item the search is about, if it is clear.
    const QStringList close = find_.isEmpty() ? QStringList() : members.filter(find_, Qt::CaseInsensitive);
    const qsizetype exact = close.indexOf(find_, 0, Qt::CaseInsensitive);
    out[u"hit"_s] = exact >= 0 ? close[exact] : close.size() == 1 ? close[0] : QString();
    out[u"covers"_s] = members.size();
    out[u"only"_s] = text(f.rules()[n].only);
    QStringList notes;
    if (const QString detail = out[u"detail"_s].toString(); !detail.isEmpty()) notes << detail.left(1).toUpper() + detail.mid(1) + u'.';
    if (s.sounds.size() > 1) notes << u"This rule has %1 sounds. It should have one."_s.arg(s.sounds.size());
    out[u"note"_s] = notes.join(u' ');
    return out;
}

void FilterStudio::refind() {
    const auto& f = shownFilter();
    QList<int> rows;
    for (std::size_t n = 0; n < f.rules().size(); ++n) {
        const auto has = [&](const QString& t) { return t.contains(find_, Qt::CaseInsensitive); };
        const auto names = [&](const char* key) { return std::ranges::any_of(f.values(n, key), [&](const auto& v) { return has(text(v)); }); };
        if (find_.isEmpty() || names("BaseType") || names("Class") || has(text(f.rules()[n].section)) || has(ruleDetail(n))) rows << static_cast<int>(n);
    }
    if (rows == shownRules_) return;
    shownRules_ = rows;
    emit rowsChanged();
}

void FilterStudio::setFind(const QString& t) {
    if (t.trimmed() == find_) return;
    find_ = t.trimmed();
    refind();
    refindItems();
    ++revision_;
    emit changed();
    emit itemsChanged();
    if (!shownRules_.isEmpty() && !shownRules_.contains(rule_)) setRule(shownRules_.first());
}

void FilterStudio::setView(int v) {
    if (v == view_ || v < 0 || v > 4) return;
    view_ = v;
    say({});
    emit changed();
}

void FilterStudio::setRule(int r) {
    if (r < 0 || r >= static_cast<int>(shownFilter().rules().size()) || r == rule_) return;
    rule_ = r;
    ruleTicks_.clear();
    emit changed();
}

void FilterStudio::setShown(bool shown) {
    rememberForUndo();
    edit([&](loot::Filter& f, std::size_t r) { f.setShown(r, shown); });
}

void FilterStudio::setColor(const QString& which, const QColor& c) {
    const char* key = which == "text"_L1 ? "SetTextColor" : which == "border"_L1 ? "SetBorderColor" : "SetBackgroundColor";
    edit([&](loot::Filter& f, std::size_t r) { f.setColor(r, key, {c.red(), c.green(), c.blue(), 255}); });
}

void FilterStudio::giveOwnRule(const QString& item) {
    rememberForUndo();
    // The new rule takes the old one's number, so it stays selected.
    edit([&](loot::Filter& f, std::size_t r) { f.splitOut(r, item.toStdString()); });
    if (message_.isEmpty()) say(u"%1 now has a rule of its own."_s.arg(item));
}

QVariantList FilterStudio::sounds() const {
    if (!open()) return {};
    const QDir dir = QFileInfo(path_).dir();
    std::vector<std::pair<std::size_t, QString>> files;
    for (const auto& [file, rules] : shownFilter().soundFiles()) files.emplace_back(rules, text(file));
    std::ranges::stable_sort(files, std::ranges::greater{}, &std::pair<std::size_t, QString>::first);
    QVariantList out;
    for (const auto& [rules, file] : files)
        out << QVariantMap{{u"file"_s, file}, {u"rules"_s, static_cast<int>(rules)}, {u"missing"_s, soundPath(file).isEmpty()}, {u"elsewhere"_s, !QFileInfo::exists(dir.filePath(file)) && library_.contains(file)}};
    return out;
}

QString FilterStudio::soundPath(const QString& file) const {
    const QString beside = QFileInfo(path_).dir().filePath(file);
    return QFileInfo::exists(beside) ? beside : library_.value(file);
}

void FilterStudio::replaceSound(const QString& from, const QString& to) {
    if (!open() || to.isEmpty() || from == to) return;
    rememberForUndo();
    std::size_t n = 0;
    try {
        n = active().replaceSoundFile(from.toStdString(), to.toStdString());
    } catch (const std::exception& e) {
        return say(QString::fromUtf8(e.what()));
    }
    edited_ = edited_ || n > 0;
    refresh();
    say(u"Replaced in %1 places."_s.arg(n));
}

void FilterStudio::setAllVolumes(int volume) {
    if (!open()) return;
    active().setAllVolumes(volume);
    edited_ = true;
    refresh();
    say(u"Every sound now plays at %1."_s.arg(volume));
}

void FilterStudio::bringLook(const QString& from, bool sounds, bool colors, bool beams, bool visibility) {
    if (!open() || from == name()) return;
    loot::Filter old;
    try {
        old = loot::Filter::load(native(QFileInfo(path_).dir().filePath(from + u".filter"_s)));
    } catch (const std::exception& e) {
        return say(QString::fromUtf8(e.what()));
    }
    setByValue(false);
    rememberForUndo();
    const auto done = filter_.carryLook(old, {sounds, colors, beams, visibility, true});
    edited_ = true;
    suffix_ = u"my look"_s;
    season_ = {QVariantList{u"Rules that took your look"_s, static_cast<int>(done.rules)}, QVariantList{u"Rules made for single items"_s, static_cast<int>(done.ownRules)},
               QVariantList{u"New rules, left as they are"_s, static_cast<int>(done.fresh.size())}, QVariantList{u"Old rules that no longer exist"_s, static_cast<int>(done.gone.size())}};
    refresh();
    say(u"Done. Save to keep it."_s);
}

template <class F> void FilterStudio::edit(F&& change) {
    if (!open()) return;
    auto& f = active();
    int done = 0;
    try {
        if (view_ == 4) {
            // Which of the wanted items each rule names.
            std::map<std::size_t, std::vector<std::string>> wanted;
            const auto items = targetItems();
            for (const int i : items)
                for (const auto rule : items_[static_cast<std::size_t>(i)].rules) wanted[rule].push_back(items_[static_cast<std::size_t>(i)].name.toStdString());
            // From the last rule up, because a new rule moves the ones after it.
            for (auto it = wanted.rbegin(); it != wanted.rend(); ++it) {
                // Rules that hide the item at low levels, or for bad rolls, stay as they are.
                const bool decides = std::ranges::any_of(items, [&](int i) { return items_[static_cast<std::size_t>(i)].rule == it->first; });
                if (!f.rules()[it->first].show && !decides) continue;
                auto rule = it->first;
                if (f.exactItems(rule).size() <= it->second.size()) {
                    change(f, rule);
                    continue;
                }
                // The others in the rule keep their look.
                for (const auto& name : it->second) {
                    f.splitOut(rule, name);
                    change(f, rule);
                    ++rule;
                }
            }
            done = static_cast<int>(items.size());
        } else if (view_ == 1 && !ruleTicks_.isEmpty()) {
            for (const int n : ruleTicks_) change(f, static_cast<std::size_t>(n));
            done = static_cast<int>(ruleTicks_.size());
        } else if (const auto rule = target()) {
            change(f, *rule);
        } else {
            return;
        }
    } catch (const std::exception& e) {
        refresh();
        return say(QString::fromUtf8(e.what()));
    }
    edited_ = true;
    say(done > 1 ? (view_ == 4 ? u"Changed %1 items."_s : u"Changed %1 groups."_s).arg(done) : QString());
    refresh();
}

QString FilterStudio::itemKey(int n) const {
    const auto& e = items_[static_cast<std::size_t>(n)];
    return QString::number(e.kind) + u'|' + e.name;
}

QList<int> FilterStudio::targetItems() const {
    QList<int> out;
    if (itemTicks_.isEmpty()) {
        if (item_ < itemCount()) out << item_;
    } else {
        for (int i = 0; i < itemCount(); ++i)
            if (itemTicks_.contains(itemKey(i))) out << i;
    }
    return out;
}

void FilterStudio::listItems() {
    const auto& f = shownFilter();
    const QString current = item_ < itemCount() ? itemKey(item_) : QString();
    std::map<std::pair<int, std::string>, Entry> all;
    for (std::size_t n = 0; n < f.rules().size(); ++n) {
        const auto names = f.exactItems(n);
        if (names.empty()) continue;
        const int kind = kindOf(f.rules()[n].section);
        for (const auto& name : names) {
            auto& entry = all[{kind, name}];
            entry.name = text(name);
            entry.kind = kind;
            if (entry.rules.empty() || entry.rules.back() != n) entry.rules.push_back(n);
        }
    }
    // The first rule that fits decides. Rules for big stacks, low levels and so on
    // do not fit a plain drop, so the look of an item comes from the first other one.
    std::vector<bool> special(f.rules().size());
    for (std::size_t n = 0; n < special.size(); ++n)
        special[n] = std::ranges::any_of(f.conditions(n), [](const auto& w) {
            return (w[0] == "StackSize" && w.size() > 2 && w[1] != "<=" && w[2] != "1") || w[0] == "Continue" || (w[0] == "AreaLevel" && w.size() > 2 && w[1].starts_with('<'));
        });
    items_.clear();
    kindNames_.clear();
    std::vector<bool> used(std::size(kKinds));
    item_ = 0;
    for (auto& [key, entry] : all) {
        entry.rule = entry.rules.back();
        for (const auto n : entry.rules)
            if (!special[n]) {
                entry.rule = n;
                break;
            }
        used[static_cast<std::size_t>(entry.kind)] = true;
        items_.push_back(std::move(entry));
        if (itemKey(itemCount() - 1) == current) item_ = itemCount() - 1;
    }
    for (std::size_t k = 0; k < used.size(); ++k)
        if (used[k]) kindNames_ << QString::fromLatin1(kKinds[k].name);
    refindItems();
}

QStringList FilterStudio::kinds() const { return QStringList{u"All drops except gear bases"_s} + kindNames_; }

void FilterStudio::refindItems() {
    shownItems_.clear();
    const auto& f = shownFilter();
    const QString wanted = kind_ > 0 ? kindNames_.value(kind_ - 1) : QString();
    for (int i = 0; i < itemCount(); ++i) {
        const auto& e = items_[static_cast<std::size_t>(i)];
        // A search looks everywhere unless one kind was chosen.
        if (wanted.isEmpty() ? e.kind == kGear && find_.isEmpty() : wanted != QLatin1StringView(kKinds[e.kind].name)) continue;
        if (!find_.isEmpty() && !e.name.contains(find_, Qt::CaseInsensitive)) continue;
        if (only_ > 0) {
            const auto& rule = f.rules()[e.rule];
            const bool sounds = only_ < 3 && !f.style(e.rule).sounds.empty();
            if ((only_ == 1 && (!sounds || !rule.show)) || (only_ == 2 && (sounds || !rule.show)) || (only_ == 3 && rule.show) || (only_ == 4 && rule.only.empty())) continue;
        }
        shownItems_ << i;
    }
    if (byWorth_)
        std::ranges::stable_sort(shownItems_, [&](int a, int b) {
            const auto& x = items_[static_cast<std::size_t>(a)];
            const auto& y = items_[static_cast<std::size_t>(b)];
            return x.kind != y.kind ? x.kind < y.kind : worth(x) > worth(y);
        });
}

// The price of a base says nothing about the unique or rare made of it.
double FilterStudio::worth(const Entry& e) const { return e.kind == 8 || e.kind == kGear ? 0 : price(e.name); }

void FilterStudio::setByWorth(bool on) {
    byWorth_ = on;
    if (on && !Prices::shared().live()) updatePrices();
    refindItems();
    emit itemsChanged();
}

void FilterStudio::setKind(int k) {
    if (k == kind_ || k < 0 || k > kindNames_.size()) return;
    kind_ = k;
    refindItems();
    emit itemsChanged();
}

void FilterStudio::setOnly(int o) {
    if (o == only_ || o < 0 || o > 4) return;
    only_ = o;
    refindItems();
    emit itemsChanged();
}

QVariantMap FilterStudio::itemRow(int n) const {
    if (n < 0 || n >= itemCount()) return {};
    const auto& e = items_[static_cast<std::size_t>(n)];
    const auto& f = shownFilter();
    const auto s = f.style(e.rule);
    const auto& r = f.rules()[e.rule];
    const double worth = this->worth(e);
    return {{u"name"_s, e.name}, {u"title"_s, e.name}, {u"kind"_s, QString::fromLatin1(kKinds[e.kind].name)}, {u"shown"_s, r.show},
            {u"text"_s, toColor(s.text, QColor(200, 200, 200))}, {u"border"_s, toColor(s.border, Qt::transparent)}, {u"background"_s, toColor(s.background, QColor(0, 0, 0, 200))},
            {u"size"_s, s.fontSize.value_or(32)}, {u"beam"_s, text(s.beam)}, {u"sounds"_s, static_cast<int>(s.sounds.size())},
            {u"sound"_s, s.sounds.empty() ? QString() : text(s.sounds.back().file)}, {u"volume"_s, s.sounds.empty() ? 0 : s.sounds.back().volume},
            {u"price"_s, worth}, {u"priceText"_s, Prices::text(worth)}, {u"only"_s, text(r.only)}, {u"ticked"_s, itemTicks_.contains(itemKey(n))},
            {u"shares"_s, static_cast<int>(f.exactItems(e.rule).size()) - 1}, {u"places"_s, static_cast<int>(e.rules.size())}};
}

QVariantMap FilterStudio::selected() const {
    if (view_ == 1) {
        auto look = ruleLook(rule_);
        if (ruleTicks_.size() > 1) look[u"name"_s] = u"%1 groups"_s.arg(ruleTicks_.size());
        return look;
    }
    if (view_ != 4) return drops_.value(index_).toMap();
    const auto targets = targetItems();
    if (targets.isEmpty()) return {};
    auto look = itemRow(targets.contains(item_) ? item_ : targets.first());
    if (targets.size() > 1) {
        look[u"name"_s] = u"%1 items"_s.arg(targets.size());
        look[u"note"_s] = u"Whatever you change here applies to all of them. Everything else stays as it is."_s;
        look[u"priceText"_s] = QString();
        look[u"only"_s] = QString();
    } else {
        QStringList notes;
        if (const int others = look[u"shares"_s].toInt(); others > 0) notes << u"Shares its look with %1 other %2. Changes here are for %3 alone."_s.arg(others).arg(others == 1 ? u"item"_s : u"items"_s, look[u"name"_s].toString());
        if (look[u"places"_s].toInt() > 1) notes << u"Your filter treats it in %1 ways, for example for big stacks. A change goes to all that show it."_s.arg(look[u"places"_s].toInt());
        if (look[u"sounds"_s].toInt() > 1) notes << u"It has %1 sounds and should have one."_s.arg(look[u"sounds"_s].toInt());
        look[u"note"_s] = notes.join(u' ');
    }
    look[u"covers"_s] = 0;
    return look;
}

void FilterStudio::choose(int n) {
    if (view_ == 1) {
        ruleTicks_.clear();
        setRule(n);
    } else if (n >= 0 && n < itemCount()) {
        item_ = n;
        itemTicks_.clear();
    }
    ++revision_;
    say({});
    emit changed();
}

void FilterStudio::tick(int n) {
    if (view_ == 1) {
        if (!ruleTicks_.remove(n)) ruleTicks_ << n;
        if (ruleTicks_.contains(n)) rule_ = n;
    } else if (n >= 0 && n < itemCount()) {
        const QString key = itemKey(n);
        if (!itemTicks_.remove(key)) {
            itemTicks_ << key;
            item_ = n;
        }
    }
    ++revision_;
    emit changed();
}

void FilterStudio::tickShown(const QString& kind) {
    if (view_ == 1) {
        for (const int n : shownRules_)
            if (kind.isEmpty() || text(shownFilter().rules()[static_cast<std::size_t>(n)].section) == kind) ruleTicks_ << n;
    } else {
        for (const int n : shownItems_)
            if (kind.isEmpty() || kind == QLatin1StringView(kKinds[items_[static_cast<std::size_t>(n)].kind].name)) {
                if (itemTicks_.isEmpty()) item_ = n;
                itemTicks_ << itemKey(n);
            }
    }
    ++revision_;
    emit changed();
}

void FilterStudio::untick() {
    (view_ == 1 ? ruleTicks_.clear() : itemTicks_.clear());
    ++revision_;
    emit changed();
}

QString FilterStudio::addSounds(const QList<QUrl>& files) {
    QString first;
    QStringList kept = QSettings().value(u"sounds"_s).toStringList();
    const QDir dir = QFileInfo(path_).dir();
    for (const QUrl& url : files) {
        const QFileInfo info(url.toLocalFile());
        if (!info.isFile() || !QStringList{u"mp3"_s, u"wav"_s, u"ogg"_s}.contains(info.suffix().toLower())) continue;
        const QString name = info.fileName();
        const QString known = soundPath(name);
        // The game finds a sound by its name, so two different ones cannot share it.
        if (!known.isEmpty() && QFileInfo(known) != info && QFileInfo(known).size() != info.size()) {
            say(u"You already have another sound called \"%1\". Rename the new file first."_s.arg(name));
            continue;
        }
        if (known.isEmpty()) {
            library_[name] = info.absoluteFilePath();
            soundFiles_ << name;
            if (!kept.contains(info.absoluteFilePath())) kept << info.absoluteFilePath();
        }
        if (first.isEmpty()) first = name;
    }
    QSettings().setValue(u"sounds"_s, kept);
    if (first.isEmpty() && message_.isEmpty()) say(u"Only mp3, wav and ogg files can be used."_s);
    emit changed();
    return first;
}

void FilterStudio::reset(std::vector<Snapshot>& from, std::vector<Snapshot>& to, const QString& said) {
    if (from.empty()) return;
    to.push_back({active(), edited_, suffix_, season_});
    active() = from.back().filter;
    edited_ = from.back().edited;
    suffix_ = from.back().suffix;
    season_ = from.back().season;
    from.pop_back();
    say(said);
    refresh();
}

void FilterStudio::undo() { reset(undo_, redo_, u"Undone."_s); }
void FilterStudio::redo() { reset(redo_, undo_, u"Done again."_s); }

void FilterStudio::setVolume(int volume) {
    // Each keeps its own sound.
    edit([&](loot::Filter& f, std::size_t r) {
        if (const auto sounds = f.style(r).sounds; !sounds.empty()) f.setSound(r, {sounds.back().file, volume});
    });
}

void FilterStudio::setSize(int size) {
    edit([&](loot::Filter& f, std::size_t r) { f.setFontSize(r, size); });
}

void FilterStudio::setBeam(const QString& color) {
    rememberForUndo();
    edit([&](loot::Filter& f, std::size_t r) { f.setBeam(r, color.toStdString()); });
}

void FilterStudio::setSound(const QString& file) {
    rememberForUndo();
    const int volume = selected()[u"volume"_s].toInt();
    edit([&](loot::Filter& f, std::size_t r) {
        if (file.isEmpty()) f.removeSounds(r);
        else f.setSound(r, {file.toStdString(), volume > 0 ? volume : 300});
    });
}

void FilterStudio::keepOneLook(bool first) {
    if (!open()) return;
    rememberForUndo();
    const auto n = active().keepOneLookPerRule(first ? loot::Keep::First : loot::Keep::Last);
    edited_ = edited_ || n > 0;
    refresh();
    say(u"%1 rules cleaned up. Save to keep the change."_s.arg(n));
}

void FilterStudio::playSound() {
    const auto s = selected();
    playFile(s[u"sound"_s].toString(), s[u"volume"_s].toInt());
}

void FilterStudio::playFile(const QString& file, int volume) {
    if (file.isEmpty()) return;
    const QString path = soundPath(file.section(u';', 0, 0));
    if (path.isEmpty()) return say(u"That sound file is missing from your filter folder."_s);
    player_.stop();
    player_.setSource(QUrl::fromLocalFile(path));
    player_.audioOutput()->setVolume(static_cast<float>(volume) / 300.0f);
    player_.play();
}

QString FilterStudio::priceNote() const { return Prices::shared().note(); }
bool FilterStudio::pricesBusy() const { return Prices::shared().busy(); }
double FilterStudio::price(const QString& item) const { return Prices::shared().of(item); }
void FilterStudio::updatePrices() { Prices::shared().update(); }

void FilterStudio::rememberOurs(const QString& path) {
    QStringList ours = QSettings().value(u"filters"_s).toStringList();
    if (!ours.contains(path, Qt::CaseInsensitive)) QSettings().setValue(u"filters"_s, ours << path);
}

bool FilterStudio::ours() const { return open() && QFileInfo::exists(path_) && QSettings().value(u"filters"_s).toStringList().contains(path_, Qt::CaseInsensitive); }

// Copies the sounds the filter needs beside it; returns how many.
int FilterStudio::bringSounds() const {
    const QDir dir = QFileInfo(path_).dir();
    int copied = 0;
    for (const auto& [file, rules] : shownFilter().soundFiles())
        // QFile::copy never replaces a file.
        if (const QString sound = text(file); library_.contains(sound) && !QFileInfo::exists(dir.filePath(sound))) copied += QFile::copy(library_[sound], dir.filePath(sound));
    return copied;
}

void FilterStudio::save() {
    if (!open()) return;
    if (!ours() || byValue_) return saveCopy();
    const QFileInfo info(path_);
    const QDir dir = info.dir();
    const QString folder = info.completeBaseName() + u"_backups"_s;
    dir.mkpath(folder);
    try {
        filter_.saveOver(native(path_), native(dir.filePath(folder + u'/' + info.completeBaseName() + QDateTime::currentDateTime().toString(u" yyyy-MM-dd HH.mm.ss.zzz"_s) + u".filter"_s)));
    } catch (const std::exception&) {
        return say(u"The filter could not be saved. Is the folder read-only?"_s);
    }
    edited_ = false;
    const int copied = bringSounds();
    say(u"Saved."_s + (copied ? u" %1 sounds were copied beside it."_s.arg(copied) : QString()) + u" In the game, press the reload button beside the filter."_s);
    emit changed();
}

void FilterStudio::saveCopy() {
    if (!open()) return;
    const QDir dir = QFileInfo(path_).dir();
    // "Name - edited" stays that when it is copied again.
    static const QRegularExpression added(u" - (?:edited|by value|my look)(?: \\d+)?$"_s);
    const QString base = name().remove(added) + (byValue_ ? u" - by value"_s : u" - "_s + (suffix_.isEmpty() ? u"edited"_s : suffix_));
    for (int n = 1; n < 1000; ++n) {
        const QString title = n == 1 ? base : base + u" %1"_s.arg(n);
        const QString path = dir.filePath(title + u".filter"_s);
        if (QFileInfo::exists(path)) continue;
        try {
            active().saveAsNew(native(path));
        } catch (const std::exception& e) {
            return say(QString::fromUtf8(e.what()));
        }
        // Go on with the copy, so the next save updates it.
        if (byValue_) filter_ = valued_;
        byValue_ = false;
        path_ = path;
        rememberOurs(path);
        QSettings().setValue(u"filter"_s, path);
        edited_ = false;
        files_.prepend(title);
        const int copied = bringSounds();
        refresh();
        say(u"Saved as \"%1\", which is open now."_s.arg(title) + (copied ? u" %1 sounds were copied beside it."_s.arg(copied) : QString()) + u" Pick it in the game under Options, Game."_s);
        return;
    }
}
