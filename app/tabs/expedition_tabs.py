"""Expedition Whispers tab: rumours, Sagas, runes and which tablets to use."""
from PySide6.QtWidgets import (
    QGroupBox, QLabel, QScrollArea, QVBoxLayout, QWidget,
)

from ..widgets import dim, header, make_table, patch_bar, warn_panel


def _scrollable(inner):
    scroll = QScrollArea()
    scroll.setWidgetResizable(True)
    scroll.setWidget(inner)
    return scroll


class LogbookPlannerTab(QWidget):
    def __init__(self, store, parent=None):
        super().__init__(parent)
        self.store = store
        outer = QVBoxLayout(self)
        inner = QWidget()
        lay = QVBoxLayout(inner)

        lay.addWidget(header("Expedition Whispers Knowledge Base", "h1"))
        lay.addWidget(patch_bar(store.patch_banner()))
        owner_note = store.expedition.get("_owner_update")
        notes = [
            store.expedition["_credits"],
            "Ranks are community opinion from the first days of 1.0 and depend on prices.",
        ]
        if owner_note:
            notes.insert(0, owner_note)
        lay.addWidget(warn_panel(notes))

        self._add_current_juice_rule(lay)

        changes = QGroupBox("Official Expedition changes since 0.5.5")
        changes_lay = QVBoxLayout(changes)
        for line in store.expedition["official_changes"]:
            lbl = QLabel("• " + line)
            lbl.setWordWrap(True)
            changes_lay.addWidget(lbl)
        lay.addWidget(changes)

        lay.addWidget(header("Expedition tablet setups (community)"))
        lay.addWidget(make_table(
            ["Goal", "Setup", "Trade stat IDs", "Confidence"],
            [[t["goal"], t["setup"], ", ".join(t["stat_ids"]), t["confidence"]]
             for t in store.expedition["tablet_setups"]],
            stretch_column=1, expand=True))

        lay.addWidget(header("Whisper rankings — what each whisper means and its value"))
        rumours = store.expedition["rumours"]
        self.rumours_table = make_table(
            ["Rank*", "Type", "Whisper", "Map", "Reward", "What it means", "How to use it"],
            [[r["rank"], r["type"], r["rumour"], r["map"], r["mods"],
              r["details"], r["note"]] for r in rumours],
            ["conflict" if r["rank"] == "D" else "confirmed" for r in rumours],
            stretch_column=5, expand=True)
        lay.addWidget(self.rumours_table)

        lay.addWidget(header("Runes to chain on Remnants (community)"))
        lay.addWidget(make_table(
            ["Priority", "Rune"],
            [[r["priority"], r["remnant"]]
             for r in store.expedition["remnant_priority"]],
            stretch_column=1, expand=True))
        lay.addWidget(dim(store.expedition["remnant_rule"]))
        lay.addWidget(warn_panel(store.expedition["avoid_warnings"]))

        lay.addWidget(header("Sagas (community)"))
        sagas = store.expedition["sagas"]
        self.sagas_table = make_table(
            ["Saga", "Target", "Rank*", "Note", "Usage rule"],
            [[s["name"], s["target"], s["rank"], s["note"], s["rule"]]
             for s in sagas],
            stretch_column=4, expand=True)
        lay.addWidget(self.sagas_table)

        lay.addWidget(header("Tips"))
        for tip in store.expedition["tips"]:
            lbl = QLabel("• " + tip)
            lbl.setWordWrap(True)
            lay.addWidget(lbl)

        gvs = store.expedition["grand_vs_standard"]
        box = QGroupBox("Grand Expeditions vs normal maps")
        box_lay = QVBoxLayout(box)
        box_lay.addWidget(QLabel("Normal: " + gvs["standard"]))
        box_lay.addWidget(QLabel("Grand: " + gvs["grand"]))
        warn = QLabel("⚠ Open question: " + gvs["open_question"])
        warn.setProperty("role", "warn")
        for lbl in box.findChildren(QLabel):
            lbl.setWordWrap(True)
        box_lay.addWidget(warn)
        lay.addWidget(box)
        lay.addStretch(1)
        outer.addWidget(_scrollable(inner))

    def _add_current_juice_rule(self, lay):
        rule = self.store.expedition.get("current_juice_rule")
        if not rule:
            return

        box = QGroupBox(rule["title"])
        box_lay = QVBoxLayout(box)
        self.expedition_juice_summary = QLabel(rule["summary"])
        self.expedition_juice_summary.setWordWrap(True)
        box_lay.addWidget(self.expedition_juice_summary)
        box_lay.addWidget(dim(rule["current_game_rule"]))

        mods_by_id = {m["id"]: m for m in self.store.tablet_juice_modifiers}
        rows = []
        status = []
        for target in rule.get("recommended_other_tablet_filters", []):
            mod = mods_by_id.get(target["modifier_id"], {})
            min_roll = mod.get("recommended_min_roll_for_filter")
            min_text = "" if min_roll is None else str(min_roll)
            risk = target.get("risk") or mod.get("risk_level") or "low"
            rows.append([
                target["label"],
                mod.get("modifier_text", target["modifier_id"]),
                min_text,
                mod.get("currency_juice_rating", ""),
                risk.upper(),
                target["why"],
            ])
            status.append("conflict" if risk == "high" else "confirmed")
        self.expedition_juice_table = make_table(
            ["Use", "Irradiated / shared modifier", "Min", "Rating*", "Risk", "Why"],
            rows, status, stretch_column=5, expand=True)
        box_lay.addWidget(self.expedition_juice_table)

        presets_by_id = {p["id"]: p for p in self.store.tablet_juice_presets}
        preset_rows = []
        for rec in rule.get("recommended_current_presets", []):
            preset = presets_by_id.get(rec["preset_id"], {})
            preset_rows.append([
                rec["label"],
                preset.get("tablet_type", "All tablets"),
                preset.get("mode", ""),
                rec["why"],
            ])
        if preset_rows:
            box_lay.addWidget(make_table(
                ["Preset", "Tablet type", "Mode", "When to use"],
                preset_rows, stretch_column=3, expand=True))

        master_rows = [
            [m["master"], m["node"], m["why"]]
            for m in rule.get("atlas_master_support", [])
        ]
        if master_rows:
            box_lay.addWidget(make_table(
                ["Master", "Node", "Why"],
                master_rows, stretch_column=2, expand=True))
        lay.addWidget(box)
