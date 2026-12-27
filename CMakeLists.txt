cmake_minimum_required(VERSION 3.25)
project(FarmingHelper VERSION 2.1.1 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  add_compile_options(/W4 /wd4702 /permissive- /utf-8 /external:anglebrackets /external:W0)
endif()

# Plain C++: no Qt, so the rules can be tested without the interface.
add_library(core STATIC core/loot_filter.cpp core/loot_filter.h)
target_include_directories(core PUBLIC core)

enable_testing()
add_executable(core_tests tests/loot_filter_tests.cpp)
target_link_libraries(core_tests PRIVATE core)
add_test(NAME core_tests COMMAND core_tests)

# Point CMAKE_PREFIX_PATH at Qt (for example E:/Qt).
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2 Multimedia Network ShaderTools)
qt_standard_project_setup(REQUIRES 6.8)

configure_file(app/app.rc.in app.rc @ONLY)
qt_add_executable(FarmingHelper WIN32 app/main.cpp "${CMAKE_BINARY_DIR}/app.rc")
set_source_files_properties("${CMAKE_BINARY_DIR}/app.rc" PROPERTIES OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/app/icon/app.ico")
target_compile_definitions(FarmingHelper PRIVATE APP_VERSION="${PROJECT_VERSION}")
set_target_properties(FarmingHelper PROPERTIES OUTPUT_NAME "Tablet Farming Helper")
target_include_directories(FarmingHelper PRIVATE app)

set(qml Main Dashboard PriceCheckPage PriceLines PriceOffers PricePopup FilterItems SettingsPage TabletGoals TabletRolls WaystonePlan ExpeditionPicks AtlasMasters GearFinder CraftingBench ModPool LootFilter FilterRules FilterSounds FilterSeason LookEditor SoundPicker PlayButton Unsaved Stone Strip
  Theme Words Roll Counter Amount Choice Drop Find Tick Bar TextButton)
foreach(name IN LISTS qml)
  set_source_files_properties(app/qml/${name}.qml PROPERTIES QT_RESOURCE_ALIAS ${name}.qml)
  list(APPEND qml_files app/qml/${name}.qml)
endforeach()
set_source_files_properties(app/qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(FarmingHelper
  URI Farming
  QML_FILES ${qml_files}
  SOURCES app/farms.h app/farms.cpp app/tablets.h app/tablets.cpp app/waystones.h app/waystones.cpp
    app/expedition.h app/expedition.cpp app/atlas.h app/atlas.cpp app/gear.h app/gear.cpp
    app/crafting.h app/crafting.cpp app/item.h app/item.cpp app/filter_studio.h app/filter_studio.cpp app/price_check.h app/price_check.cpp
    app/options.h app/options.cpp app/clipboard_watch.h app/clipboard_watch.cpp app/game_popup.h app/game_popup.cpp
    app/trade.h app/trade.cpp app/prices.h app/prices.cpp)
set(data_files app/data/farms.json app/data/tablets.json app/data/tablet_goals.json app/data/strategies.json
  app/data/waystones.json app/data/crafting.json app/data/guides.json
  app/data/expedition.json app/data/atlas.json app/data/gear.json app/data/gear_searches.json
  app/data/trade_stats.json)
qt_add_resources(FarmingHelper data PREFIX /data BASE app/data FILES ${data_files})
# Compiled for Direct3D at build time: on the PC of a user it would delay the first start.
qt_add_shaders(FarmingHelper shaders PRECOMPILE PREFIX /shaders BASE app/shaders
  FILES app/shaders/stone.frag app/shaders/floor.frag OUTPUTS tablet.frag.qsb floor.frag.qsb)
qt_add_shaders(FarmingHelper waystone_shader PRECOMPILE PREFIX /shaders BASE app/shaders DEFINES "WAYSTONE=1"
  FILES app/shaders/stone.frag OUTPUTS waystone.frag.qsb)
qt_add_shaders(FarmingHelper master_shader PRECOMPILE PREFIX /shaders BASE app/shaders DEFINES "MASTER=1"
  FILES app/shaders/stone.frag OUTPUTS master.frag.qsb)
qt_add_shaders(FarmingHelper remnant_shader PRECOMPILE PREFIX /shaders BASE app/shaders DEFINES "REMNANT=1"
  FILES app/shaders/stone.frag OUTPUTS remnant.frag.qsb)

target_link_libraries(FarmingHelper PRIVATE core Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia Qt6::Network)

# The recorder of the walkthrough video, never part of the app people get.
option(TOUR "Add --tour <folder> <script.txt>" OFF)
if(TOUR)
  target_sources(FarmingHelper PRIVATE tools/tour/tour.cpp tools/tour/tour.h)
  target_include_directories(FarmingHelper PRIVATE tools/tour)
  target_compile_definitions(FarmingHelper PRIVATE TOUR)
  find_package(Qt6 REQUIRED COMPONENTS GuiPrivate)
  target_link_libraries(FarmingHelper PRIVATE Qt6::GuiPrivate)
endif()

# Rebuilds app/data/crafting.json from Craft of Exile files; see the top of the source.
qt_add_executable(make_crafting_data EXCLUDE_FROM_ALL tools/make_crafting_data.cpp)
target_link_libraries(make_crafting_data PRIVATE Qt6::Core)
qt_add_executable(make_gear_data EXCLUDE_FROM_ALL tools/make_gear_data.cpp tools/source_files.h)
target_link_libraries(make_gear_data PRIVATE Qt6::Core)

# Draws the icon and the installer pictures; see the top of the source.
qt_add_executable(make_icon EXCLUDE_FROM_ALL tools/make_icon.cpp)
qt_add_shaders(make_icon icon_shader PRECOMPILE PREFIX /shaders BASE app/shaders DEFINES "ICON=1"
  FILES app/shaders/stone.frag OUTPUTS icon.frag.qsb)
target_link_libraries(make_icon PRIVATE Qt6::Quick)

# Finds the C++ runtime DLLs, which not every PC has.
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)
qt_add_executable(make_stat_data EXCLUDE_FROM_ALL tools/make_stat_data.cpp tools/source_files.h)
target_link_libraries(make_stat_data PRIVATE Qt6::Core)

add_custom_target(package_app
  COMMAND ${CMAKE_COMMAND} -E rm -rf "${CMAKE_SOURCE_DIR}/dist/Tablet Farming Helper"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/dist/Tablet Farming Helper"
  COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:FarmingHelper>" "${CMAKE_SOURCE_DIR}/LICENSES.txt" ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} "${CMAKE_SOURCE_DIR}/dist/Tablet Farming Helper"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/licenses" "${CMAKE_SOURCE_DIR}/dist/Tablet Farming Helper/licenses"
  COMMAND "$<TARGET_FILE_DIR:Qt6::qmake>/windeployqt.exe" --release --no-translations --no-system-dxc-compiler --no-compiler-runtime --skip-plugin-types qmltooling --qmldir "${CMAKE_SOURCE_DIR}/app/qml" "${CMAKE_SOURCE_DIR}/dist/Tablet Farming Helper/Tablet Farming Helper.exe"
  DEPENDS FarmingHelper VERBATIM)

set(programs_x86 "ProgramFiles(x86)")
find_program(ISCC ISCC PATHS "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6" "$ENV{${programs_x86}}/Inno Setup 6" "$ENV{ProgramFiles}/Inno Setup 6")
if(ISCC)
  add_custom_target(package_installer
    COMMAND "${ISCC}" /Qp "/DVersion=${PROJECT_VERSION}" "${CMAKE_SOURCE_DIR}/installer/setup.iss" VERBATIM)
  add_dependencies(package_installer package_app)
endif()

qt_add_executable(pages_tests tests/pages_tests.cpp app/filter_studio.h app/filter_studio.cpp app/farms.h app/farms.cpp app/tablets.h app/tablets.cpp
  app/expedition.h app/expedition.cpp app/atlas.h app/atlas.cpp app/gear.h app/gear.cpp
  app/waystones.h app/waystones.cpp app/crafting.h app/crafting.cpp app/item.h app/item.cpp app/price_check.h app/price_check.cpp
  app/options.h app/options.cpp app/clipboard_watch.h app/clipboard_watch.cpp app/trade.h app/trade.cpp app/prices.h app/prices.cpp)
target_include_directories(pages_tests PRIVATE app)
qt_add_resources(pages_tests test_data PREFIX /data BASE app/data FILES ${data_files})
target_link_libraries(pages_tests PRIVATE core Qt6::Multimedia Qt6::Gui Qt6::Network Qt6::Qml)
add_test(NAME pages_tests COMMAND pages_tests)

# Development only: checks app/item.cpp against saved trade listings; see the source.
qt_add_executable(item_probe EXCLUDE_FROM_ALL tests/item_probe.cpp app/item.h app/item.cpp app/price_check.h app/price_check.cpp
  app/options.h app/options.cpp app/clipboard_watch.h app/clipboard_watch.cpp app/trade.h app/trade.cpp app/prices.h app/prices.cpp)
target_include_directories(item_probe PRIVATE app)
qt_add_resources(item_probe probe_data PREFIX /data BASE app/data FILES app/data/trade_stats.json)
target_link_libraries(item_probe PRIVATE Qt6::Gui Qt6::Network Qt6::Qml)
