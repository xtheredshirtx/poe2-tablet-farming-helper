# Tablet Farming Helper for Path of Exile 2

A free Windows app that helps you pick a farm, buy the right tablets and gear, set up your loot filter, and price items without leaving the game.

**[Download the installer](https://github.com/xtheredshirtx/poe2-tablet-farming-helper/releases/latest)** · **[Watch the 3-minute video](https://github.com/xtheredshirtx/poe2-tablet-farming-helper/releases/latest/download/How-it-works.mp4)**

> This product isn't affiliated with or endorsed by Grinding Gear Games in any way.

![Dashboard](screenshots/dashboard.jpg)

## What it does

### Price items in the game
Point at an item and press **Ctrl+C**. Its price opens beside it, with the cheapest similar items. **Ctrl+Alt+C** also copies the modifier tiers, so the app picks better ones to match. Change what has to match right in the popup.

![Price check](screenshots/price-check.jpg)

### Restyle your loot filter
Every item in your own filter is listed the way it looks when it drops. Change the sound, size, beam or colours of one item, several, or a whole group, and drag in your own sound files. **Your original filter is never changed.** When a new season starts, move your look onto the new filter.

![Loot filter](screenshots/loot-filter.jpg)

### Find the right tablets
Pick what you want to farm and the right rolls are chosen for you. Set the lowest roll you will accept, then open the matching trade search.

![Tablets](screenshots/tablets.jpg)

### Read Waystones at a glance
Say what you are after and cross out what hurts your build. The best modifiers come first.

![Waystones](screenshots/waystones.jpg)

### And more
- **Expedition:** tick the rumours you are offered and see which to take
- **Atlas:** the master options that suit what you are doing
- **Gear:** trade searches for any kind of item, with ready-made ones to start from
- **Crafting:** what an item can roll at its item level, bases, essences, currency prices and guides

![Crafting](screenshots/crafting.jpg)

## Install

1. Download `TabletFarmingHelper-Setup.exe` from the [latest release](https://github.com/xtheredshirtx/poe2-tablet-farming-helper/releases/latest).
2. Run it. Windows may warn you, because the app is not signed: click **More info**, then **Run anyway**. The release page lists the file's SHA-256 checksum, and all the code is here.
3. Click **Next**, **Install** and **Finish**.

You need Windows 10 or 11 (64-bit). For the in-game popup, run the game in English, in a window or windowed fullscreen, and keep the app running.

## What it does and does not touch

- It reads an item only after **you** copy it. It never reads the game's memory or files, and never sends keys or clicks to the game.
- One trade search for each click or copied item. No background searching, and it stays under the trade site's limits.
- Price checks use the same address the official trade website uses, which Grinding Gear Games does not document or support for apps. Like other price checkers, it could stop working or stop being allowed.
- No account, login, ads or tracking. It contacts the trade site for searches and poe2scout for currency prices.
- Prices are asking prices, not sales. Farming profits and ratings are players' opinions.

## Problems and ideas

[Open an issue](https://github.com/xtheredshirtx/poe2-tablet-farming-helper/issues) and say what you did, what happened, and the app version (at the bottom of Settings). For a price check problem, paste the copied item text too.

## Build it yourself

C++23 and Qt 6. See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

The earlier Python version is still available under the [older releases](https://github.com/xtheredshirtx/poe2-tablet-farming-helper/releases).

## Thanks

Data and ideas from [PoE2DB](https://poe2db.tw), [Craft of Exile](https://www.craftofexile.com), [poe2scout](https://poe2scout.com), [Farm of Exile](https://farmofexile.com/poe2), [poe2wiki](https://www.poe2wiki.net) and [NeverSink](https://www.filterblade.xyz), and crafting guides based on [GhazzyTV](https://www.youtube.com/watch?v=HfFkmE_t4SA). More in [docs/DATA_SOURCE_REGISTRY.md](docs/DATA_SOURCE_REGISTRY.md).

## Licence

The app's code is under the [MIT License](LICENSE). Qt and FFmpeg keep their own licences: see [LICENSES.txt](LICENSES.txt).
