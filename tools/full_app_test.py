"""Full-app offscreen test: exercises every tab and every interactive control.

Run before ending any development session:  python tools/full_app_test.py
Exits non-zero on the first failure. This is the Phase 7 testing mandate —
every LLM/developer must run and pass this before stopping.
"""
import json
import os
import csv
import sys

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
APP_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, APP_DIR)
os.chdir(APP_DIR)

from PySide6.QtWidgets import QApplication, QTableWidgetItem  # noqa: E402

from app.datastore import DataStore, SETTINGS_FILE, DATA_DIR  # noqa: E402
from app.theme import QSS  # noqa: E402
import main as appmain  # noqa: E402

PASSED = []


def check(name, condition, detail=""):
    if not condition:
        print("FAIL: %s %s" % (name, detail))
        sys.exit(1)
    PASSED.append(name)
    print("ok: %s" % name)


def run():
    app = QApplication.instance() or QApplication(sys.argv)
    app.setStyleSheet(QSS)
    store = DataStore()
    window = appmain.MainWindow(store)
    window.resize(1920, 1080)
    window.show()
    app.processEvents()

    # ---- every top-level tab builds -----------------------------------
    for i in range(window.tabs.count()):
        window.tabs.setCurrentIndex(i)
        app.processEvents()
        check("tab builds: %s" % window.tabs.tabText(i), True)

    # ---- dashboard -----------------------------------------------------
    d = window.dashboard
    d.mode_combo.setCurrentIndex(1); app.processEvents()
    d.mode_combo.setCurrentIndex(0); app.processEvents()
    check("dashboard investment toggle", True)
    window._goto_trade("Ritual Tablet")
    check("dashboard->trade routing", window.tabs.currentWidget() is window.trade)
    window._goto_tablet_db("Ritual Tablet")
    check("dashboard->tablet routing", window.tabs.currentWidget() is window.tablets)

    # ---- tablets hub: every tablet page + best-setup card --------------
    hub = window.tablets
    for row in range(hub.nav.count()):
        hub.nav.setCurrentRow(row)
        app.processEvents()
        page = hub.pages.currentWidget()
        check("tablet page: %s" % hub.nav.item(row).text(), page is not None)
    from app.widgets import poe_item_card  # smoke the tooltip builder directly
    card = poe_item_card("Test", "Sub", [[("a", "mod")], [("b", "info")]])
    check("poe item card builds", card is not None)

    # ---- waystone optimizer --------------------------------------------
    w = window.waystones
    for gi in range(w.goal_combo.count()):
        w.goal_combo.setCurrentIndex(gi)
        app.processEvents()
    for si in range(w.safety_combo.count()):
        w.safety_combo.setCurrentIndex(si)
        app.processEvents()
    check("waystone goal/safety combos (%d goals)" % w.goal_combo.count(),
          w.goal_combo.count() > 0)

    # ---- crafting: all sections + craft view ---------------------------
    ct = window.crafting
    for row in range(ct.nav.count()):
        ct.nav.setCurrentRow(row)
        app.processEvents()
        check("crafting section: %s" % ct.nav.item(row).text(), True)
    ct.nav.setCurrentRow(0); app.processEvents()
    idx = ct.craft_class.findText("Bows")
    check("craft view has Bows class", idx >= 0)
    ct.craft_class.setCurrentIndex(idx); app.processEvents()
    check("craft view bases listed", ct.craft_bases.count() > 0,
          "count=%d" % ct.craft_bases.count())
    check("craft view prefix table", ct.prefix_table.rowCount() > 0)
    check("craft view suffix table", ct.suffix_table.rowCount() > 0)
    ct.craft_search.setText("physical"); app.processEvents()
    filtered = ct.prefix_table.rowCount()
    ct.craft_search.setText(""); app.processEvents()
    check("craft view search filters", filtered < ct.prefix_table.rowCount())
    ct.craft_ilvl.setValue(30); app.processEvents()
    check("craft view ilvl filter", True)
    ct.craft_ilvl.setValue(0); app.processEvents()
    # base browser + modifier explorer still work
    ct.nav.setCurrentRow(2); app.processEvents()
    ct.base_search.setText("crude"); app.processEvents()
    check("base browser search", ct.base_table.rowCount() >= 1)
    ct.nav.setCurrentRow(3); app.processEvents()
    ct.mod_search.setText("minion"); app.processEvents()
    check("modifier explorer search", ct.mod_table.rowCount() > 0)
    # cost planner roundtrip
    ct.nav.setCurrentRow(7); app.processEvents()
    ct.price_table.insertRow(0)
    ct.price_table.setItem(0, 0, QTableWidgetItem("Divine Orb"))
    ct.price_table.setItem(0, 1, QTableWidgetItem("180"))
    ct._save_prices()
    from app.tabs.crafting_tab import USER_PRICES_FILE
    saved = json.loads(USER_PRICES_FILE.read_text(encoding="utf-8"))
    check("cost planner save/load", saved and saved[0]["name"] == "Divine Orb")
    USER_PRICES_FILE.unlink()

    # ---- expedition whispers --------------------------------------------
    lb = window.logbook
    check("whispers: all 20 rumours listed", lb.rumours_table.rowCount() == 20)
    aldur = next(s for s in store.expedition["sagas"] if s["name"] == "Aldur")
    check("whispers: Aldur's Saga marked not obtainable",
          aldur["rank"] == "Not obtainable" and not hasattr(lb, "verdict"))
    rule = store.expedition["current_juice_rule"]
    juice_by_id = {m["id"]: m for m in store.tablet_juice_modifiers}
    targets = [t["modifier_id"] for t in rule["recommended_other_tablet_filters"]]
    check("whispers: recommended modifiers are current and searchable",
          targets and all(juice_by_id[i]["current_game_available"]
                          and juice_by_id[i]["trade_ready"] for i in targets)
          and lb.expedition_juice_table.rowCount() == len(targets))
    preset_ids = {p["id"] for p in store.tablet_juice_presets}
    check("whispers: recommended presets exist",
          all(p["preset_id"] in preset_ids for p in rule["recommended_current_presets"]))

    # ---- atlas masters ---------------------------------------------------
    at = window.atlas
    node_counts = []
    for i in range(at.master_combo.count()):
        at.master_combo.setCurrentIndex(i)
        app.processEvents()
        node_counts.append(at.nodes_table.rowCount())
    check("atlas master filter (all=%d)" % node_counts[0],
          node_counts[0] == 36 and all(c == 12 for c in node_counts[1:]))
    node_names = {n["name"] for n in store.atlas["nodes"]}
    check("atlas: 1.0 options present, removed ones gone",
          {"Archaic Corruption", "Secrets of the Azmeri", "Contagious Carrion"} <= node_names
          and not {"Refined Formula", "Eastern Knowledge", "Scarred Lands"} & node_names)

    # ---- trade search builder -------------------------------------------
    tb = window.trade
    labels = [tb.status.itemText(i) for i in range(tb.status.count())]
    check("trade: official status labels", "Instant Buyout" in labels, str(labels))
    check("trade: instant buyout default",
          tb.status.currentData() in ("securable", store.settings.get("trade_status")))
    idx = tb.status.findData("securable")
    tb.status.setCurrentIndex(idx); app.processEvents()
    tb.set_tablet_type("Delirium Tablet"); app.processEvents()
    enabled = [r for r in tb.mod_rows if r.check.isEnabled()]
    disabled = [r for r in tb.mod_rows if not r.check.isEnabled()]
    eternity_row = next(r for r in tb.mod_rows if r.mod["name"] == "of Eternity")
    check("trade: of Eternity duplicate ID resolved",
          eternity_row.check.isEnabled()
          and eternity_row.mod["stat_id"] == "explicit.stat_3226351972")
    enabled[0].check.setChecked(True)
    enabled[0].min_spin.setValue(20)
    app.processEvents()
    q = json.loads(tb.preview.toPlainText())
    check("trade: query uses status id",
          q["query"]["status"]["option"] == "securable", json.dumps(q["query"]["status"]))
    check("trade: stat filter present",
          q["query"]["stats"][0]["filters"][0]["id"].startswith("explicit.stat_"))
    check("trade: category map.tablet",
          q["query"]["filters"]["type_filters"]["filters"]["category"]["option"] == "map.tablet")
    check("trade: live button exists", tb.live_btn is not None and tb.live_btn.isEnabled())
    live_url = store.meta["trade"]["live_url_template"].format(league="X", id="Y")
    check("trade: live url shape", live_url.endswith("/X/Y/live"))
    # Guardrail invariant (data-driven so it stays valid as rows get verified):
    # a mod row is enabled if and only if its data says trade_ready.
    for base in ["Any"] + store.tablet_base_names():
        tb.set_tablet_type(base) if base != "Any" else tb.tablet_type.setCurrentIndex(0)
        app.processEvents()
        for r in tb.mod_rows:
            if r.check.isEnabled() != bool(r.mod.get("trade_ready", False)):
                check("trade: guardrail invariant (%s / %s)" % (base, r.mod["name"]),
                      False, "enabled=%s trade_ready=%s" % (
                          r.check.isEnabled(), r.mod.get("trade_ready")))
    check("trade: guardrail invariant holds for all tablet types", True)

    # ---- sources tab -----------------------------------------------------
    src = window.sources
    check("sources: registry rows", src.sources_table.rowCount() >= 15)

    # ---- settings tab: change everything and verify persistence ----------
    st = window.settings
    st.league.setCurrentText("Standard")
    st.status.setCurrentIndex(st.status.findData("available"))
    st.mode.setCurrentText("high")
    app.processEvents()
    saved = json.loads(SETTINGS_FILE.read_text(encoding="utf-8"))
    check("settings: league persisted", saved["league"] == "Standard")
    check("settings: trade type persisted (id)", saved["trade_status"] == "available")
    check("settings: budget mode persisted", saved["budget_mode"] == "high")
    st.league.setCurrentText("Conquerors of Wraeclast")
    st.status.setCurrentIndex(st.status.findData("securable"))
    st.mode.setCurrentText("budget")
    app.processEvents()
    saved = json.loads(SETTINGS_FILE.read_text(encoding="utf-8"))
    check("settings: restored defaults", saved["league"] == "Conquerors of Wraeclast"
          and saved["trade_status"] == "securable")

    # ---- Expedition Tablets returned in 0.5.5 ------------------------------
    hub_names = [hub.nav.item(i).text() for i in range(hub.nav.count())]
    check("expedition: tablet page present", "Expedition" in hub_names, str(hub_names))
    tab_titles = [window.tabs.tabText(i) for i in range(window.tabs.count())]
    check("whispers: tab renamed", "Expedition Whispers" in tab_titles, str(tab_titles))
    trade_types = [tb.tablet_type.itemText(i) for i in range(tb.tablet_type.count())]
    check("expedition: tablet present in trade builder",
          "Expedition Tablet" in trade_types, str(trade_types))
    window._goto_tablet_db("Expedition Tablet")
    check("expedition: dashboard routes to the tablet page",
          window.tabs.currentWidget() is window.tablets)
    window._goto_tablet_db("Expedition Logbook")
    check("whispers: dashboard routes expedition to whispers tab",
          window.tabs.currentWidget() is window.logbook)

    # ---- phase 8: modifier-text-first displays ----------------------------
    from PySide6.QtWidgets import QLabel, QTableWidget
    hub.nav.setCurrentRow(hub_names.index("Ritual")); app.processEvents()
    page = hub.pages.currentWidget()
    mod_lines = [l.text() for l in page.findChildren(QLabel)
                 if l.property("role") == "poe-mod"]
    check("best setup shows modifier text",
          any("#%" in t or "in Map" in t for t in mod_lines), str(mod_lines[:4]))
    way_tables = window.waystones.findChildren(QTableWidget)
    way_headers = [t.horizontalHeaderItem(0).text() for t in way_tables
                   if t.columnCount() and t.horizontalHeaderItem(0)]
    check("waystones: modifier text is first column",
          any(h.startswith("Modifier text") for h in way_headers), str(way_headers))
    ct.nav.setCurrentRow(0); app.processEvents()
    check("craft view: modifier text first column",
          ct.prefix_table.horizontalHeaderItem(0).text().startswith("Modifier text"))
    ct.nav.setCurrentRow(3); app.processEvents()
    check("modifier explorer: text first column",
          ct.mod_table.horizontalHeaderItem(0).text().startswith("Modifier text"))

    # ---- phase 8: conflict resolutions reflected in data ------------------
    # Rolls the trade site stores as negatives must become a negative maximum:
    # a positive minimum matches nothing (count-only checks, 2026-12-26).
    for base, name, sid in (
            ("Ritual Tablet", "of the Dogma", "explicit.stat_2282052746"),
            ("Ritual Tablet", "of Devotion", "explicit.stat_1345835998"),
            ("Delirium Tablet", "of the Unending", "explicit.stat_3350944114")):
        tb.set_tablet_type(base); app.processEvents()
        row = next(r for r in tb.mod_rows if r.mod["name"] == name)
        row.min_spin.setValue(25)
        check("negative rolls: %s" % name,
              row.stat_filter() == {"id": sid, "disabled": False, "value": {"max": -25}},
              str(row.stat_filter()))
        row.min_spin.setValue(0)
    tb.filter_mode.setCurrentIndex(tb.filter_mode.findText("Best Currency Juice"))
    tb.set_tablet_type("Ritual Tablet"); app.processEvents()
    row = next(r for r in tb.mod_rows if r.mod["juice_id"] == "rit_suffix_reroll_cost")
    row.min_spin.setValue(20)
    check("negative rolls: juice mode converts too",
          row.stat_filter()["value"] == {"max": -20})
    tb.filter_mode.setCurrentIndex(tb.filter_mode.findText("Manual"))
    tb.tablet_type.setCurrentIndex(0); app.processEvents()
    eternity = next(m for m in store.tablets["type_suffixes"]["Delirium Tablet"]
                    if m["name"] == "of Eternity")
    check("conflicts: eternity duplicate-ID resolved",
          eternity.get("trade_ready", False)
          and eternity.get("stat_id") == "explicit.stat_3226351972")
    conflicts = store.sources["conflicts"]
    active_conflicts = [c for c in conflicts if c.get("status") != "RESOLVED"]
    check("conflicts: only the known open ones",
          {c["id"] for c in active_conflicts} == {"C15", "C16"}, str(active_conflicts))

    # ---- phase 9: trade presets + 4-mod tablet rule ------------------------
    preset_names = [tb.preset.itemText(i) for i in range(tb.preset.count())]
    check("presets: dropdown populated (%d presets)" % (len(preset_names) - 1),
          len(preset_names) >= 9 and "Best currency chances (max 4)" in preset_names,
          str(preset_names))
    tb.preset.setCurrentIndex(preset_names.index("Best currency chances (max 4)"))
    app.processEvents()
    selected = [r for r in tb.mod_rows if r.selected()]
    check("presets: best-currency selects <= 4 mods (%d)" % len(selected),
          0 < len(selected) <= 4)
    check("presets: count mode set", tb.match_mode.currentIndex() == 1
          and tb.count_min.value() == 2)
    q = json.loads(tb.preview.toPlainText())
    check("presets: query uses count group",
          q["query"]["stats"][0]["type"] == "count"
          and q["query"]["stats"][0]["value"]["min"] == 2)
    check("presets: search buttons enabled at <=4", tb.search_btn.isEnabled())
    # force a 5th required AND selection -> both search buttons must lock
    extra = [r for r in tb.mod_rows if r.check.isEnabled() and not r.selected()]
    check("presets: a 5th selectable mod exists", len(extra) >= 1)
    tb.match_mode.setCurrentIndex(0); app.processEvents()
    extra[0].check.setChecked(True); app.processEvents()
    check("4-mod rule: AND buttons disabled at 5 required selections",
          not tb.search_btn.isEnabled() and not tb.live_btn.isEnabled())
    check("4-mod rule: AND warning shown",
          "more than 4" in tb.guard_label.text())
    tb.match_mode.setCurrentIndex(1); app.processEvents()
    check("4-mod rule: COUNT candidate pool allowed at 5",
          tb.search_btn.isEnabled() and "candidate filters" in tb.guard_label.text())
    extra[0].check.setChecked(False); app.processEvents()
    check("4-mod rule: buttons re-enabled at 4", tb.search_btn.isEnabled())
    # phase 15: experience-boosting presets
    check("presets: xp preset exists", "Experience boosting (leveling)" in preset_names
          or tb.preset.findText("Experience boosting (leveling)") >= 0)
    tb.preset.setCurrentIndex(tb.preset.findText("Experience boosting (leveling)"))
    app.processEvents()
    xp_sel = [r for r in tb.mod_rows if r.selected()]
    check("presets: xp preset selects <= 4 verified mods (%d)" % len(xp_sel),
          0 < len(xp_sel) <= 4 and all(r.check.isEnabled() for r in xp_sel))
    check("presets: xp preset includes the Experience mod",
          any("Experience gain" in r.mod["text"] for r in xp_sel))
    q = json.loads(tb.preview.toPlainText())
    check("presets: xp query includes Elevated stat id",
          any(f["id"] == "explicit.stat_57434274"
              for f in q["query"]["stats"][0]["filters"]))
    tb.preset.setCurrentIndex(tb.preset.findText("Boss experience (Overseer)"))
    app.processEvents()
    check("presets: boss-xp preset targets Overseer",
          tb.tablet_type.currentText() == "Overseer Tablet")
    q = json.loads(tb.preview.toPlainText())
    check("presets: boss-xp query includes of Conquering stat id",
          any(f["id"] == "explicit.stat_3860150265"
              for f in q["query"]["stats"][0]["filters"]))
    tb.preset.setCurrentIndex(0); app.processEvents()  # back to manual

    # ---- phase 10: tablet juice data pack + trade mode --------------------
    current_juice = [m for m in store.tablet_juice_modifiers
                     if m.get("current_game_available", True)]
    check("juice: every current modifier is searchable, retired ones are not",
          all(m.get("trade_ready") for m in current_juice)
          and not any(m.get("trade_ready") for m in store.tablet_juice_modifiers
                      if not m.get("current_game_available", True)))
    with open(DATA_DIR / "tablet_juice_currency_modifiers.csv",
              newline="", encoding="utf-8") as f:
        csv_rows = list(csv.DictReader(f))
    check("juice csv: in sync with the JSON",
          [r["id"] for r in csv_rows] == [m["id"] for m in store.tablet_juice_modifiers])
    # a preset minimum above the highest possible roll can never match
    top = {m["id"]: int(m["roll_range"].rstrip("%").split("-")[-1])
           for m in current_juice if m["roll_range"].rstrip("%").split("-")[-1].isdigit()}
    bad = [(p["id"], f["modifier_id"]) for p in store.tablet_juice_presets
           for f in p["filters"] if (f.get("min") or 0) > top.get(f["modifier_id"], 999)]
    check("juice: preset minimums are reachable", not bad, str(bad))
    mode_labels = [tb.filter_mode.itemText(i) for i in range(tb.filter_mode.count())]
    check("juice: filter modes present",
          all(x in mode_labels for x in ["Manual", "Best Currency Juice",
                                         "Budget", "High Investment"]),
          str(mode_labels))
    tb.filter_mode.setCurrentIndex(tb.filter_mode.findText("Best Currency Juice"))
    tb.tablet_type.setCurrentIndex(0); app.processEvents()
    any_juice_presets = [tb.preset.itemText(i) for i in range(tb.preset.count())]
    check("juice: 'Any' lists only all-tablet presets",
          not any("Expedition -" in p for p in any_juice_presets), str(any_juice_presets))
    tb.set_tablet_type("Breach Tablet"); app.processEvents()
    juice_presets = [tb.preset.itemText(i) for i in range(tb.preset.count())]
    check("juice: breach preset visible",
          "Breach - Density/Currency Juice" in juice_presets, str(juice_presets))
    tb.preset.setCurrentIndex(juice_presets.index("Breach - Density/Currency Juice"))
    app.processEvents()
    selected = [r for r in tb.mod_rows if r.selected()]
    check("juice: breach preset selects 5 count candidates", len(selected) == 5)
    q = json.loads(tb.preview.toPlainText())
    check("juice: query uses verified count candidates",
          q["query"]["stats"][0]["type"] == "count"
          and len(q["query"]["stats"][0]["filters"]) == 5
          and all(f["id"].startswith("explicit.stat_")
                  for f in q["query"]["stats"][0]["filters"]))
    check("juice: count candidate search enabled",
          tb.search_btn.isEnabled() and tb.live_btn.isEnabled())
    tb.filter_mode.setCurrentIndex(tb.filter_mode.findText("Manual"))
    tb.preset.setCurrentIndex(0); app.processEvents()

    # ---- phase 9: sourced craft guides + video ----------------------------
    guides = store.crafting("crafting_guides")
    check("guides: sourced guides loaded (%d)" % len(guides["guides"]),
          len(guides["guides"]) >= 11)
    check("guides: every guide credits its source",
          all(g.get("source") and g.get("credit") for g in guides["guides"]))
    check("guides: video entry credited",
          guides["video"]["credit"] == "GhazzyTV"
          and "youtube.com" in guides["video"]["embed_url"])
    ct.nav.setCurrentRow(6); app.processEvents()  # Craft Guides section
    check("guides: play-in-app button present",
          hasattr(ct, "video_btn") and ct.video_btn.isEnabled())
    check("guides: manifest counts guides",
          store.crafting("crafting_extraction_manifest")["counts"]["guides"] == len(guides["guides"]))

    # ---- phase 13: gear presets + crafting materials -----------------------
    hub = window.trade
    check("gear: trade hub has 3 sub-tabs", hub.sub.count() == 3)
    gear = hub.gear
    check("gear: 10 presets loaded", len(gear.presets) == 10)
    verified_mods = sum(1 for p in gear.presets
                        for k in ("must_have_mods", "optional_mods")
                        for m in (p.get(k) or [])
                        if isinstance(m, dict) and m.get("trade_ready"))
    check("gear: 53 mods verified with official stat IDs", verified_mods == 53,
          str(verified_mods))
    # global versions of local stats match no weapon at all (searched 2026-12-26)
    global_only = {"explicit.stat_587431675", "explicit.stat_681332047",
                   "explicit.stat_803737631"}
    check("gear: weapon presets use the weapon version of each stat",
          not any(m["trade_stat_id"] in global_only for p in gear.presets
                  if p["trade_category"] == "weapon"
                  for k in ("must_have_mods", "optional_mods") for m in p[k]))
    # marksman gloves preset: verified must-haves -> search enabled
    idx = gear.preset_combo.findText("Projectile / Marksman Gloves")
    if idx < 0:
        gear.category.setCurrentText("All"); app.processEvents()
        idx = gear.preset_combo.findText("Projectile / Marksman Gloves")
    gear.preset_combo.setCurrentIndex(idx); app.processEvents()
    check("gear: marksman search enabled (verified musts)", gear.search_btn.isEnabled())
    q = json.loads(gear.preview.toPlainText())
    check("gear: query uses official category",
          q["query"]["filters"]["type_filters"]["filters"]["category"]["option"]
          == "armour.gloves")
    check("gear: query stats all verified explicit ids",
          q["query"]["stats"][0]["filters"]
          and all(f["id"].startswith("explicit.stat_")
                  for f in q["query"]["stats"][0]["filters"]))
    gear._copy_checklist()
    check("gear: checklist copied",
          "Projectile / Marksman Gloves" in QApplication.clipboard().text())
    # 13b: full builder logic like the tablets
    check("gear: selectable mod rows built", len(gear.mod_rows) > 5)
    check("gear: unverified rows cannot be selected",
          all(r.check.isEnabled() == r.verified for r in gear.mod_rows))
    check("gear: must-haves pre-checked",
          len(gear._selected_rows()) >= 1)
    check("gear: min value flows into query",
          any(f.get("value", {}).get("min") == 2
              for f in q["query"]["stats"][0]["filters"]))
    check("gear: trade type uses official id",
          q["query"]["status"]["option"] in ("securable", "available",
                                             "online", "onlineleague", "any"))
    gear.match_mode.setCurrentIndex(1); app.processEvents()
    qc = json.loads(gear.preview.toPlainText())
    check("gear: COUNT mode builds count group",
          qc["query"]["stats"][0]["type"] == "count")
    gear.match_mode.setCurrentIndex(0); app.processEvents()
    # AND-mode 6-mod gear cap
    free = [r for r in gear.mod_rows if r.verified and not r.selected()]
    for r in free[:7 - len(gear._selected_rows())]:
        r.check.setChecked(True)
    app.processEvents()
    if len(gear._selected_rows()) > 6:
        check("gear: 6-mod AND cap disables buttons",
              not gear.search_btn.isEnabled() and not gear.live_btn.isEnabled())
        gear.match_mode.setCurrentIndex(1); app.processEvents()
        check("gear: COUNT mode allows larger candidate pool",
              gear.search_btn.isEnabled())
        gear.match_mode.setCurrentIndex(0); app.processEvents()
    for r in free:
        if r.selected():
            r.check.setChecked(False)
    app.processEvents()
    check("gear: live button present", gear.live_btn is not None)
    # a preset with no verified must-haves -> nothing pre-checked -> disabled
    def musts_verified(p):
        return any(isinstance(m, dict) and m.get("trade_ready")
                   for m in p.get("must_have_mods") or [])
    idx = -1
    for i in range(gear.preset_combo.count()):
        name = gear.preset_combo.itemText(i)
        p = next(x for x in gear.presets if x["display_name"] == name)
        if not musts_verified(p):
            idx = i
            break
    if idx >= 0:
        gear.preset_combo.setCurrentIndex(idx); app.processEvents()
        check("gear: unverified preset starts with search disabled",
              not gear.search_btn.isEnabled())
        check("gear: checklist still available", gear.copy_btn.isEnabled())
    gear.category.setCurrentText("All"); app.processEvents()
    gear.preset_combo.setCurrentIndex(gear.preset_combo.findText("Spell Caster Weapon / Focus"))
    app.processEvents()
    q = json.loads(gear.preview.toPlainText())["query"]["stats"][0]
    check("gear: caster preset matches 2 of 3 (wand OR staff damage)",
          q["type"] == "count" and q["value"]["min"] == 2 and len(q["filters"]) == 3, str(q))
    mats = hub.materials
    check("materials: 19 verified rows", mats.table.rowCount() == 19
          and all(m.get("trade_ready") for m in mats.materials))
    check("gear guide: marksman guide present",
          any("Kolr" in g["title"] for g in guides["guides"]))
    # tablet builder still reachable through the hub (delegation)
    hub.set_tablet_type("Ritual Tablet"); app.processEvents()
    check("gear: hub delegates to tablet builder",
          hub.sub.currentIndex() == 0 and hub.tablet_type.currentText() == "Ritual Tablet")

    # ---- 1.0.1 data refresh (tools/refresh_tablets.py) ----------------------
    tj = store.tablets
    ts = tj["type_suffixes"]
    expected = {"Expedition Tablet": 13, "Breach Tablet": 7, "Delirium Tablet": 9,
                "Ritual Tablet": 9, "Irradiated Tablet": 0, "Overseer Tablet": 8,
                "Abyss Tablet": 9, "Temple Tablet": 7}
    check("refresh: modifier counts match PoE2DB 1.0 pages",
          {k: len(v) for k, v in ts.items()} == expected
          and len(tj["shared_prefixes"]) == 13 and len(tj["shared_suffixes"]) == 11,
          str({k: len(v) for k, v in ts.items()}))
    live_rows = tj["shared_prefixes"] + tj["shared_suffixes"] + [
        r for v in ts.values() for r in v]
    check("refresh: every tablet modifier has an official stat ID",
          all(r["trade_ready"] and r["stat_id"].startswith("explicit.stat_")
              for r in live_rows))
    check("refresh: retired modifiers kept as history", len(tj["retired_rows"]) >= 8)
    names = {k: {r["name"] for r in v + tj["shared_prefixes"] + tj["shared_suffixes"]}
             for k, v in ts.items()}
    names["Any"] = {r["name"] for r in tj["shared_prefixes"] + tj["shared_suffixes"]}
    bad = [(p["id"], n) for p in store.trade_presets for n in p["mods"]
           if n not in names[p["tablet_type"]]]
    check("refresh: trade presets only name modifiers that exist", not bad, str(bad))
    uniq = {u["name"]: u for u in tj["uniques"] if u["trade_ready"]}
    bad = [(s["id"], n) for s in store.strategies if s["tablet_type"] in ts
           for n in s["best_mods"]
           if n not in names[s["tablet_type"]] and n not in uniq]
    check("refresh: strategies only name modifiers that exist", not bad, str(bad))
    check("refresh: same-name modifiers resolve to their own tablet",
          "Map Bosses" in store.mod_display_text("of Treasure", "Overseer Tablet")
          and "Expeditions" in store.mod_display_text("of Treasure", "Expedition Tablet"))
    stale = [f.name for f in DATA_DIR.glob("*.json")
             if '"league": "Runes of Aldur"' in f.read_text(encoding="utf-8")]
    check("refresh: no data file still targets the old league", not stale, str(stale))
    store.settings["league"] = "Runes of Aldur"; store.save_settings()
    check("settings: an ended league falls back to the current one",
          DataStore().settings["league"] == "Conquerors of Wraeclast")
    store.settings["league"] = "Conquerors of Wraeclast"; store.save_settings()

    # ---- phase 16: modifier stacking indicator -----------------------------
    tj16 = store.tablets
    check("stack16: classification marker present",
          "_stacking_classification" in tj16)
    all_rows16 = (tj16["shared_prefixes"] + tj16["shared_suffixes"]
                  + [r for v in tj16["type_suffixes"].values() for r in v]
                  + tj16["uniques"])
    check("stack16: every row classified",
          all(r.get("stacking") in ("stacks", "stacks_flat", "stacks_chance",
                                    "redundant", "unknown") for r in all_rows16))
    check("stack16: every row carries a stacking note",
          all(r.get("stacking_note") for r in all_rows16))
    # sanity anchors
    breeding16 = next(r for r in tj16["shared_prefixes"] if r["name"] == "Breeding")
    treasures16 = next(r for r in tj16["type_suffixes"]["Abyss Tablet"]
                       if r["name"] == "of Treasures")
    fbt16 = next(u for u in tj16["uniques"] if u["name"] == "Forgotten By Time")
    check("stack16: increased-% mod stacks / fixed 'twice' unknown / boolean unique redundant",
          breeding16["stacking"] == "stacks" and treasures16["stacking"] == "unknown"
          and fbt16["stacking"] == "redundant")
    # UI: checking a stackable row turns it green; unknown row stays neutral
    tb.preset.setCurrentIndex(0); app.processEvents()
    tb.tablet_type.setCurrentIndex(0); app.processEvents()
    row_stack = next(r for r in tb.mod_rows if r.mod["name"] == "Breeding")
    row_stack.check.setChecked(True); app.processEvents()
    check("stack16: checked stackable row turns green",
          "7ddc8f" in row_stack.check.styleSheet())
    row_stack.check.setChecked(False); app.processEvents()
    check("stack16: unchecking clears the color",
          row_stack.check.styleSheet() == "")
    tb.set_tablet_type("Abyss Tablet"); app.processEvents()
    row_unk = next(r for r in tb.mod_rows if r.mod["name"] == "of Treasures")
    if row_unk.check.isEnabled():
        row_unk.check.setChecked(True); app.processEvents()
        check("stack16: unknown-stacking row stays neutral when checked",
              "7ddc8f" not in row_unk.check.styleSheet())
        row_unk.check.setChecked(False); app.processEvents()
    tb.tablet_type.setCurrentIndex(0); app.processEvents()

    # ---- phase 8: theme switching -----------------------------------------
    st.theme.setCurrentText("PoE Gold (default)"); app.processEvents()
    st.theme.setCurrentText("Abyss Blue"); app.processEvents()
    check("theme: stylesheet applied", "#0d1218" in app.styleSheet())
    saved = json.loads(SETTINGS_FILE.read_text(encoding="utf-8"))
    check("theme: persisted", saved.get("theme") == "Abyss Blue")
    check("theme: poe tooltip stays game-styled", "#050505" in app.styleSheet())
    st.theme.setCurrentText("PoE Gold (default)"); app.processEvents()
    check("theme: restored default", "#16130f" in app.styleSheet())

    # ---- resize behavior --------------------------------------------------
    window.resize(1366, 850); app.processEvents()
    window.resize(2200, 1300); app.processEvents()
    check("window resize small->large", True)
    check("window minimum size enforced",
          window.minimumWidth() >= 1200 and window.minimumHeight() >= 800)

    print("\nALL %d CHECKS PASSED" % len(PASSED))


if __name__ == "__main__":
    run()
