// Run with no arguments for the built-in checks. Pass a .filter file to also
// check it: the file is only read, and test output goes to the temp folder.
#include "loot_filter.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <stdexcept>

using namespace loot;
namespace {

int passed = 0, failed = 0;

void check(const char* name, bool ok) {
    ok ? ++passed : ++failed;
    if (!ok) std::printf("FAIL: %s\n", name);
}

bool throws(const std::function<void()>& f) {
    try { f(); } catch (const std::exception&) { return true; }
    return false;
}

constexpr const char* kSample =
    "# Header comment\r\n"
    "Show # $type->deco $tier->any\r\n"
    "\tRarity Unique\r\n"
    "\tSetFontSize 40\r\n"
    "\tContinue\r\n"
    "\r\n"
    "Show # %H5 $type->currency $tier->s !apex\r\n"
    "\tBaseType == \"Divine Orb\" \"Mirror of Kalandra\"\r\n"
    "\tSetFontSize 45\r\n"
    "\tSetTextColor 255 0 0 255\r\n"
    "\tSetBackgroundColor 255 255 255\r\n"
    "\tPlayEffect Red\r\n"
    "\tMinimapIcon 0 Red Star\r\n"
    "CustomAlertSound \"a.mp3\" 300\r\n"
    "\tCustomAlertSound \"b #2.mp3\" 100\r\n"
    "\r\n"
    "#Show # switched off\r\n"
    "#\tBaseType == \"Regal Orb\"\r\n"
    "\r\n"
    "Show # $type->waystones $tier->high\r\n"
    "\tWaystoneTier >= 15\r\n"
    "\tClass == \"Waystones\"\r\n"
    "\tPlayEffect Yellow Temp\r\n"
    "\r\n"
    "Hide\r\n"
    "\tClass \"Currency\"";

void sampleChecks() {
    const auto original = Filter::parse(kSample);
    check("unchanged file is byte for byte the same", original.text() == kSample);
    check("commented-out rules are not rules", original.rules().size() == 4);
    check("tags are read", original.rules()[1].type == "currency" && original.rules()[1].tier == "s");
    check("hide is read", !original.rules()[3].show);

    const auto s = original.style(1);
    check("colours are read", s.text == Color{255, 0, 0, 255} && s.background == Color{255, 255, 255, 255});
    check("size, beam and icon are read", s.fontSize == 45 && s.beam == "Red" && s.mapIcon == "0 Red Star");
    check("a # inside quotes is part of the name",
          s.sounds == std::vector<Sound>{{"a.mp3", 300}, {"b #2.mp3", 100}});
    check("temporary beams are read", original.style(2).beamTemporary);

    auto f = original;
    f.setSound(1, {"new.mp3", 900});
    check("a new sound replaces every old one, volume is capped",
          f.style(1).sounds == std::vector<Sound>{{"new.mp3", 300}});
    check("other rules are untouched", f.style(0).fontSize == 40 && f.rules().size() == 4);
    f.setSound(2, {"way.mp3", 50});
    check("a sound can be added where there was none", f.style(2).sounds.size() == 1);
    check("the added line stays inside its rule", f.rules()[3].begin == f.rules()[2].end && f.style(3).sounds.empty());
    f.removeSounds(1);
    check("sounds can be removed", f.style(1).sounds.empty() && f.style(1).beam == "Red");
    f.setBeam(1, "");
    check("beams can be removed", f.style(1).beam.empty());
    f.setBeam(3, "Blue");
    check("editing the last line of a file without a final newline works",
          f.style(3).beam == "Blue" && f.values(3, "Class") == std::vector<std::string>{"Currency"});
    f.setFontSize(1, 99);
    check("label size stays in the game's range", f.style(1).fontSize == 45);
    f.setColor(1, "SetTextColor", {1, 2, 3, 4});
    check("colours can be changed", f.style(1).text == Color{1, 2, 3, 4});
    check("a quote in a sound name is refused", throws([&] { f.setSound(1, {"a\" b.mp3", 1}); }));
    check("an unknown colour setting is refused", throws([&] { f.setColor(1, "Nope", {}); }));

    auto first = original, last = original;
    check("one rule has several sounds", first.keepOneLookPerRule(Keep::First) == 1);
    last.keepOneLookPerRule(Keep::Last);
    check("clean-up can keep the first sound", first.style(1).sounds == std::vector<Sound>{{"a.mp3", 300}});
    check("clean-up can keep the last sound", last.style(1).sounds == std::vector<Sound>{{"b #2.mp3", 100}});
    check("clean-up twice changes nothing more", first.keepOneLookPerRule(Keep::First) == 0);

    const auto divine = original.match({"Divine Orb", "Stackable Currency", "Normal", {}, {}});
    check("a Divine Orb finds its rule", divine.shown && divine.rules == std::vector<std::size_t>{1});
    const auto regal = original.match({"Regal Orb", "Stackable Currency", "Normal", {}, {}});
    check("a Regal Orb falls through to the hide rule", !regal.shown);
    const auto way = original.match({"Waystone", "Waystones", "Unique", {{"WaystoneTier", 16}}, {}});
    check("Continue adds a style and carries on",
          way.rules == std::vector<std::size_t>{0, 2} && way.style.fontSize == 40 && way.style.beam == "Yellow");
    check("a rule needing unknown facts is reported, not guessed",
          original.match({"Waystone", "Waystones", "Rare", {}, {}}).undecided == std::vector<std::string>{"WaystoneTier"});

    auto top = original;
    top.insertFirst("Show # mine\n\tBaseType == \"Divine Orb\"\n\tSetFontSize 30\n");
    check("an added rule wins and keeps the file's line endings",
          top.match({"Divine Orb", "Stackable Currency", "Normal", {}, {}}).style.fontSize == 30 &&
              top.text().find("SetFontSize 30\r\n\r\nShow") != std::string::npos && top.rules().size() == 5);
    check("exact names are listed once", original.exactBaseTypes() == std::vector<std::string>{"Divine Orb", "Mirror of Kalandra"});

    const auto path = std::filesystem::temp_directory_path() / "farming_helper_test.filter";
    std::filesystem::remove(path);
    f.saveAsNew(path);
    check("a saved filter reads back the same", Filter::load(path).text() == f.text());
    check("saving never replaces a file", throws([&] { original.saveAsNew(path); }) && Filter::load(path).text() == f.text());
    std::filesystem::remove(path);
}

void fileChecks(const char* name) {
    const auto f = Filter::load(name);
    std::size_t shown = 0;
    for (const auto& r : f.rules()) shown += r.show;
    std::printf("%zu rules: %zu show, %zu hide, %zu with several sounds\n", f.rules().size(), shown,
                f.rules().size() - shown, f.rulesWithSeveralSounds().size());
    check("real file: text() matches a second parse", Filter::parse(f.text()).text() == f.text());
    const auto before = std::chrono::steady_clock::now();
    for (int i = 0; i < 9; ++i) f.match({"Simulacrum", "Map Fragments", "Normal", {{"AreaLevel", 80}}, {}});
    std::printf("nine drops matched in %lld ms\n", static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - before).count()));
    check("real file: size on disk matches", f.text().size() == std::filesystem::file_size(name));

    auto g = f;
    g.keepOneLookPerRule(Keep::Last);
    check("real file: clean-up leaves no doubled sounds", g.rulesWithSeveralSounds().empty());
    bool same = g.rules().size() == f.rules().size();
    for (std::size_t i = 0; same && i < f.rules().size(); ++i) {
        const auto a = f.style(i), b = g.style(i);
        same = a.text == b.text && a.background == b.background && a.fontSize == b.fontSize &&
               a.beam == b.beam && a.mapIcon == b.mapIcon && f.rules()[i].tier == g.rules()[i].tier &&
               a.sounds.empty() == b.sounds.empty() && (a.sounds.empty() || a.sounds.back() == b.sounds[0]);
    }
    check("real file: keeping the last look changes nothing but extra sounds", same);

    const struct { const char *base, *cls; std::map<std::string, double> n; } drops[] = {
        {"Divine Orb", "Stackable Currency", {}}, {"Exalted Orb", "Stackable Currency", {}},
        {"Chaos Orb", "Stackable Currency", {}}, {"Regal Orb", "Stackable Currency", {}},
        {"Orb of Annulment", "Stackable Currency", {}}, {"Omen of Whittling", "Omen", {}},
        {"Simulacrum", "Map Fragments", {}}, {"Irradiated Tablet", "Tablet", {}},
        {"Waystone (Tier 16)", "Waystones", {{"WaystoneTier", 16}}}};
    for (const auto& d : drops) {
        Item item{d.base, d.cls, "Normal", d.n, {{"Corrupted", false}, {"Mirrored", false}, {"Identified", false}, {"TwiceCorrupted", false}, {"AnyEnchantment", false}, {"IsVaalUnique", false}, {"HasVaalUniqueMod", false}}};
        item.numbers.insert({{"AreaLevel", 80}, {"ItemLevel", 80}, {"StackSize", 1}, {"Quality", 0}, {"Sockets", 0}});
        const auto m = f.match(item);
        const auto& r = m.rules.empty() ? Filter::Rule{} : f.rules()[m.rules.back()];
        const auto bg = m.style.background.value_or(Color{});
        std::printf("  %-20s %s %s %s | bg %d,%d,%d | beam %s | size %d | %zu sound(s)\n", d.base,
                    m.shown ? "shown" : "hidden", r.type.c_str(), r.tier.c_str(), bg.r, bg.g, bg.b,
                    m.style.beam.c_str(), m.style.fontSize.value_or(0), m.style.sounds.size());
        check("real file: drop finds a rule", !m.rules.empty());
    }
}

void toolChecks() {
    const auto base = Filter::parse(
        "# [[1100]] Currency\r\n#   [1101] Regular\r\n"
        "Show # %H7 $type->currency $tier->a !x\r\n\tClass == \"Stackable Currency\"\r\n\tStackSize >= 1\r\n\tBaseType == \"Divine Orb\" \"Chaos Orb\"\r\n\tSetTextColor 1 2 3 255\r\n\tPlayEffect Red\r\nCustomAlertSound \"old.mp3\" 300\r\n\r\n"
        "# [[1200]] Gold\r\nHide # $type->gold $tier->any\r\n\tClass == \"Coin\"\r\n\tCustomAlertSound \"old.mp3;two.mp3\"\r\n");
    check("rules know their section", base.rules()[0].section == "Currency: Regular" && base.rules()[1].section == "Gold");
    check("conditions leave out the look", base.conditions(0).size() == 3 && base.conditions(0)[1][0] == "StackSize");
    check("a sound without a volume has the game's default", base.style(1).sounds[0].volume == 100);

    auto f = base;
    f.setShown(1, true);
    check("a hidden rule can be shown", f.rules()[1].show && f.text().find("Show # $type->gold $tier->any") != std::string::npos);
    f.setShown(1, false);
    check("showing and hiding again changes nothing", f.text() == base.text());

    f.splitOut(0, "Chaos Orb");
    check("an item gets a rule of its own", f.rules().size() == 3 && f.rules()[0].only == "Chaos Orb" && f.exactItems(0) == std::vector<std::string>{"Chaos Orb"});
    check("with the same conditions and look", f.conditions(0).size() == 3 && f.style(0).beam == "Red" && f.style(0).sounds == base.style(0).sounds);
    f.setBeam(0, "Blue");
    const auto drop = [](const char* n) { return Item{n, "Stackable Currency", "Normal", {{"StackSize", 1}}, {}}; };
    check("changing it leaves the others alone", f.match(drop("Chaos Orb")).style.beam == "Blue" && f.match(drop("Divine Orb")).style.beam == "Red");
    check("the rest of the file is untouched", f.text().ends_with(base.text().substr(base.text().find("Show"))));
    check("only listed items can be split out", throws([&] { f.splitOut(1, "Mirror of Kalandra"); }));

    check("sound files are counted by rule", base.soundFiles() == std::map<std::string, std::size_t>{{"old.mp3", 2}, {"two.mp3", 1}});
    auto s = base;
    check("a sound can be replaced everywhere", s.replaceSoundFile("old.mp3", "new.mp3") == 2 && s.soundFiles() == std::map<std::string, std::size_t>{{"new.mp3", 2}, {"two.mp3", 1}});
    check("replacing keeps the volume", s.style(0).sounds[0] == Sound{"new.mp3", 300});
    check("all volumes can be set", s.setAllVolumes(150) == 2 && s.style(1).sounds[0].volume == 150);

    // A new season: one rule gone, one new, one with other items.
    auto season = Filter::parse(
        "Show # $type->currency $tier->a\n\tBaseType == \"Divine Orb\" \"Chaos Orb\" \"New Orb\"\n\tSetTextColor 9 9 9 255\n\tMinimapIcon 0 Red Star\n\tCustomAlertSound \"theirs.mp3\" 300\n\n"
        "Show # $type->currency $tier->z\n\tBaseType == \"Other\"\n\tCustomAlertSound \"theirs.mp3\" 300\n");
    auto mine = f;
    mine.insertFirst("Show\n\tBaseType == \"Divine Orb\"\n\tSetFontSize 40\n\n# note\nShow\n\tBaseType == \"Gone Orb\"\n");
    const auto done = season.carryLook(mine, {});
    check("a new season takes the old look", done.rules == 1 && done.ownRules == 2 && done.gone == std::vector<std::string>{"Gold"} && done.fresh.size() == 1);
    check("it replaces, and never doubles, the sound", season.rulesWithSeveralSounds().empty());
    check("own rules come along, unless the item is gone", season.rules().size() == 4 && season.match(drop("Chaos Orb")).style.beam == "Blue" &&
                                                              season.match(drop("Divine Orb")).style.fontSize == 40);
    const auto fresh = season.style(done.fresh[0]);
    check("new rules keep the new look", fresh.sounds == std::vector<Sound>{{"theirs.mp3", 300}});
    const auto kept = season.match(drop("New Orb")).style;
    check("new items in an old rule get the old look", kept.beam == "Red" && kept.text == Color{1, 2, 3, 255} && kept.mapIcon.empty() && kept.sounds[0].file == "old.mp3");
}

void seasonChecks(const char* oldName, const char* newName) {
    const auto old = Filter::load(oldName), fresh = Filter::load(newName);
    auto f = fresh;
    const auto done = f.carryLook(old, {});
    std::printf("season: %zu of %zu rules, %zu own rules, %zu gone, %zu new\n", done.rules, fresh.rules().size(), done.ownRules, done.gone.size(), done.fresh.size());
    check("season: nearly every rule pairs up", done.rules * 100 >= fresh.rules().size() * 55 && done.rules + done.fresh.size() == fresh.rules().size());
    check("season: no rule ends up with two sounds", f.rulesWithSeveralSounds().empty());
    std::map<std::string, loot::Style> theirs;
    for (std::size_t i = 0; i < old.rules().size(); ++i) theirs[old.rules()[i].type + " " + old.rules()[i].tier] = old.style(i);
    std::size_t same = 0, at = f.rules().size() - fresh.rules().size();
    bool conditions = true;
    for (std::size_t i = 0; i < fresh.rules().size(); ++i) {
        conditions = conditions && f.conditions(at + i) == fresh.conditions(i) && f.rules()[at + i].show == fresh.rules()[i].show;
        const auto it = theirs.find(fresh.rules()[i].type + " " + fresh.rules()[i].tier);
        if (it == theirs.end()) continue;
        const auto now = f.style(at + i);
        same += now.text == it->second.text && now.background == it->second.background && now.beam == it->second.beam && now.mapIcon == it->second.mapIcon &&
                now.fontSize == it->second.fontSize && now.sounds.empty() == it->second.sounds.empty() && (now.sounds.empty() || now.sounds[0] == it->second.sounds.back());
    }
    check("season: conditions and visibility are the new filter's", conditions);
    check("season: every paired rule looks like the old one", same == done.rules);
}

}  // namespace

int main(int argc, char** argv) {
    sampleChecks();
    toolChecks();
    if (argc > 1) fileChecks(argv[1]);
    // Then pairs of an old and a new filter.
    for (int i = 2; i + 1 < argc; i += 2) seasonChecks(argv[i], argv[i + 1]);
    std::printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
