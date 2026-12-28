cmake_minimum_required(VERSION 3.20)
project(Chess_Engine)

set(CMAKE_CXX_STANDARD 20)

# Die Programme in tools/ und tests/ binden die Header aus dem Projektordner ein ("board.h" usw.).
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# Ohne CMAKE_BUILD_TYPE kompiliert CMake OHNE Optimierung (-O0) -- die Engine
# laeuft dann ca. 3x langsamer. Deshalb Release als Standard, falls nichts gewaehlt ist.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG -mpopcnt")

# Link-Time-Optimization: erlaubt Inlining ueber .cpp-Grenzen (make_move,
# is_square_attacked usw. in die Suche).
include(CheckIPOSupported)
check_ipo_supported(RESULT IPO_OK OUTPUT IPO_MSG)
if(IPO_OK)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
endif()

set(ENGINE_CORE
        board.cpp attacks.cpp magic.cpp zobrist.cpp weights.cpp
        moves.cpp engine.cpp book.cpp
        syzygy.cpp    # Syzygy-Endspieltabellen (enthaelt Fathom)
)

# Threads fuer die Mehrkern-Suche (Lazy SMP).
find_package(Threads REQUIRED)

add_executable(Chess_Engine main.cpp uci.cpp ${ENGINE_CORE})
target_link_libraries(Chess_Engine PRIVATE Threads::Threads)
target_link_options(Chess_Engine PRIVATE -static-libgcc -static-libstdc++)

# Testwerkzeuge und Tuning-Werkzeuge. Sie werden nur gebaut, wenn explizit angefordert
# (z.B. Ziel "tuner" in CLion waehlen) und nur angelegt, wenn die Quelldateien im Projekt
# liegen -- fehlen die Ordner tests/ oder tools/, baut die Engine trotzdem normal.
function(add_tool name source)
    # Die Datei wird in tools/ bzw. tests/ gesucht, ersatzweise direkt im Projektordner.
    get_filename_component(base_name ${source} NAME)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
        set(tool_source ${source})
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${base_name}")
        set(tool_source ${base_name})
    endif()
    if(tool_source)
        add_executable(${name} EXCLUDE_FROM_ALL ${tool_source} ${ENGINE_CORE})
        target_link_libraries(${name} PRIVATE Threads::Threads)
        # Wie bei Chess_Engine: C++-Laufzeit einbinden und libwinpthread-1.dll danebenlegen,
        # damit die Tools auch ausserhalb von CLion (Eingabeaufforderung) starten.
        target_link_options(${name} PRIVATE -static-libgcc -static-libstdc++)
        add_custom_command(TARGET ${name} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "C:/Program Files/JetBrains/CLion 2026.2.1/bin/mingw/bin/libwinpthread-1.dll"
                $<TARGET_FILE_DIR:${name}>
        )
    else()
        message(STATUS "${base_name} nicht gefunden -- Ziel '${name}' wird uebersprungen")
    endif()
    unset(tool_source)
endfunction()

add_tool(perft   tests/perft.cpp)
add_tool(bench   tests/bench.cpp)
add_tool(datagen tools/datagen.cpp)
add_tool(tuner   tools/tuner.cpp)

add_custom_command(TARGET Chess_Engine POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "C:/Program Files/JetBrains/CLion 2026.2.1/bin/mingw/bin/libwinpthread-1.dll"
        $<TARGET_FILE_DIR:Chess_Engine>
)
