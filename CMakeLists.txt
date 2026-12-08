cmake_minimum_required(VERSION 3.20)

project(stud_sys VERSION 1.0.0 LANGUAGES C)

include(CTest)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

set(STUDSYS_LANG "PL" CACHE STRING "TUI language: PL or EN")
set_property(CACHE STUDSYS_LANG PROPERTY STRINGS PL EN)
option(STUDSYS_MQTT "Enable MQTT support through Eclipse Paho MQTT C" OFF)
option(STUDSYS_WERROR "Treat compiler warnings as errors" OFF)

string(TOUPPER "${STUDSYS_LANG}" STUDSYS_LANG_NORMALIZED)
if(NOT STUDSYS_LANG_NORMALIZED MATCHES "^(PL|EN)$")
    message(FATAL_ERROR "STUDSYS_LANG must be PL or EN (got: ${STUDSYS_LANG})")
endif()

# ncursesw: ramki i znaki Unicode (styl Turbo Vision). Systemowe libncurses
# w macOS SDK ma szerokie funkcje, ale nie ma osobnego ncursesw - wtedy
# szukamy zwyklej nazwy.
set(CURSES_NEED_NCURSES TRUE)
set(CURSES_NEED_WIDE TRUE)
find_package(Curses QUIET)
if(NOT CURSES_FOUND AND APPLE)
    unset(CURSES_INCLUDE_PATH CACHE)
    unset(CURSES_CURSES_LIBRARY CACHE)
    unset(CURSES_NCURSES_LIBRARY CACHE)
    set(CURSES_NEED_WIDE FALSE)
    find_package(Curses REQUIRED)
elseif(NOT CURSES_FOUND)
    message(FATAL_ERROR "ncursesw not found (Debian/Ubuntu: libncurses-dev)")
endif()

add_library(studsys_build_options INTERFACE)
target_include_directories(studsys_build_options INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/blank"
    "${CMAKE_CURRENT_SOURCE_DIR}/opcjesys"
    ${CURSES_INCLUDE_DIRS}
)
target_compile_definitions(studsys_build_options INTERFACE
    _NCURSES_
    "LANG_${STUDSYS_LANG_NORMALIZED}"
)
target_compile_options(studsys_build_options INTERFACE
    $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall>
    $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wextra>
)
if(STUDSYS_WERROR)
    target_compile_options(studsys_build_options INTERFACE
        $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Werror>
    )
endif()
target_link_libraries(studsys_build_options INTERFACE ${CURSES_LIBRARIES})
if(UNIX)
    target_link_libraries(studsys_build_options INTERFACE m)
endif()

if(STUDSYS_MQTT)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(PAHO_MQTT QUIET IMPORTED_TARGET paho-mqtt3c)
    endif()

    if(TARGET PkgConfig::PAHO_MQTT)
        target_link_libraries(studsys_build_options INTERFACE PkgConfig::PAHO_MQTT)
    else()
        find_path(PAHO_MQTT_INCLUDE_DIR MQTTClient.h)
        find_library(PAHO_MQTT_LIBRARY NAMES paho-mqtt3c)
        if(NOT PAHO_MQTT_INCLUDE_DIR OR NOT PAHO_MQTT_LIBRARY)
            message(FATAL_ERROR
                "STUDSYS_MQTT=ON requires Eclipse Paho MQTT C (paho-mqtt3c)")
        endif()
        target_include_directories(studsys_build_options INTERFACE
            "${PAHO_MQTT_INCLUDE_DIR}"
        )
        target_link_libraries(studsys_build_options INTERFACE
            "${PAHO_MQTT_LIBRARY}"
        )
    endif()
    target_compile_definitions(studsys_build_options INTERFACE _MQTT_)
endif()

set(STUDSYS_COMMON_SOURCES
    scheduler.c
    zlecenia.c
    konfig.c
    blank/term_ncurses.c
    blank/wewy.c
    blank/wewy_pola.c
    blank/wewy_raporty.c
    blank/wewy_dane.c
    blank/wewy_blankiet.c
    blank/wewy_liczby.c
    budz.c
    ui_wpis.c
    admin.c
    sys_rap.c
    desktop.c
    sprawdz.c
    rap_bl.c
    randf.c
    mqtt_pub.c
    sensor_sim.c
    sparkline.c
    tv.c
    tv_menu.c
    powiadom.c
    rtlog.c
    konta.c
    login.c
    zadania.c
    reguly.c
    zad_dialog.c
    third_party/cjson/cJSON.c
)

add_library(studsys_common OBJECT ${STUDSYS_COMMON_SOURCES})
target_link_libraries(studsys_common PRIVATE studsys_build_options)

add_executable(stud_sys core.c $<TARGET_OBJECTS:studsys_common>)
target_link_libraries(stud_sys PRIVATE studsys_build_options)

if(BUILD_TESTING)
    add_library(studsys_test_core OBJECT core.c)
    target_compile_definitions(studsys_test_core PRIVATE main=stud_sys_app_main)
    target_link_libraries(studsys_test_core PRIVATE studsys_build_options)

    add_executable(test_scheduler
        tests/test_scheduler.c
        $<TARGET_OBJECTS:studsys_common>
        $<TARGET_OBJECTS:studsys_test_core>
    )
    target_include_directories(test_scheduler PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_scheduler PRIVATE studsys_build_options)
    add_test(NAME scheduler COMMAND test_scheduler)

    add_executable(test_terminal
        tests/test_terminal.c
        $<TARGET_OBJECTS:studsys_common>
        $<TARGET_OBJECTS:studsys_test_core>
    )
    target_link_libraries(test_terminal PRIVATE studsys_build_options)
    add_test(NAME terminal COMMAND test_terminal)

    # Test modulu, ktory wlacza testowany plik .c (dostep do funkcji static):
    # linkowany ze wszystkimi modulami oprocz tego pliku.
    function(studsys_module_test name test_src module_src)
        set(sources ${STUDSYS_COMMON_SOURCES})
        list(REMOVE_ITEM sources ${module_src})
        add_executable(${name} ${test_src} ${sources} $<TARGET_OBJECTS:studsys_test_core>)
        target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
        target_link_libraries(${name} PRIVATE studsys_build_options)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()
    studsys_module_test(test_budz tests/test_budz.c budz.c)
    studsys_module_test(test_mqtt tests/test_mqtt.c mqtt_pub.c)

    add_executable(test_wewy
        tests/test_wewy.c
        $<TARGET_OBJECTS:studsys_common>
        $<TARGET_OBJECTS:studsys_test_core>
    )
    target_include_directories(test_wewy PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_wewy PRIVATE studsys_build_options)
    add_test(NAME test_wewy COMMAND test_wewy)

    add_executable(test_sparkline tests/test_sparkline.c sparkline.c)
    target_include_directories(test_sparkline PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_sparkline PRIVATE studsys_build_options)
    add_test(NAME test_sparkline COMMAND test_sparkline)

    add_executable(test_powiadom tests/test_powiadom.c powiadom.c)
    target_include_directories(test_powiadom PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_powiadom PRIVATE studsys_build_options)
    add_test(NAME test_powiadom COMMAND test_powiadom)

    add_executable(test_rtlog tests/test_rtlog.c rtlog.c)
    target_include_directories(test_rtlog PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_rtlog PRIVATE studsys_build_options)
    add_test(NAME test_rtlog COMMAND test_rtlog)

    add_executable(test_konta tests/test_konta.c konta.c)
    target_include_directories(test_konta PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_konta PRIVATE studsys_build_options)
    add_test(NAME test_konta COMMAND test_konta)

    # tv.c rysuje przez warstwe terminala - linkowany z modulami systemu
    add_executable(test_tv
        tests/test_tv.c
        $<TARGET_OBJECTS:studsys_common>
        $<TARGET_OBJECTS:studsys_test_core>
    )
    target_include_directories(test_tv PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_tv PRIVATE studsys_build_options)
    add_test(NAME test_tv COMMAND test_tv)

    add_executable(test_zadania
        tests/test_zadania.c
        $<TARGET_OBJECTS:studsys_common>
        $<TARGET_OBJECTS:studsys_test_core>
    )
    target_include_directories(test_zadania PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(test_zadania PRIVATE studsys_build_options)
    add_test(NAME test_zadania COMMAND test_zadania)

    # stud_sys --sprawdz: poprawny przyklad (kod 0) i plik z bledami (kod 1 + miejsce bledu)
    add_test(NAME zadania_sprawdz_ok
        COMMAND stud_sys --sprawdz "${CMAKE_CURRENT_SOURCE_DIR}/examples/zadania.json")
    add_test(NAME zadania_sprawdz_zle_kod
        COMMAND stud_sys --sprawdz "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/zadania_zle.json")
    set_tests_properties(zadania_sprawdz_zle_kod PROPERTIES WILL_FAIL TRUE)
    add_test(NAME zadania_sprawdz_zle_tekst
        COMMAND stud_sys --sprawdz "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/zadania_zle.json")
    set_tests_properties(zadania_sprawdz_zle_tekst PROPERTIES
        PASS_REGULAR_EXPRESSION "zadania\\[0\\]\\.godzina.*zadania\\[1\\]\\.interwal")

    # Smoke test UI: program w pseudoterminalu, ekran przez pyte (Python).
    # STUDSYS_UI_TESTS=AUTO - gdy jest Python z pyte; ON - wymagany (CI).
    set(STUDSYS_UI_TESTS "AUTO" CACHE STRING "UI smoke test (pty + pyte): AUTO, ON or OFF")
    set_property(CACHE STUDSYS_UI_TESTS PROPERTY STRINGS AUTO ON OFF)
    if(NOT STUDSYS_UI_TESTS STREQUAL "OFF")
        find_package(Python3 COMPONENTS Interpreter)
        set(studsys_pyte_ok FALSE)
        if(Python3_Interpreter_FOUND)
            execute_process(COMMAND ${Python3_EXECUTABLE} -c "import pyte"
                            RESULT_VARIABLE studsys_pyte_rc OUTPUT_QUIET ERROR_QUIET)
            if(studsys_pyte_rc EQUAL 0)
                set(studsys_pyte_ok TRUE)
            endif()
        endif()
        if(studsys_pyte_ok)
            add_test(NAME ui_smoke
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_smoke.py"
                             $<TARGET_FILE:stud_sys> ${STUDSYS_LANG_NORMALIZED})
            set_tests_properties(ui_smoke PROPERTIES TIMEOUT 120)

            # pytanie <t/n> silnika formularzy (potwierdz_tn) w pty
            add_executable(tn_probe
                tests/tn_probe.c
                $<TARGET_OBJECTS:studsys_common>
                $<TARGET_OBJECTS:studsys_test_core>
            )
            target_link_libraries(tn_probe PRIVATE studsys_build_options)
            add_test(NAME ui_tn
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_tn.py"
                             $<TARGET_FILE:tn_probe>)
            set_tests_properties(ui_tn PROPERTIES TIMEOUT 60)

            # mscanf() z %s (silnik formularzy) w pty
            add_executable(mscanf_probe
                tests/mscanf_probe.c
                $<TARGET_OBJECTS:studsys_common>
                $<TARGET_OBJECTS:studsys_test_core>
            )
            target_link_libraries(mscanf_probe PRIVATE studsys_build_options)
            add_test(NAME ui_mscanf
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_mscanf.py"
                             $<TARGET_FILE:mscanf_probe>)
            set_tests_properties(ui_mscanf PROPERTIES TIMEOUT 60)

            # GET_char(): sekwencje klawiszy rozbite na kilka odczytow
            add_executable(klawisz_probe
                tests/klawisz_probe.c
                $<TARGET_OBJECTS:studsys_common>
                $<TARGET_OBJECTS:studsys_test_core>
            )
            target_link_libraries(klawisz_probe PRIVATE studsys_build_options)
            add_test(NAME ui_klawisz
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_klawisz.py"
                             $<TARGET_FILE:klawisz_probe>)
            set_tests_properties(ui_klawisz PROPERTIES TIMEOUT 60)

            # pasek pomocy silnika formularzy: strzalki po 1 komorce (issue #83)
            add_executable(pomoc_probe
                tests/pomoc_probe.c
                $<TARGET_OBJECTS:studsys_common>
                $<TARGET_OBJECTS:studsys_test_core>
            )
            target_link_libraries(pomoc_probe PRIVATE studsys_build_options)
            add_test(NAME ui_pomoc
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_pomoc.py"
                             $<TARGET_FILE:pomoc_probe>)
            set_tests_properties(ui_pomoc PROPERTIES TIMEOUT 60)

            # linia wpisu silnika formularzy: czytaj_we / czytaj_has (issue #88)
            add_executable(czytaj_probe
                tests/czytaj_probe.c
                $<TARGET_OBJECTS:studsys_common>
                $<TARGET_OBJECTS:studsys_test_core>
            )
            target_link_libraries(czytaj_probe PRIVATE studsys_build_options)
            add_test(NAME ui_czytaj
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_czytaj.py"
                             $<TARGET_FILE:czytaj_probe>)
            set_tests_properties(ui_czytaj PROPERTIES TIMEOUT 180)

            # mscanf() / bscanf() silnika formularzy (issue #88)
            add_executable(scanf_probe
                tests/scanf_probe.c
                $<TARGET_OBJECTS:studsys_common>
                $<TARGET_OBJECTS:studsys_test_core>
            )
            target_link_libraries(scanf_probe PRIVATE studsys_build_options)
            add_test(NAME ui_scanf
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_scanf.py"
                             $<TARGET_FILE:scanf_probe> ${STUDSYS_LANG_NORMALIZED})
            set_tests_properties(ui_scanf PROPERTIES TIMEOUT 180)

            # okno_tabl_znak() - pole znakowe z/Z silnika formularzy (issue #88)
            add_executable(znak_probe
                tests/znak_probe.c
                $<TARGET_OBJECTS:studsys_common>
                $<TARGET_OBJECTS:studsys_test_core>
            )
            target_link_libraries(znak_probe PRIVATE studsys_build_options)
            add_test(NAME ui_znak
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_znak.py"
                             $<TARGET_FILE:znak_probe> ${STUDSYS_LANG_NORMALIZED})
            set_tests_properties(ui_znak PROPERTIES TIMEOUT 180)

            # okno_menu() / okno_text_menu() silnika formularzy (issue #88)
            add_executable(menu_probe
                tests/menu_probe.c
                $<TARGET_OBJECTS:studsys_common>
                $<TARGET_OBJECTS:studsys_test_core>
            )
            target_link_libraries(menu_probe PRIVATE studsys_build_options)
            add_test(NAME ui_menu
                     COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_menu.py"
                             $<TARGET_FILE:menu_probe> ${STUDSYS_LANG_NORMALIZED})
            set_tests_properties(ui_menu PROPERTIES TIMEOUT 240)
        elseif(STUDSYS_UI_TESTS STREQUAL "ON")
            message(FATAL_ERROR "STUDSYS_UI_TESTS=ON requires Python 3 with pyte (pip install pyte)")
        else()
            message(STATUS "UI smoke test skipped: Python 3 with pyte not found")
        endif()
    endif()
endif()

# ----------------------------------------------------------------
# GNU Make 3.x (systemowy /usr/bin/make na macOS) porownuje czasy plikow
# z dokladnoscia do 1 s: naglowek zmieniony w tej samej sekundzie, w ktorej
# skonczyl sie build, ma "ten sam" czas co obiekty i nie wymusza przebudowy
# (issue #86). Wtedy build konczy sie odczekaniem 1 s (cel studsys_ts_guard),
# wiec kazda pozniejsza zmiana jest juz nowsza od obiektow. Ninja i GNU Make
# 4.x porownuja czasy z wieksza dokladnoscia i nie potrzebuja tego.
# ----------------------------------------------------------------
set(_studsys_ts_guard_default OFF)
if(CMAKE_GENERATOR MATCHES "Makefiles" AND CMAKE_MAKE_PROGRAM)
    execute_process(COMMAND "${CMAKE_MAKE_PROGRAM}" --version
                    OUTPUT_VARIABLE _studsys_make_ver ERROR_QUIET)
    if(_studsys_make_ver MATCHES "GNU Make 3\\.")
        set(_studsys_ts_guard_default ON)
    endif()
endif()
option(STUDSYS_TS_GUARD "Wait 1 s after the build (make with 1-second timestamps)"
       ${_studsys_ts_guard_default})
if(STUDSYS_TS_GUARD)
    get_property(_studsys_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    add_custom_target(studsys_ts_guard ALL
        COMMAND "${CMAKE_COMMAND}" -E sleep 1
        COMMENT "Waiting 1 s: make compares file times to the second (STUDSYS_TS_GUARD)"
        VERBATIM)
    foreach(_t IN LISTS _studsys_targets)
        get_target_property(_typ ${_t} TYPE)
        if(_typ STREQUAL "EXECUTABLE" OR _typ STREQUAL "OBJECT_LIBRARY")
            add_dependencies(studsys_ts_guard ${_t})
        endif()
    endforeach()
    message(STATUS "STUDSYS_TS_GUARD: on (${CMAKE_MAKE_PROGRAM} has 1-second timestamps; Ninja avoids the wait)")
endif()
