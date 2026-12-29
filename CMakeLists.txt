cmake_minimum_required(VERSION 3.16)

project(NexusLocal
    VERSION 0.1.0
    DESCRIPTION "NEXUS LOCAL — launcher de jeux 100 % local"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# AUTOMOC/AUTORCC : aucun Q_OBJECT dans nos classes, mais activation
# standard (moc devient utile si des slots sont ajoutés plus tard).
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Type de build" FORCE)
endif()

# ---------------------------------------------------------------------------
# Cœur indépendant de l'interface (testable sans écran)
# ---------------------------------------------------------------------------
add_library(nexus_core STATIC
    src/core/game_entry.cpp
    src/core/library_store.cpp
    src/core/app_settings.cpp
    src/core/data_paths.cpp
    src/core/format_utils.cpp
    src/core/folder_scanner.cpp
    src/core/process_launcher.cpp
    src/core/library_stats.cpp
)
target_include_directories(nexus_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(nexus_core PUBLIC Qt6::Core)
target_compile_definitions(nexus_core PRIVATE
    QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII)

# ---------------------------------------------------------------------------
# Application Qt Widgets
# ---------------------------------------------------------------------------
set(APP_SOURCES
    src/app/main.cpp
    src/app/launcher_window.cpp
    src/app/game_dialog.cpp
    src/app/scan_dialog.cpp
    src/app/settings_dialog.cpp
    resources.qrc
)

if(WIN32)
    add_executable(nexus_local WIN32 ${APP_SOURCES})
elseif(APPLE)
    add_executable(nexus_local MACOSX_BUNDLE ${APP_SOURCES})
else()
    add_executable(nexus_local ${APP_SOURCES})
endif()

target_link_libraries(nexus_local PRIVATE nexus_core Qt6::Gui Qt6::Widgets)
target_compile_definitions(nexus_local PRIVATE
    NEXUS_LOCAL_VERSION="${PROJECT_VERSION}"
    QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII)
target_compile_options(nexus_local PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall;-Wextra>)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${APP_SOURCES})

# ---------------------------------------------------------------------------
# Tests du cœur (optionnel, désactivable)
# ---------------------------------------------------------------------------
option(NEXUS_BUILD_TESTS "Compiler les tests du cœur" ON)
if(NEXUS_BUILD_TESTS)
    enable_testing()
    add_executable(nexus_core_tests tests/core_tests.cpp)
    target_link_libraries(nexus_core_tests PRIVATE nexus_core)
    add_test(NAME nexus_core_tests COMMAND nexus_core_tests)
endif()

# ---------------------------------------------------------------------------
# Installation (le déploiement Qt — windeployqt/macdeployqt — est documenté
# dans le README ; l'installation système copierait aussi les plugins Qt).
# ---------------------------------------------------------------------------
include(GNUInstallDirs)
install(TARGETS nexus_local
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES assets/style.qss DESTINATION ${CMAKE_INSTALL_DATADIR}/nexus-local)
