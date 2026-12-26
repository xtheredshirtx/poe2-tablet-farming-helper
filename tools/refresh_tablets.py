"""Rebuild tablet / juice / waystone data from saved PoE2DB + official extracts.

Input (see raw_sources/):
  poe2db_<ver>/tablet_modifiers.json    per-tablet modifier pool (name/slot/text)
  poe2db_<ver>/waystone_modifiers.json  per-tier Waystone pool
  official_<ver>/trade2_stats.json      https://www.pathofexile.com/api/trade2/data/stats

Guardrails:
- A stat ID is written only when the modifier text matches official trade2 text
  (numbers -> '#', plural/singular ignored, reduced/slower = negative
  increased/faster). No match -> the row stays UNKNOWN and is not searchable.
- Community ratings are carried over by stat ID; new modifiers are 'Unrated'
  unless a cited source supports a rating (see NEW_RATINGS).
- Modifiers that no longer roll are moved to 'retired_rows', never deleted.

Run after saving new extracts:  python tools/refresh_tablets.py
Then run:                       python tools/classify_stacking.py
"""
import csv
import json
import re
from pathlib import Path

VERSION = "1.0.1"
PATCH_LABEL = "1.0.1 Hotfix 5"
VDATE = "2026-12-26"

APP_DIR = Path(__file__).resolve().parent.parent
RAW = APP_DIR.parent / "raw_sources"
DATA = APP_DIR / "data"
UNKNOWN = "UNKNOWN - NEEDS VERIFICATION"

# Two official IDs can share one text. These are the ones tablets really carry
# (count-only search POSTs, see docs log entries 2026-07-05 and 2026-12-26).
PREFERRED_IDS = {
    "explicit.stat_3240183538", "explicit.stat_1468737867",
    "explicit.stat_395808938", "explicit.stat_358129101",
    "explicit.stat_3226351972", "explicit.stat_1070816711",
}
# Overseer's own 1-2 roll suffixes use separate IDs from the shared +1 versions:
# listings exist on Overseer Tablets and none on Ritual Tablets (2026-12-26).
OVERSEER_IDS = {
    "explicit.stat_3040603554",   # Strongboxes
    "explicit.stat_3042527515",   # Shrines
    "explicit.stat_2162684861",   # Essences
    "explicit.stat_775597083",    # Azmeri Spirits
}

# Community opinion with a source; everything else new stays 'Unrated'.
GUIDE = "ConquestCapped 1.0 Expedition farming guide (13 Dec 2026) - opinion"
NEW_RATINGS = {
    "explicit.stat_1083387327": ("S", "Logbook farming", GUIDE),
    "explicit.stat_1640965354": ("S", "Logbook farming (more Runic Monsters)", GUIDE),
    "explicit.stat_3653794255": ("A", "Remnant farming", GUIDE),
}

INTERNAL_NAMES = {"TowerIncursionBossChance": "Vaal Beacon unique monster"}

JUICE_ID_FIXES = {
    # new ID in 1.0; the trade site rejects the old one
    "temple_suffix_unique_monster": "explicit.stat_3937291366",
    "overseer_suffix_add_spirits": "explicit.stat_775597083",
    "overseer_suffix_add_strongboxes": "explicit.stat_3040603554",
}

JUICE_PREFIX = {
    "Expedition Tablet": "exp_suffix_", "Ritual Tablet": "rit_suffix_",
    "Breach Tablet": "breach_suffix_", "Delirium Tablet": "deli_suffix_",
    "Abyss Tablet": "abyss_suffix_", "Overseer Tablet": "overseer_suffix_",
    "Temple Tablet": "temple_suffix_",
}


def load(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def save(path, obj):
    Path(path).write_text(json.dumps(obj, indent=1, ensure_ascii=False),
                          encoding="utf-8")


def canon(text):
    """(canonical text, inverted) used to match PoE2DB text to trade2 text."""
    t = text.replace("\u2014", "-").lower()
    t = re.sub(r"\(\s*-?\d+(?:\.\d+)?\s*-\s*-?\d+(?:\.\d+)?\s*\)", "#", t)
    t = re.sub(r"\ban additional\b", "# additional", t)
    t = re.sub(r"(?<![\w#])\d+(?=[\s%]|$)", "#", t)
    t = t.replace("+#", "#")
    inverted = False
    for neg, pos in (("reduced", "increased"), ("slower", "faster")):
        if neg in t:
            t, inverted = t.replace(neg, pos), True
    t = re.sub(r"\(gold piles\)", "", t)
    t = t.replace("mirrorshards", "mirror shards").replace("sentries", "sentry")
    t = t.replace("strongboxes", "strongbox")
    t = t.replace("bosses", "boss").replace("abysses", "abyss")
    t = re.sub(r"the first (# )?unearthed runic monsters? will be (a )?rare monsters?",
               "the first unearthed runic monster will be rare monster", t)
    t = " ".join(re.sub(r"(?<=[a-z]{3})s$", "", w) for w in t.split())
    return t, inverted


def roll_of(text):
    m = re.search(r"\((-?\d+(?:\.\d+)?)\u2014(-?\d+(?:\.\d+)?)\)", text)
    if m:
        lo, hi = sorted((float(m[1]), float(m[2])))
        return "%g-%g" % (lo, hi)
    m = re.search(r"\b(\d+) (?:additional|extra)", text, re.I)
    if m:
        return m[1]
    return "2x" if "twice" in text else "-"


def hash_text(text):
    t = re.sub(r"\(-?\d+(?:\.\d+)?\u2014-?\d+(?:\.\d+)?\)", "#", text)
    return re.sub(r"\b\d+(?= (?:additional|extra))", "#", t, flags=re.I)


class Matcher:
    def __init__(self, stats):
        self.table, self.texts = {}, {}
        for group in stats["result"]:
            if group["id"] != "explicit":
                continue
            for e in group["entries"]:
                self.table.setdefault(canon(e["text"])[0], []).append(e["id"])
                self.texts.setdefault(e["id"], []).append(e["text"])

    def match(self, text, preferred=PREFERRED_IDS):
        key, inverted = canon(text)
        ids = list(dict.fromkeys(self.table.get(key, [])))
        if len(ids) > 1:
            ids = [i for i in ids if i in preferred] or ids
        if len(ids) != 1:
            return None, inverted, ids
        return ids[0], inverted, ids


def build_row(mod, matcher, old_by_stat, preferred=PREFERRED_IDS):
    stat, inverted, candidates = matcher.match(mod["text"], preferred)
    old = old_by_stat.get(stat, {}) if stat else {}
    name = mod["name"]
    if name.startswith("TowerIncursion"):   # internal key, no public name
        name = old.get("name") or INTERNAL_NAMES.get(name, name)
    row = {
        "name": name,
        "text": hash_text(mod["text"]),
        "roll": roll_of(mod["text"]),
        "stat_id": stat or UNKNOWN,
        "stat_status": "confirmed" if stat else "unknown",
        "rating": old.get("rating", "Unrated"),
        "best_for": old.get("best_for", "New since 0.5.4 - no community rating yet"),
        "confidence": "database" if stat else "unknown",
        "trade_ready": bool(stat),
        "verified": "%s: PoE2DB text/roll%s" % (
            VDATE, " + official trade2 stat ID" if stat else ""),
    }
    if isinstance(row["best_for"], list):
        row["best_for"] = ", ".join(row["best_for"]).replace("_", " ")
    if stat in NEW_RATINGS:
        row["rating"], row["best_for"], row["rating_source"] = NEW_RATINGS[stat]
    if old.get("warning"):
        row["warning"] = old["warning"]
    if not stat:
        row["conflict"] = "No single official trade2 text match (%s)" % (
            ", ".join(candidates) or "none")
    elif inverted:
        row["trade_value_inverted"] = True
        row["note"] = (
            "The trade site words this the other way round ('%s'), so these rolls "
            "are stored as NEGATIVE numbers. The app converts your minimum "
            "automatically." % matcher.texts[stat][0])
    return row


def refresh_tablets(db, matcher):
    path = DATA / "tablets.json"
    tab = load(path)
    # Expedition ratings from 0.5.4 described different modifiers -> not carried.
    old_rows = tab["shared_prefixes"] + tab["shared_suffixes"] + [
        r for base, rows in tab["type_suffixes"].items()
        if base != "Expedition Tablet" for r in rows]
    old_shared = {r["stat_id"]: r for r in tab["shared_prefixes"] + tab["shared_suffixes"]
                  if r["stat_id"].startswith("explicit")}

    shared_keys = set.intersection(*[
        {(m["name"], m["text"]) for m in mods} for mods in db.values()])
    any_base = db["Irradiated Tablet"]
    prefixes = [build_row(m, matcher, old_shared) for m in any_base
                if (m["name"], m["text"]) in shared_keys and m["slot"] == "prefix"]
    suffixes = [build_row(m, matcher, old_shared) for m in any_base
                if (m["name"], m["text"]) in shared_keys and m["slot"] == "suffix"]
    types = {}
    for base in tab["type_suffixes"]:
        old = {r["stat_id"]: r for r in tab["type_suffixes"][base]
               if r["stat_id"].startswith("explicit")} if base != "Expedition Tablet" else {}
        if base == "Overseer Tablet":       # ratings recorded under the shared IDs
            for shared, own in zip(
                    ("3240183538", "1468737867", "395808938", "358129101"),
                    ("3040603554", "3042527515", "2162684861", "775597083")):
                if "explicit.stat_" + shared in old:
                    old["explicit.stat_" + own] = old["explicit.stat_" + shared]
        types[base] = [build_row(m, matcher, old,
                                 OVERSEER_IDS if base == "Overseer Tablet" else PREFERRED_IDS)
                       for m in db[base]
                       if (m["name"], m["text"]) not in shared_keys]

    # keep the established community order: best rated first
    rank = {"SS": 0, "S": 1, "A": 2, "B": 3, "C": 4, "Experimental": 5, "Unrated": 5}

    def order(r):
        first = str(r["rating"]).split("/")[0].split(" ")[0]
        return rank.get(first, 6)
    prefixes.sort(key=order)
    suffixes.sort(key=order)
    for rows in types.values():
        rows.sort(key=order)

    live = {r["stat_id"] for r in prefixes + suffixes
            + [r for rows in types.values() for r in rows]}
    if "retired_rows" not in tab:
        retired = []
        for base, rows in [("All tablets", tab["shared_prefixes"] + tab["shared_suffixes"])] \
                + list(tab["type_suffixes"].items()):
            for r in rows:
                if r["stat_id"] not in live:
                    retired.append({
                        "tablet": base, "name": r["name"], "text": r["text"],
                        "roll": r["roll"], "stat_id": r["stat_id"],
                        "reason": "Not in the %s PoE2DB pool for this tablet, or an "
                                  "unverified duplicate of a verified row (%s)."
                                  % (VERSION, VDATE)})
        tab["retired_rows"] = retired

    tab.update(shared_prefixes=prefixes, shared_suffixes=suffixes, type_suffixes=types)
    tab["_patch_basis"], tab["_accessed"] = PATCH_LABEL, VDATE
    tab["_source"] = ("PoE2DB per-tablet pages + official trade2 stats metadata via "
                      "tools/refresh_tablets.py")
    save(path, tab)
    return tab, len(old_rows)


def refresh_juice(tab):
    path = DATA / "tablet_juice_currency_filters.json"
    juice = load(path)
    pools = {"All tablets": tab["shared_prefixes"] + tab["shared_suffixes"]}
    pools.update(tab["type_suffixes"])
    by_key = {(base, r["stat_id"]): r for base, rows in pools.items() for r in rows
              if r["trade_ready"]}
    seen = set()
    for m in juice["modifiers"]:
        if m.get("trade_filter_kind") == "type_only":
            continue
        m["trade_stat_id"] = JUICE_ID_FIXES.get(m["id"], m["trade_stat_id"])
        key = (m["tablet_type"], m["trade_stat_id"])
        row = by_key.get(key)
        if row is None:
            m.update(current_game_available=False, trade_ready=False,
                     deprecated_or_disabled=True, confidence="legacy_retired_modifier",
                     reason_disabled="No longer rolls on this tablet as of patch %s." % VERSION)
            continue
        seen.add(key)
        _sync_juice(m, row)
    for base, prefix in JUICE_PREFIX.items():
        for row in pools[base]:
            if not row["trade_ready"] or (base, row["stat_id"]) in seen:
                continue
            slug = re.sub(r"[^a-z0-9]+", "_", row["name"].lower()).strip("_")
            m = {"id": prefix + slug, "tablet_type": base, "scope": "type_suffix",
                 "affix_slot": "suffix", "trade_stat_id": row["stat_id"],
                 "recommended_min_roll_for_filter": None,
                 "recommended_max_roll_for_filter": None,
                 "currency_juice_rating": row["rating"], "priority": 50,
                 "best_for": [row["best_for"]], "tags": [prefix.split("_")[0]],
                 "risk_level": "medium", "reason_for_trade_filter": row["best_for"],
                 "source_ids": ["poe2db_tablet"], "notes": "Added for patch %s." % VERSION,
                 "trade_filter_kind": "explicit_stat"}
            _sync_juice(m, row)
            juice["modifiers"].append(m)
    juice["generated_at"] = VDATE
    juice["patch_basis"] = "%s; PoE2DB per-tablet pages + official trade2 metadata" % PATCH_LABEL
    save(path, juice)
    cols = ["id", "tablet_type", "scope", "affix_slot", "modifier_text", "roll_range",
            "currency_juice_rating", "priority", "recommended_min_roll_for_filter",
            "risk_level", "trade_stat_id", "trade_ready", "tags", "best_for",
            "confidence", "reason_for_trade_filter", "notes"]
    with open(DATA / "tablet_juice_currency_modifiers.csv", "w", newline="",
              encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(cols)
        for m in juice["modifiers"]:
            w.writerow([";".join(v) if isinstance(v, list) else ("" if v is None else v)
                        for v in (m.get(c) for c in cols)])
    return juice


def _sync_juice(m, row):
    pct = "%" if "#%" in row["text"] else ""
    m["modifier_text"] = (row["text"].replace("#", "(%s)" % row["roll"], 1)
                          if re.match(r"^\d+-\d+$", row["roll"])
                          else row["text"].replace("#", row["roll"], 1))
    m["roll_range"] = row["roll"] + (pct if row["roll"][0].isdigit() and "x" not in row["roll"] else "")
    m["trade_ready"] = True
    m["current_game_available"] = True
    m["deprecated_or_disabled"] = False
    m["confidence"] = "confirmed_text_opinion_rating_official_trade_stat_verified"
    m["verification_note"] = ("Verified %s against official trade2 stats metadata and "
                              "PoE2DB." % VDATE)
    m["trade_value_inverted"] = bool(row.get("trade_value_inverted"))
    m["app_behavior"] = "Show in Tablet Juice filter; official search enabled."
    for k in ("legacy_removed_from_current_game", "reason_disabled"):
        m.pop(k, None)
    # a recommended minimum above the current maximum roll can never match
    hi = re.match(r"^\d+(?:-(\d+))?$", row["roll"])
    rec = m.get("recommended_min_roll_for_filter")
    if hi and rec is not None and rec > int(hi[1] or row["roll"]):
        m["recommended_min_roll_for_filter"] = int(hi[1] or row["roll"])


def refresh_waystones(ws, matcher):
    path = DATA / "waystones.json"
    data = load(path)
    rename = {"Flaming": "of Flames", "Shocking": "of Shocking", "Sleet": "of Sleet"}
    for m in data["base_mods"]:
        m["name"] = rename.get(m["name"], m["name"])
    changed = 0
    known = {(m["name"], m["family"]) for m in data["base_mods"]}
    for m in data["base_mods"]:
        for t in m["tiers"]:
            new = next((x for x in ws[t["tier"]] if x["name"] == m["name"]
                        and x["family"] == m["family"]), None)
            if new is None:
                raise SystemExit("Waystone modifier gone: %s %s" % (m["name"], t["tier"]))
            # drop internal art/patch lines that players never see
            text = " | ".join(p for p in new["text"].split(" | ")
                              if not re.search(r"\[\d+\]$", p))
            changed += text != t["text"]
            t["text"], m["slot"] = text, new["slot"]
        for s in m.get("trade_stats", []):
            if s["id"] not in matcher.texts:
                raise SystemExit("Waystone stat ID gone: %s" % s["id"])
    missing = {(x["name"], x["family"]) for rows in ws.values() for x in rows
               if x["text"]} - known
    if missing:
        raise SystemExit("New Waystone modifiers need tags: %s" % missing)
    data["_patch_basis"], data["_accessed"] = PATCH_LABEL, VDATE
    save(path, data)
    return changed


def main():
    db = load(RAW / ("poe2db_" + VERSION) / "tablet_modifiers.json")
    ws = load(RAW / ("poe2db_" + VERSION) / "waystone_modifiers.json")
    matcher = Matcher(load(RAW / ("official_" + VERSION) / "trade2_stats.json"))
    tab, before = refresh_tablets(db, matcher)
    rows = tab["shared_prefixes"] + tab["shared_suffixes"] + [
        r for v in tab["type_suffixes"].values() for r in v]
    print("tablet rows: %d (was %d + legacy Expedition)" % (len(rows), before))
    for r in rows:
        if not r["trade_ready"]:
            print("  UNMATCHED:", r["name"], "|", r["text"], "|", r["conflict"])
    print("inverted:", [r["name"] for r in rows if r.get("trade_value_inverted")])
    print("retired:", len(tab["retired_rows"]))
    juice = refresh_juice(tab)
    print("juice rows: %d, current %d" % (
        len(juice["modifiers"]),
        sum(1 for m in juice["modifiers"] if m["current_game_available"])))
    print("waystone tier texts changed:", refresh_waystones(ws, matcher))


if __name__ == "__main__":
    main()
