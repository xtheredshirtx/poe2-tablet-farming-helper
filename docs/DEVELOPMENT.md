# Building and working on the app

The C++ and Qt Quick version of the Path of Exile 2 farming helper.

- `core/` loot filter engine, plain C++ with no Qt
- `app/` the app: one class for each page (`farms`, `tablets`, `waystones`, `expedition`, `atlas`, `gear`, `crafting`, `filter_studio`, `price_check`), `item` (reads items copied in the game), shared `trade` search and `prices`, `qml/` pages, `shaders/` 3D scenes, `data/`
- `tests/` checks for the engine and for the pages
- `tools/` rebuilds `app/data/crafting.json` and `gear.json` after a patch

## Build

Needs Visual Studio 2022 C++ tools, CMake and Qt 6.8 or later with Multimedia and Shader Tools. `fxc.exe` from the Windows SDK must be on the PATH: shaders are compiled at build time, because compiling them on first start is slow.

```
cmake -S . -B build -DCMAKE_PREFIX_PATH=E:/Qt
cmake --build build --config Release
build\Release\core_tests.exe [some.filter]
build\Release\pages_tests.exe
```

`cmake --build build --config Release --target package_app` makes a folder in `dist/` that runs on other PCs.

`--target package_installer` also makes `dist/Tablet Farming Helper Setup.exe` (needs Inno Setup 6.7; script in `installer/`). Raise the version in `CMakeLists.txt` for each release and never change `AppId`.

`make_icon app/icon` redraws the icon and the installer pictures from the 3D tablet. Run it only to change the look.

`"Tablet Farming Helper.exe" --shots <folder> [some.filter] [1440x900]` saves pictures of each page. It also saves a copy next to that filter, so use a test folder.

## Rules

- Never write to a filter the app did not make. The first save makes a copy; later saves update that copy (`FilterStudio::ours`) and back it up first.
- Changes to one item split it out of its rule, so the other items keep their look (`FilterStudio::edit`).
- The popup over the game must never take focus or send keys to the game. It only reacts to items the player copies.
- Moving a look to a new season replaces lines and never adds a second sound or colour. NeverSink's `$type->` and `$tier->` tags pair the rules.
- `splitOut` gives one item its own rule and marks it with `only->"name"`.
- Roll ranges come from `tablets.json`, never from `farms.json`.
- The trade site stores "reduced" rolls as negative numbers (`trade_value_inverted`).
- One trade search per click or copied item. No polling. `mindLimits` stops one short of the site's limits.
- In QML, call `row(i)` as `revision >= 0 ? row(i) : ({})`. A bare read of `revision` is optimised away and the row stops updating.
- Modifiers that need a special source (Desecrated, Genesis Tree and so on) are never mixed with ordinary ones.
- This project uses no Python.

The trade site's modifier texts are in `app/data/trade_stats.json`. After a patch, rebuild it with `make_stat_data` from the saved `trade2_stats.json` and `trade2_items.json`. `item_probe` compares saved real listings with what the app reads.

## Walkthrough video

`tools/tour/` makes it from the real app. `voice.sh` speaks `script.txt` with Kokoro (free, Apache 2.0, voice "Heart") through sherpa-onnx (both in `../Voice Heart (Kokoro)/`); words it does not know go in `say.txt`. Then a build with `-DTOUR=ON` (in its own folder, `build-tour`) records with `--tour <folder> <script.txt>`. The folder needs `voice/`, `filters/` with a demo filter called `My loot filter.filter`, `app-512.png`, `setup-1.png` and `setup-2.png`. Never record with a personal filter.
