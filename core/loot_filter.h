// Reads and edits Path of Exile 2 .filter files without disturbing anything
// that was not deliberately changed: comments, spacing and line endings stay
// byte for byte as they were.
#pragma once

#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace loot {

struct Color {
    int r = 0, g = 0, b = 0, a = 255;
    bool operator==(const Color&) const = default;
};

struct Sound {
    std::string file;  // "drop.mp3", or the number of a built-in sound
    int volume = 100;  // what the game uses when a filter names none
    bool operator==(const Sound&) const = default;
};

struct Style {
    std::optional<Color> text, border, background;
    std::optional<int> fontSize;
    std::string beam;               // "Red"; empty = none
    bool beamTemporary = false;
    std::string mapIcon;            // "0 Red Star"
    std::vector<Sound> sounds;      // more than one is a mistake in the filter
};

// What the game knows about a dropped item. Only fill in what is known.
struct Item {
    std::string baseType, itemClass, rarity;
    std::map<std::string, double> numbers;  // "StackSize", "WaystoneTier", ...
    std::map<std::string, bool> flags;      // "Corrupted", "Identified", ...
};

enum class Keep { First, Last };

struct Match {
    bool shown = true;
    std::vector<std::size_t> rules;      // every rule that applied, in order
    std::vector<std::string> undecided;  // conditions skipped: not enough known
    Style style;
};

// Which parts of a look to carry from one filter to another.
struct Look {
    bool sounds = true, colors = true, beams = true, visibility = false, ownRules = true;
};

class Filter {
public:
    struct Rule {
        std::size_t begin = 0, end = 0;  // lines [begin, end)
        bool show = true;
        std::string type, tier;          // NeverSink tags; empty when absent
        std::string section;             // "Currency - Regular Currency Tiering"
        std::string only;                // item name, for a rule made by splitOut
    };

    static Filter parse(std::string_view bytes);
    static Filter load(const std::filesystem::path& path);

    std::string text() const;
    const std::vector<Rule>& rules() const { return rules_; }
    Style style(std::size_t rule) const;
    std::vector<std::string> values(std::size_t rule, std::string_view key) const;

    void setSound(std::size_t rule, const Sound& sound);
    void removeSounds(std::size_t rule);
    void setBeam(std::size_t rule, std::string_view color);  // empty = no beam
    void setFontSize(std::size_t rule, int size);
    void setColor(std::size_t rule, std::string_view key, const Color& color);

    void setShown(std::size_t rule, bool show);

    // What a rule asks of an item, one line each, as words.
    std::vector<std::vector<std::string>> conditions(std::size_t rule) const;
    // Item names the rule lists with BaseType ==.
    std::vector<std::string> exactItems(std::size_t rule) const;
    // Gives one of those items a rule of its own just above, with the same
    // conditions and look. The new rule takes this rule's number.
    void splitOut(std::size_t rule, std::string_view item);

    // Custom sound files and how many rules use each.
    std::map<std::string, std::size_t> soundFiles() const;
    std::size_t replaceSoundFile(std::string_view from, std::string_view to);
    std::size_t setAllVolumes(int volume);

    struct Carried {
        std::size_t rules = 0, ownRules = 0;
        std::vector<std::string> gone;  // sections of old rules that have no new one
        std::vector<std::size_t> fresh; // rules only this filter has
    };
    // Makes this filter look like `old`. Rules pair up by their type and tier tags.
    Carried carryLook(const Filter& old, const Look& what);

    std::vector<std::size_t> rulesWithSeveralSounds() const;
    // Rules with several sounds were given a second look too, so the clean-up
    // keeps the first or last of every colour, beam and icon line as well.
    std::size_t keepOneLookPerRule(Keep keep);

    Match match(const Item& item) const;

    // Adds a complete rule above all others, so it wins. Lines use \n.
    void insertFirst(std::string_view rule);
    // Every name used with BaseType ==, so new rules never invent one.
    std::vector<std::string> exactBaseTypes() const;

    // Writes a new file. Throws instead of replacing anything that exists.
    void saveAsNew(const std::filesystem::path& path) const;
    // Updates a filter the app made itself: first the old version goes to
    // `backup`, which must not exist, then the new one takes its place.
    void saveOver(const std::filesystem::path& path, const std::filesystem::path& backup) const;

private:
    struct Line {
        std::string text, eol;
    };

    void index();
    void replaceAll(std::size_t rule, const std::vector<std::string_view>& keys,
                    const std::string& replacement);
    std::string lastLine(std::size_t rule, const std::vector<std::string_view>& keys) const;
    std::size_t lastInstruction(std::size_t rule) const;
    void copyLook(std::size_t rule, const Filter& from, std::size_t theirs, const Look& what);

    std::vector<Line> lines_;
    std::vector<Rule> rules_;
};

}  // namespace loot
