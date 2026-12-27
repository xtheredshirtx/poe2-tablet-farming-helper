#include "loot_filter.h"

#include <algorithm>
#include <set>
#include <charconv>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <system_error>

namespace loot {
namespace {

constexpr std::array<std::string_view, 4> kSoundKeys{
    "CustomAlertSound", "CustomAlertSoundOptional", "PlayAlertSound", "PlayAlertSoundPositional"};
constexpr std::array<std::string_view, 5> kRarities{"Normal", "Magic", "Rare", "Unique", ""};

constexpr std::string_view kOnly = "only->\"";  // marks a rule made by splitOut

bool space(char c) { return c == ' ' || c == '\t'; }

// Splits a line into words. "Quoted text" is one word; # starts a comment.
std::vector<std::string> words(std::string_view line) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < line.size();) {
        if (space(line[i])) { ++i; continue; }
        if (line[i] == '#') break;
        if (line[i] == '"') {
            const auto close = line.find('"', i + 1);
            const auto stop = close == std::string_view::npos ? line.size() : close;
            out.emplace_back(line.substr(i + 1, stop - i - 1));
            i = stop + 1;
            continue;
        }
        auto j = i;
        while (j < line.size() && !space(line[j]) && line[j] != '"' && line[j] != '#') ++j;
        out.emplace_back(line.substr(i, j - i));
        i = j;
    }
    return out;
}

std::string firstWord(std::string_view line) {
    std::size_t i = 0;
    while (i < line.size() && space(line[i])) ++i;
    auto j = i;
    while (j < line.size() && !space(line[j]) && line[j] != '#') ++j;
    return std::string(line.substr(i, j - i));
}

std::string tag(std::string_view header, std::string_view name) {
    const auto at = header.find(name);
    if (at == std::string_view::npos) return {};
    const auto from = at + name.size();
    return std::string(header.substr(from, header.find_first_of(" \t", from) - from));
}

// The title in "# [[1100]] Currency - Exceptions" (main) or "#   [1104] Uniques".
std::optional<std::pair<bool, std::string>> sectionTitle(std::string_view line) {
    auto at = line.find_first_not_of(" \t#");
    if (line.empty() || line[0] != '#' || at == std::string_view::npos || line[at] != '[') return std::nullopt;
    const bool main = line.substr(at).starts_with("[[");
    const auto close = line.find(main ? "]]" : "]", at);
    if (close == std::string_view::npos) return std::nullopt;
    const auto digits = line.substr(at + (main ? 2 : 1), close - at - (main ? 2 : 1));
    if (digits.empty() || digits.find_first_not_of("0123456789") != std::string_view::npos) return std::nullopt;
    auto title = line.substr(close + (main ? 2 : 1));
    title.remove_prefix(std::min(title.find_first_not_of(" \t"), title.size()));
    const auto end = title.find_last_not_of(" \t");
    if (end == std::string_view::npos) return std::nullopt;
    return std::pair(main, std::string(title.substr(0, end + 1)));
}

std::optional<double> number(std::string_view s) {
    double v{};
    const auto r = std::from_chars(s.data(), s.data() + s.size(), v);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size()) return std::nullopt;
    return v;
}

int integer(const std::string& s, int fallback) {
    const auto v = number(s);
    return v ? static_cast<int>(*v) : fallback;
}

std::optional<Color> color(const std::vector<std::string>& w) {
    if (w.size() < 4) return std::nullopt;
    return Color{integer(w[1], 0), integer(w[2], 0), integer(w[3], 0),
                 w.size() > 4 ? integer(w[4], 255) : 255};
}

bool isOperator(std::string_view s) {
    return s == "=" || s == "==" || s == "!" || s == "!=" || s == "<" || s == "<=" ||
           s == ">" || s == ">=";
}

bool compare(double a, std::string_view op, double b) {
    if (op == "<") return a < b;
    if (op == "<=") return a <= b;
    if (op == ">") return a > b;
    if (op == ">=") return a >= b;
    if (op == "!" || op == "!=") return a != b;
    return a == b;
}

std::optional<double> rarityRank(std::string_view name) {
    const auto it = std::find(kRarities.begin(), kRarities.end() - 1, name);
    if (it == kRarities.end() - 1) return std::nullopt;
    return static_cast<double>(it - kRarities.begin());
}

bool isAction(std::string_view key) {
    return key.starts_with("Set") || key.starts_with("Play") || key.starts_with("CustomAlert") ||
           key == "MinimapIcon" || key == "DisableDropSound" || key == "EnableDropSound" ||
           key == "DisableDropSoundIfAlertSound" || key == "EnableDropSoundIfAlertSound" ||
           key == "Continue";
}

// true / false, or nothing when the item does not say.
std::optional<bool> holds(const std::vector<std::string>& w, const Item& item) {
    const auto& key = w[0];
    const bool hasOp = w.size() > 1 && isOperator(w[1]);
    const std::string op = hasOp ? w[1] : "";
    const std::vector<std::string> args(w.begin() + (hasOp ? 2 : 1), w.end());

    if (key == "BaseType" || key == "Class") {
        const auto& have = key == "Class" ? item.itemClass : item.baseType;
        if (have.empty()) return std::nullopt;
        const bool hit = std::any_of(args.begin(), args.end(), [&](const std::string& a) {
            return op == "==" ? have == a : have.find(a) != std::string::npos;
        });
        return op.starts_with("!") ? !hit : hit;
    }
    if (key == "Rarity") {
        const auto have = rarityRank(item.rarity);
        if (!have) return std::nullopt;
        return std::any_of(args.begin(), args.end(), [&](const std::string& a) {
            const auto want = rarityRank(a);
            return want && compare(*have, op, *want);
        });
    }
    if (args.size() == 1 && (args[0] == "True" || args[0] == "False")) {
        const auto it = item.flags.find(key);
        if (it == item.flags.end()) return std::nullopt;
        return it->second == (args[0] == "True");
    }
    const auto it = item.numbers.find(key);
    if (it == item.numbers.end()) return std::nullopt;
    return std::any_of(args.begin(), args.end(), [&](const std::string& a) {
        const auto want = number(a);
        return want && compare(it->second, op, *want);
    });
}

void apply(const std::vector<std::string>& w, Style& s) {
    const auto& key = w[0];
    if (key == "SetTextColor") s.text = color(w);
    else if (key == "SetBorderColor") s.border = color(w);
    else if (key == "SetBackgroundColor") s.background = color(w);
    else if (key == "SetFontSize" && w.size() > 1) s.fontSize = integer(w[1], 32);
    else if (key == "PlayEffect" && w.size() > 1) {
        s.beam = w[1] == "None" ? "" : w[1];
        s.beamTemporary = w.size() > 2 && w[2] == "Temp";
    } else if (key == "MinimapIcon" && w.size() > 1) {
        s.mapIcon.clear();
        for (std::size_t i = 1; i < w.size(); ++i) s.mapIcon += (i > 1 ? " " : "") + w[i];
    } else if (std::find(kSoundKeys.begin(), kSoundKeys.end(), key) != kSoundKeys.end() &&
               w.size() > 1) {
        s.sounds.push_back({w[1], w.size() > 2 ? integer(w[2], 100) : 100});
    }
}

std::string colorText(const Color& c) {
    return std::to_string(c.r) + " " + std::to_string(c.g) + " " + std::to_string(c.b) + " " +
           std::to_string(c.a);
}

}  // namespace

Filter Filter::parse(std::string_view bytes) {
    Filter f;
    for (std::size_t i = 0; i < bytes.size();) {
        const auto nl = bytes.find('\n', i);
        if (nl == std::string_view::npos) {
            f.lines_.push_back({std::string(bytes.substr(i)), ""});
            break;
        }
        const bool cr = nl > i && bytes[nl - 1] == '\r';
        f.lines_.push_back({std::string(bytes.substr(i, nl - i - (cr ? 1 : 0))), cr ? "\r\n" : "\n"});
        i = nl + 1;
    }
    f.index();
    return f;
}

Filter Filter::load(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("The filter could not be opened.");
    const std::string bytes{std::istreambuf_iterator<char>(in), {}};
    return parse(bytes);
}

std::string Filter::text() const {
    std::string out;
    for (const auto& l : lines_) out.append(l.text).append(l.eol);
    return out;
}

void Filter::index() {
    rules_.clear();
    std::string section, part;
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].text.starts_with('#')) {
            if (auto t = sectionTitle(lines_[i].text)) {
                (t->first ? section : part) = t->second;
                if (t->first) part.clear();
            }
            continue;
        }
        const auto word = firstWord(lines_[i].text);
        if (word != "Show" && word != "Hide") continue;
        if (!rules_.empty()) rules_.back().end = i;
        rules_.push_back({i, lines_.size(), word == "Show", tag(lines_[i].text, "$type->"),
                          tag(lines_[i].text, "$tier->"), part.empty() ? section : section + ": " + part, {}});
        if (const auto at = lines_[i].text.find(kOnly); at != std::string::npos) {
            const auto from = at + kOnly.size();
            rules_.back().only = lines_[i].text.substr(from, lines_[i].text.find('"', from) - from);
        }
    }
}

Style Filter::style(std::size_t rule) const {
    Style s;
    const auto& r = rules_.at(rule);
    for (auto i = r.begin + 1; i < r.end; ++i)
        if (const auto w = words(lines_[i].text); !w.empty()) apply(w, s);
    return s;
}

std::vector<std::string> Filter::values(std::size_t rule, std::string_view key) const {
    const auto& r = rules_.at(rule);
    for (auto i = r.begin + 1; i < r.end; ++i) {
        auto w = words(lines_[i].text);
        if (w.empty() || w[0] != key) continue;
        w.erase(w.begin(), w.begin() + (w.size() > 1 && isOperator(w[1]) ? 2 : 1));
        return w;
    }
    return {};
}

// Puts one line where the first match was and removes the others. With no
// match, the line goes after the rule's last instruction.
void Filter::replaceAll(std::size_t rule, const std::vector<std::string_view>& keys,
                        const std::string& replacement) {
    const auto r = rules_.at(rule);
    bool placed = replacement.empty();
    auto last = r.begin;
    auto end = r.end;
    for (auto i = r.begin + 1; i < end;) {
        const auto key = firstWord(lines_[i].text);
        if (key.empty()) { ++i; continue; }
        if (std::find(keys.begin(), keys.end(), key) == keys.end()) { last = i++; continue; }
        if (placed) {
            lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
            --end;
            continue;
        }
        lines_[i].text = "\t" + replacement;
        placed = true;
        last = i++;
    }
    if (!placed) {
        auto& before = lines_[last];
        const std::string eol = before.eol.empty() ? "\r\n" : before.eol;
        const std::string mine = before.eol;
        before.eol = eol;
        lines_.insert(lines_.begin() + static_cast<std::ptrdiff_t>(last) + 1,
                      Line{"\t" + replacement, mine});
    }
    index();
}

void Filter::setSound(std::size_t rule, const Sound& sound) {
    if (sound.file.empty() || sound.file.find_first_of("\"\r\n") != std::string::npos)
        throw std::invalid_argument("That sound file name cannot be used in a filter.");
    replaceAll(rule, {kSoundKeys.begin(), kSoundKeys.end()},
               "CustomAlertSound \"" + sound.file + "\" " +
                   std::to_string(std::clamp(sound.volume, 0, 300)));
}

void Filter::removeSounds(std::size_t rule) {
    replaceAll(rule, {kSoundKeys.begin(), kSoundKeys.end()}, "");
}

void Filter::setBeam(std::size_t rule, std::string_view colorName) {
    replaceAll(rule, {"PlayEffect"}, colorName.empty() ? "" : "PlayEffect " + std::string(colorName));
}

void Filter::setFontSize(std::size_t rule, int size) {
    replaceAll(rule, {"SetFontSize"}, "SetFontSize " + std::to_string(std::clamp(size, 18, 45)));
}

void Filter::setColor(std::size_t rule, std::string_view key, const Color& c) {
    if (key != "SetTextColor" && key != "SetBorderColor" && key != "SetBackgroundColor")
        throw std::invalid_argument("Unknown colour setting.");
    replaceAll(rule, {key}, std::string(key) + " " + colorText(c));
}

void Filter::setShown(std::size_t rule, bool show) {
    auto& header = lines_[rules_.at(rule).begin].text;
    const auto at = header.find_first_not_of(" \t");
    header.replace(at, 4, show ? "Show" : "Hide");
    index();
}

std::vector<std::vector<std::string>> Filter::conditions(std::size_t rule) const {
    std::vector<std::vector<std::string>> out;
    const auto& r = rules_.at(rule);
    for (auto i = r.begin + 1; i < r.end; ++i)
        if (auto w = words(lines_[i].text); !w.empty() && !isAction(w[0])) out.push_back(std::move(w));
    return out;
}

std::vector<std::string> Filter::exactItems(std::size_t rule) const {
    std::vector<std::string> out;
    for (const auto& w : conditions(rule))
        if (w.size() > 2 && w[0] == "BaseType" && w[1] == "==") out.insert(out.end(), w.begin() + 2, w.end());
    return out;
}

std::size_t Filter::lastInstruction(std::size_t rule) const {
    const auto& r = rules_.at(rule);
    auto last = r.begin;
    for (auto i = r.begin + 1; i < r.end; ++i)
        if (!firstWord(lines_[i].text).empty()) last = i;
    return last;
}

void Filter::splitOut(std::size_t rule, std::string_view item) {
    const auto items = exactItems(rule);
    if (std::find(items.begin(), items.end(), item) == items.end())
        throw std::invalid_argument("That rule does not list the item by name.");
    const auto r = rules_.at(rule);
    const std::string eol = lines_[r.begin].eol.empty() ? "\r\n" : lines_[r.begin].eol;
    std::vector<Line> own;
    own.push_back({(r.show ? "Show #" : "Hide #") + (r.type.empty() ? "" : " $type->" + r.type) +
                       (r.tier.empty() ? "" : " $tier->" + r.tier) + " " + std::string(kOnly) + std::string(item) + "\"",
                   eol});
    const auto last = lastInstruction(rule);
    for (auto i = r.begin + 1; i <= last; ++i) {
        const auto w = words(lines_[i].text);
        if (w.empty()) continue;
        const bool names = w.size() > 2 && w[0] == "BaseType" && w[1] == "==";
        own.push_back({names ? "\tBaseType == \"" + std::string(item) + "\"" : lines_[i].text, eol});
    }
    own.push_back({"", eol});
    lines_.insert(lines_.begin() + static_cast<std::ptrdiff_t>(r.begin), own.begin(), own.end());
    index();
}

std::map<std::string, std::size_t> Filter::soundFiles() const {
    std::map<std::string, std::size_t> out;
    for (const auto& r : rules_) {
        std::set<std::string> here;
        for (auto i = r.begin + 1; i < r.end; ++i)
            if (const auto w = words(lines_[i].text); w.size() > 1 && w[0].starts_with("CustomAlertSound") && w[1] != "None") {
                // Several files with ; between them play at random.
                for (std::size_t from = 0; from <= w[1].size();) {
                    const auto to = std::min(w[1].find(';', from), w[1].size());
                    if (to > from) here.insert(w[1].substr(from, to - from));
                    from = to + 1;
                }
            }
        for (const auto& file : here) ++out[file];
    }
    return out;
}

std::size_t Filter::replaceSoundFile(std::string_view from, std::string_view to) {
    if (to.empty() || from.empty() || to.find_first_of("\"\r\n;") != std::string_view::npos)
        throw std::invalid_argument("That sound file name cannot be used in a filter.");
    std::size_t changed = 0;
    for (auto& l : lines_) {
        const auto w = words(l.text);
        if (w.size() < 2 || !w[0].starts_with("CustomAlertSound")) continue;
        const auto start = l.text.find(w[1]);
        std::string files = w[1];
        bool hit = false;
        for (std::size_t at = 0; at <= files.size();) {
            const auto end = std::min(files.find(';', at), files.size());
            if (files.substr(at, end - at) == from) {
                files.replace(at, end - at, to);
                hit = true;
                at += to.size() + 1;
            } else {
                at = end + 1;
            }
        }
        if (!hit) continue;
        l.text.replace(start, w[1].size(), files);
        ++changed;
    }
    return changed;
}

std::size_t Filter::setAllVolumes(int volume) {
    std::size_t changed = 0;
    for (auto& l : lines_) {
        const auto w = words(l.text);
        if (w.size() < 2 || !w[0].starts_with("CustomAlertSound") || w[1] == "None") continue;
        l.text = "\t" + w[0] + " \"" + w[1] + "\" " + std::to_string(std::clamp(volume, 0, 300));
        ++changed;
    }
    return changed;
}

std::string Filter::lastLine(std::size_t rule, const std::vector<std::string_view>& keys) const {
    std::string found;
    const auto& r = rules_.at(rule);
    for (auto i = r.begin + 1; i < r.end; ++i)
        if (std::find(keys.begin(), keys.end(), firstWord(lines_[i].text)) != keys.end())
            found = lines_[i].text.substr(lines_[i].text.find_first_not_of(" \t"));
    return found;
}

void Filter::copyLook(std::size_t rule, const Filter& from, std::size_t theirs, const Look& what) {
    const auto copy = [&](const std::vector<std::string_view>& keys) { replaceAll(rule, keys, from.lastLine(theirs, keys)); };
    if (what.sounds) {
        copy({kSoundKeys.begin(), kSoundKeys.end()});
        copy({"DisableDropSound"});
    }
    if (what.colors)
        for (const auto key : {"SetTextColor", "SetBorderColor", "SetBackgroundColor", "SetFontSize"}) copy({key});
    if (what.beams)
        for (const auto key : {"PlayEffect", "MinimapIcon"}) copy({key});
    if (what.visibility && rules_[rule].show != from.rules_[theirs].show) setShown(rule, from.rules_[theirs].show);
}

Filter::Carried Filter::carryLook(const Filter& old, const Look& what) {
    Carried done;
    const auto key = [](const Rule& r) { return r.type + "\n" + r.tier; };
    std::map<std::string, std::size_t> theirs;
    for (std::size_t i = 0; i < old.rules_.size(); ++i)
        if (const auto& r = old.rules_[i]; !r.type.empty() && r.only.empty()) theirs.emplace(key(r), i);

    std::set<std::string> mine;
    std::vector<std::string> freshKeys;
    for (std::size_t i = 0; i < rules_.size(); ++i) {
        if (rules_[i].type.empty() || !rules_[i].only.empty()) continue;
        const auto k = key(rules_[i]);
        mine.insert(k);
        const auto it = theirs.find(k);
        if (it == theirs.end()) {
            freshKeys.push_back(k);
            continue;
        }
        copyLook(i, old, it->second, what);
        ++done.rules;
    }
    for (const auto& [k, i] : theirs)
        if (!mine.contains(k)) done.gone.push_back(old.rules_[i].section);

    if (what.ownRules) {
        const auto names = exactBaseTypes();
        const std::set<std::string> known(names.begin(), names.end());
        std::string top;
        for (std::size_t i = 0; i < old.rules_.size(); ++i) {
            const auto& r = old.rules_[i];
            if (!r.only.empty()) {
                // Put it back above the rule that now has the item, best match first.
                std::optional<std::size_t> home;
                for (std::size_t n = 0; n < rules_.size(); ++n) {
                    if (!rules_[n].only.empty()) continue;
                    const auto items = exactItems(n);
                    if (std::find(items.begin(), items.end(), r.only) == items.end()) continue;
                    if (key(rules_[n]) == key(r)) { home = n; break; }
                    if (!home && rules_[n].type == r.type) home = n;
                }
                if (!home) continue;
                splitOut(*home, r.only);
                copyLook(*home, old, i, what);
                ++done.ownRules;
            } else if (r.type.empty()) {
                // A rule somebody added for named items: keep it if they still exist.
                const auto items = old.exactItems(i);
                if (items.empty() || !std::all_of(items.begin(), items.end(), [&](const auto& n) { return known.contains(n); })) continue;
                const auto last = old.lastInstruction(i);
                for (auto l = r.begin; l <= last; ++l)
                    if (!old.lines_[l].text.empty()) top += old.lines_[l].text + "\n";
                top += "\n";
                ++done.ownRules;
            }
        }
        if (!top.empty()) insertFirst(top);
    }
    const std::set<std::string> fresh(freshKeys.begin(), freshKeys.end());
    for (std::size_t i = 0; i < rules_.size(); ++i)
        if (rules_[i].only.empty() && fresh.contains(key(rules_[i])) && !rules_[i].type.empty()) done.fresh.push_back(i);
    return done;
}

std::vector<std::size_t> Filter::rulesWithSeveralSounds() const {
    std::vector<std::size_t> out;
    for (std::size_t i = 0; i < rules_.size(); ++i)
        if (style(i).sounds.size() > 1) out.push_back(i);
    return out;
}

std::size_t Filter::keepOneLookPerRule(Keep keep) {
    const auto affected = rulesWithSeveralSounds();
    std::vector<std::size_t> extra;
    for (const auto rule : affected) {
        const auto& r = rules_[rule];
        std::map<std::string, std::vector<std::size_t>> found;
        for (auto i = r.begin + 1; i < r.end; ++i) {
            const auto key = firstWord(lines_[i].text);
            const bool sound = std::find(kSoundKeys.begin(), kSoundKeys.end(), key) != kSoundKeys.end();
            if (sound || key.starts_with("Set") || key == "PlayEffect" || key == "MinimapIcon") found[sound ? "sound" : key].push_back(i);
        }
        for (const auto& [key, at] : found) {
            const auto kept = keep == Keep::First ? at.front() : at.back();
            for (const auto i : at)
                if (i != kept) extra.push_back(i);
        }
    }
    std::sort(extra.begin(), extra.end());
    for (auto it = extra.rbegin(); it != extra.rend(); ++it) lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(*it));
    index();
    return affected.size();
}

void Filter::insertFirst(std::string_view rule) {
    std::string eol = "\r\n";
    if (!lines_.empty() && !lines_[0].eol.empty()) eol = lines_[0].eol;
    std::vector<Line> added;
    for (auto& l : parse(rule).lines_) added.push_back({l.text, eol});
    added.push_back({"", eol});
    const auto at = rules_.empty() ? lines_.size() : rules_[0].begin;
    if (at == lines_.size() && at > 0 && lines_.back().eol.empty()) lines_.back().eol = eol;
    lines_.insert(lines_.begin() + static_cast<std::ptrdiff_t>(at), added.begin(), added.end());
    index();
}

std::vector<std::string> Filter::exactBaseTypes() const {
    std::vector<std::string> out;
    for (const auto& r : rules_)
        for (auto i = r.begin + 1; i < r.end; ++i) {
            const auto w = words(lines_[i].text);
            if (w.size() > 2 && w[0] == "BaseType" && w[1] == "==") out.insert(out.end(), w.begin() + 2, w.end());
        }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

Match Filter::match(const Item& item) const {
    Match m;
    for (std::size_t n = 0; n < rules_.size(); ++n) {
        const auto& r = rules_[n];
        bool ok = true, goesOn = false;
        std::vector<std::string> unknown;
        Style next = m.style;
        next.sounds.clear();
        for (auto i = r.begin + 1; i < r.end && ok; ++i) {
            const auto w = words(lines_[i].text);
            if (w.empty()) continue;
            if (w[0] == "Continue") goesOn = true;
            else if (isAction(w[0])) apply(w, next);
            else if (const auto h = holds(w, item)) ok = *h;
            else unknown.push_back(w[0]);
        }
        if (!ok) continue;
        if (!unknown.empty()) {
            for (auto& u : unknown)
                if (std::find(m.undecided.begin(), m.undecided.end(), u) == m.undecided.end())
                    m.undecided.push_back(u);
            continue;
        }
        if (next.sounds.empty()) next.sounds = m.style.sounds;
        m.style = std::move(next);
        m.shown = r.show;
        m.rules.push_back(n);
        if (!goesOn) break;
    }
    return m;
}

void Filter::saveOver(const std::filesystem::path& path, const std::filesystem::path& backup) const {
    std::filesystem::copy_file(path, backup);  // throws when the backup exists
    auto fresh = path;
    fresh += ".new";
    std::error_code ignored;
    std::filesystem::remove(fresh, ignored);  // left behind by a crash
    saveAsNew(fresh);
    std::filesystem::rename(fresh, path);
}

void Filter::saveAsNew(const std::filesystem::path& path) const {
    // noreplace makes "does it exist?" and "create it" one step.
    std::ofstream out(path, std::ios::binary | std::ios::noreplace);
    if (!out) throw std::runtime_error("A file with that name already exists, or the folder is read-only.");
    const auto bytes = text();
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        throw std::runtime_error("The new filter could not be written.");
    }
}

}  // namespace loot
