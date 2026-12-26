# Project Status

PoE2 Tablet Farming Helper is a public work-in-progress prototype.

## Current Version

- App version: `1.0.1-phase17`
- Patch/data basis: Path of Exile 2 `1.0.1 Hotfix 5` (Conquerors of Wraeclast, verified 2026-12-26)
- Last local test pass before public packaging: `python tools/full_app_test.py` -> `ALL 149 CHECKS PASSED`

## What Is Implemented

- Dashboard with strategy cards and confidence labels.
- Tablet pages for current tablet types.
- Waystone Optimizer with sourced modifier/danger tags.
- Crafting database from Craft of Exile POE2 beta data.
- Crafting guides from credited community sources.
- Expedition Whispers knowledge tab.
- Atlas Masters reference.
- Tablet trade search builder with official trade2 query generation.
- Gear preset trade builder with selectable modifier rows, min values, AND/COUNT modes, JSON preview, and live-search URL support.
- Crafting material quick searches by verified item names.
- Source Confidence tab with resolved conflict history and guardrails.

## Known Limitations

- This is not a final farming-profit calculator.
- Strategy rankings and "best setup" labels are community opinion, not official data.
- Market value and economy data can go stale quickly.
- Official `?q=` trade deep-link behavior is still treated as unverified; the app uses single user-triggered search-creation POSTs instead.
- Omen effect text and some third-party crafting details still need in-game verification.
- Craft of Exile data is third-party and can lag behind official patches.

## Permanent Guardrails

- No trade listing scraping.
- No polling.
- No background searches.
- No invented stat IDs.
- Unverified rows remain visible but disabled for one-click search.
- Conflict and source labels should be preserved instead of silently choosing a winner.

## Expedition

Expedition Tablets returned in official patch 0.5.5 with a new modifier pool. They have a tablet page and trade searches again. The 0.5.4 modifiers are kept only as retired history.
