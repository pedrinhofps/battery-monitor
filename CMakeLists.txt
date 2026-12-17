cmake_minimum_required(VERSION 3.20)
project(BatteryMonitor LANGUAGES CXX)
include(GNUInstallDirs)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)
file(STRINGS VERSION BATTERY_VERSION LIMIT_COUNT 1)
add_compile_definitions(BATTERY_VERSION="${BATTERY_VERSION}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(PkgConfig REQUIRED)
pkg_check_modules(HIDAPI REQUIRED IMPORTED_TARGET hidapi-hidraw>=0.14.0)

add_library(mchose-mc STATIC src/mc_protocol.cpp)
target_include_directories(mchose-mc PUBLIC src)

add_library(mchose-transport STATIC src/hid_transport.cpp)
target_link_libraries(mchose-transport PUBLIC mchose-mc PkgConfig::HIDAPI)
add_executable(battery-probe-mchose src/main.cpp)
target_link_libraries(battery-probe-mchose PRIVATE mchose-transport)

add_library(atk-experiment-protocol STATIC src/atk_experiment/protocol.cpp src/hid_collection.cpp)
target_include_directories(atk-experiment-protocol PUBLIC src)
# Control-only Output reports require hid_send_output_report. Keep 0.14 builds usable.
if(HIDAPI_VERSION VERSION_GREATER_EQUAL 0.15.0)
    target_compile_definitions(atk-experiment-protocol PUBLIC BATTERY_CONTROL_OUTPUT)
endif()

add_library(atk-transport STATIC src/atk_experiment/transport.cpp src/atk_experiment/endpoint.cpp)
target_link_libraries(atk-transport PUBLIC atk-experiment-protocol PkgConfig::HIDAPI)
add_executable(battery-experiment-atk src/atk_experiment/main.cpp)
target_link_libraries(battery-experiment-atk PRIVATE atk-transport)

include(CTest)
if(BUILD_TESTING)
    add_executable(mc-protocol-test tests/mc_protocol_test.cpp)
    target_link_libraries(mc-protocol-test PRIVATE mchose-mc)
    add_test(NAME mc-protocol COMMAND mc-protocol-test)

    add_executable(atk-experiment-protocol-test tests/atk_experiment_protocol_test.cpp)
    target_link_libraries(atk-experiment-protocol-test PRIVATE atk-experiment-protocol)
    add_test(NAME atk-experiment-protocol COMMAND atk-experiment-protocol-test)
endif()

find_package(Threads REQUIRED)
add_library(battery-core STATIC src/core/monitor.cpp)
target_include_directories(battery-core PUBLIC src)
target_link_libraries(battery-core PUBLIC Threads::Threads)
add_library(battery-receivers STATIC src/core/native.cpp src/core/discovery.cpp src/core/headset_endpoint.cpp)
target_link_libraries(battery-receivers PUBLIC battery-core atk-experiment-protocol PRIVATE atk-transport mchose-transport)
add_executable(battery-monitor-diagnostic src/core/diagnostic.cpp)
target_link_libraries(battery-monitor-diagnostic PRIVATE battery-receivers)

if(BUILD_TESTING)
    add_executable(atk-exchange-test tests/atk_exchange_test.cpp)
    target_link_libraries(atk-exchange-test PRIVATE atk-experiment-protocol PkgConfig::HIDAPI)
    add_test(NAME atk-exchange COMMAND atk-exchange-test)
    add_executable(v2-test tests/v2_test.cpp)
    target_link_libraries(v2-test PRIVATE atk-experiment-protocol PkgConfig::HIDAPI)
    add_test(NAME compx-v2 COMMAND v2-test)

    add_executable(receiver-test tests/receiver_test.cpp src/core/native.cpp)
    target_link_libraries(receiver-test PRIVATE battery-core atk-experiment-protocol mchose-mc PkgConfig::HIDAPI)
    add_test(NAME receiver-adapters COMMAND receiver-test)

    add_executable(monitor-test tests/monitor_test.cpp)
    target_link_libraries(monitor-test PRIVATE battery-core)
    add_test(NAME monitor COMMAND monitor-test)
    add_executable(compatibility-test tests/compatibility_test.cpp)
    target_link_libraries(compatibility-test PRIVATE battery-core)
    add_test(NAME compatibility COMMAND compatibility-test)
    add_executable(dynamic-test tests/dynamic_test.cpp)
    target_link_libraries(dynamic-test PRIVATE battery-core)
    add_test(NAME dynamic COMMAND dynamic-test)
    add_executable(headsets-test tests/headsets_test.cpp)
    target_link_libraries(headsets-test PRIVATE battery-receivers)
    add_test(NAME headsets COMMAND headsets-test)
    add_executable(control-mice-test tests/control_mice_test.cpp)
    target_link_libraries(control-mice-test PRIVATE battery-receivers PkgConfig::HIDAPI)
    add_test(NAME control-mice COMMAND control-mice-test)
    add_executable(discovery-test tests/discovery_test.cpp)
    target_link_libraries(discovery-test PRIVATE battery-receivers PkgConfig::HIDAPI)
    add_test(NAME discovery COMMAND discovery-test)
    add_executable(scale-test tests/scale.cpp)
    target_link_libraries(scale-test PRIVATE battery-core)
    add_test(NAME scale COMMAND scale-test 1000 8)
    set_tests_properties(monitor PROPERTIES TIMEOUT 5)
endif()

option(BUILD_DBUS_SERVICE "Build the Qt session service" ON)
if(BUILD_DBUS_SERVICE)
    find_package(Qt6 REQUIRED COMPONENTS Core DBus)
    set(service_sources src/service/main.cpp src/service/system.cpp src/service/openrazer.cpp
        src/service/kernel_batteries.cpp src/service/notifications.cpp
        src/service/tray.cpp src/service/settings.cpp src/service/autostart.cpp)
    add_executable(battery-monitor-service ${service_sources})
    set_target_properties(battery-monitor-service PROPERTIES AUTOMOC ON)
    target_link_libraries(battery-monitor-service PRIVATE battery-receivers Qt6::Core Qt6::DBus)
    # Optional filtered power_supply events. HIDAPI already uses libudev on Arch.
    pkg_check_modules(UDEV QUIET IMPORTED_TARGET libudev)
    if(TARGET PkgConfig::UDEV)
        target_compile_definitions(battery-monitor-service PRIVATE BATTERY_UDEV)
        target_link_libraries(battery-monitor-service PRIVATE PkgConfig::UDEV)
    endif()
endif()

if(BUILD_DBUS_SERVICE AND BUILD_TESTING)
    add_executable(service-fixture ${service_sources} tests/service_fixture.cpp)
    set_target_properties(service-fixture PROPERTIES AUTOMOC ON)
    target_compile_definitions(service-fixture PRIVATE BATTERY_TEST_FIXTURE)
    target_link_libraries(service-fixture PRIVATE battery-core atk-experiment-protocol Qt6::Core Qt6::DBus)
    find_program(DBUS_RUN_SESSION dbus-run-session)
    find_program(BUSCTL busctl)
    find_program(GDBUS gdbus)
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME permissions COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/permissions.py)
    endif()
    if(DBUS_RUN_SESSION AND BUSCTL AND GDBUS AND Python3_Interpreter_FOUND)
        add_test(NAME session-bus COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/session_bus.py $<TARGET_FILE:service-fixture>)
        set_tests_properties(session-bus PROPERTIES TIMEOUT 12)
    else()
        message(WARNING "Session test requires dbus-run-session, busctl, gdbus and Python 3")
    endif()
endif()

if(TARGET service-fixture AND DBUS_RUN_SESSION AND BUSCTL AND Python3_Interpreter_FOUND)
    execute_process(COMMAND ${Python3_EXECUTABLE} -c "import dbus.service, gi.repository.GLib"
                    RESULT_VARIABLE MOCK_MODULES ERROR_QUIET)
    if(MOCK_MODULES EQUAL 0)
        if(HIDAPI_VERSION VERSION_GREATER_EQUAL 0.15.0)
            add_test(NAME mouse-sources COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tests/headset_sources.py $<TARGET_FILE:service-fixture> --mouse)
            set_tests_properties(mouse-sources PROPERTIES TIMEOUT 20)
        endif()
        add_test(NAME headset-sources COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/headset_sources.py $<TARGET_FILE:service-fixture>)
        add_test(NAME kernel-batteries COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/kernel_batteries.py $<TARGET_FILE:service-fixture>)
        add_test(NAME openrazer COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/openrazer.py $<TARGET_FILE:service-fixture>)
        set_tests_properties(headset-sources kernel-batteries openrazer PROPERTIES TIMEOUT 30)
        add_test(NAME airpods COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/airpods.py $<TARGET_FILE:service-fixture>)
        add_test(NAME system-batteries COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/system_bus.py $<TARGET_FILE:service-fixture>)
        add_test(NAME atk-retention COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/atk_retention.py $<TARGET_FILE:service-fixture>)
        set_tests_properties(airpods system-batteries atk-retention PROPERTIES TIMEOUT 20)
    else()
        message(WARNING "Mock system provider test requires python-dbus and python-gobject")
    endif()
endif()

option(BUILD_DESKTOP "Build the Qt Quick desktop client" ${BUILD_DBUS_SERVICE})
if(BUILD_DESKTOP)
    find_package(Qt6 REQUIRED COMPONENTS Core DBus Quick QuickControls2 LinguistTools Svg)
    include(src/solid/resources.cmake)
    add_executable(battery-monitor src/desktop/main.cpp src/desktop/client.cpp src/desktop/icons.cpp)
    set_target_properties(battery-monitor PROPERTIES AUTOMOC ON)
    target_link_libraries(battery-monitor PRIVATE Qt6::Svg Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
    qt_add_resources(battery-monitor ui PREFIX "/ui" BASE src/desktop FILES
        src/desktop/Main.qml src/desktop/WidgetPage.qml src/desktop/Tokens.qml src/desktop/Glyph.qml
        src/desktop/DeviceCard.qml src/desktop/Preferences.qml src/desktop/PeripheralIcon.qml)
    qt_add_resources(battery-monitor grouping PREFIX "/ui" BASE plasmoid/contents/ui FILES
        plasmoid/contents/ui/Devices.js)
    qt_add_resources(battery-monitor icon PREFIX "/" BASE packaging FILES packaging/battery-monitor.svg)
    qt_add_translations(battery-monitor TS_FILES translations/pt_BR.ts RESOURCE_PREFIX "/i18n"
        SOURCES src/desktop/Main.qml src/desktop/WidgetPage.qml src/desktop/DeviceCard.qml src/desktop/Preferences.qml src/desktop/PeripheralIcon.qml)
    if(BUILD_TESTING)
        add_executable(battery-monitor-demo tests/demo.cpp src/service/settings.cpp)
        set_target_properties(battery-monitor-demo PROPERTIES AUTOMOC ON)
        target_link_libraries(battery-monitor-demo PRIVATE Qt6::DBus)
    endif()
endif()

if(BUILD_DESKTOP AND TARGET service-fixture AND DBUS_RUN_SESSION)
    add_executable(desktop-client-test tests/client_test.cpp src/desktop/client.cpp)
    set_target_properties(desktop-client-test PROPERTIES AUTOMOC ON)
    target_include_directories(desktop-client-test PRIVATE src/desktop)
    target_link_libraries(desktop-client-test PRIVATE Qt6::DBus)
    add_test(NAME desktop-client COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:desktop-client-test>
        $<TARGET_FILE:service-fixture>)
    set_tests_properties(desktop-client PROPERTIES TIMEOUT 15)
endif()

if(TARGET battery-monitor-demo AND DBUS_RUN_SESSION AND Python3_Interpreter_FOUND)
    add_test(NAME desktop-smoke COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/desktop_smoke.py
        $<TARGET_FILE:battery-monitor> $<TARGET_FILE:battery-monitor-demo>)
    set_tests_properties(desktop-smoke PROPERTIES TIMEOUT 30)
endif()

if(BUILD_TESTING AND BUILD_DESKTOP AND BUILD_DBUS_SERVICE)
    add_executable(settings-test tests/settings_test.cpp src/service/settings.cpp src/desktop/icons.cpp)
    set_target_properties(settings-test PROPERTIES AUTOMOC ON)
    target_include_directories(settings-test PRIVATE src)
    target_link_libraries(settings-test PRIVATE Qt6::Svg)
    add_test(NAME settings COMMAND settings-test)
    set_tests_properties(settings PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endif()

foreach(target battery-monitor-service service-fixture)
    if(TARGET ${target})
        qt_add_resources(${target} session PREFIX "/session" BASE src/service FILES
            src/service/battery-monitor.desktop.in)
    endif()
endforeach()

if(TARGET desktop-client-test AND DEFINED MOCK_MODULES AND MOCK_MODULES EQUAL 0)
    add_test(NAME background COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/background.py
        $<TARGET_FILE:service-fixture> $<TARGET_FILE:battery-monitor>)
    set_tests_properties(background PROPERTIES TIMEOUT 25)
endif()

if(BUILD_DESKTOP)
    set(panel_dir "${CMAKE_CURRENT_BINARY_DIR}/org.batterymonitor.panel")
    add_library(batterybridge MODULE src/desktop/bridge.cpp src/desktop/client.cpp)
    foreach(target battery-monitor batterybridge settings-test)
        if(TARGET ${target})
            target_sources(${target} PRIVATE src/desktop/icon_styles.hpp)
            add_solid_collection(${target})
        endif()
    endforeach()
    set_target_properties(batterybridge PROPERTIES AUTOMOC ON
        LIBRARY_OUTPUT_DIRECTORY "${panel_dir}/contents/bridge")
    target_compile_definitions(batterybridge PRIVATE BATTERY_DESKTOP_PATH="${CMAKE_INSTALL_FULL_BINDIR}/battery-monitor")
    target_link_libraries(batterybridge PRIVATE Qt6::Qml Qt6::DBus)
    file(GLOB_RECURSE panel_files CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/plasmoid" plasmoid/*)
    foreach(file IN LISTS panel_files)
        configure_file("plasmoid/${file}" "${panel_dir}/${file}" @ONLY)
    endforeach()
    configure_file(src/desktop/Glyph.qml "${panel_dir}/contents/ui/Glyph.qml" COPYONLY)
endif()

if(TARGET batterybridge AND TARGET battery-monitor-demo AND DBUS_RUN_SESSION)
    add_executable(panel-test tests/panel_test.cpp)
    target_link_libraries(panel-test PRIVATE Qt6::Qml Qt6::DBus)
    add_dependencies(panel-test batterybridge battery-monitor-demo)
    add_test(NAME panel-client COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:panel-test>
        "${panel_dir}" $<TARGET_FILE:battery-monitor-demo>)
    set_tests_properties(panel-client PROPERTIES TIMEOUT 18)
    find_program(KPACKAGETOOL kpackagetool6)
    if(KPACKAGETOOL AND Python3_Interpreter_FOUND)
        add_test(NAME plasma-package COMMAND ${DBUS_RUN_SESSION} -- ${Python3_EXECUTABLE}
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/plasma_package.py" ${KPACKAGETOOL} "${panel_dir}")
    endif()
endif()

if(TARGET battery-monitor-demo AND Python3_Interpreter_FOUND AND TARGET Qt6::lupdate)
    add_test(NAME translations COMMAND ${Python3_EXECUTABLE}
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/translations.py" $<TARGET_FILE:Qt6::lupdate>)
endif()

if(TARGET desktop-client-test AND Python3_Interpreter_FOUND AND BUSCTL)
    find_program(DBUS_DAEMON dbus-daemon)
    if(DBUS_DAEMON)
        add_test(NAME bus-loss COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tests/bus_loss.py"
            $<TARGET_FILE:service-fixture> $<TARGET_FILE:battery-monitor>)
        set_tests_properties(bus-loss PROPERTIES TIMEOUT 18)
    endif()
endif()

if(BUILD_TESTING)
    add_executable(bench-core EXCLUDE_FROM_ALL tests/bench_core.cpp)
    target_link_libraries(bench-core PRIVATE battery-core)
endif()

if(TARGET panel-test AND KPACKAGETOOL)
    # The applet imports Kirigami at runtime. Its C++ package additionally requires OpenMP.
    get_target_property(qmake_program Qt6::qmake IMPORTED_LOCATION)
    execute_process(COMMAND "${qmake_program}" -query QT_INSTALL_QML
        OUTPUT_VARIABLE qt_qml_root OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(EXISTS "${qt_qml_root}/org/kde/kirigami/qmldir")
        add_executable(panel-lifetime-test tests/panel_lifetime.cpp)
        target_link_libraries(panel-lifetime-test PRIVATE Qt6::Quick)
        add_dependencies(panel-lifetime-test batterybridge)
        add_test(NAME panel-lifetime COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:panel-lifetime-test> "${panel_dir}")
        set_tests_properties(panel-lifetime PROPERTIES TIMEOUT 30
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1")
    endif()
endif()

if(BUILD_DBUS_SERVICE OR BUILD_DESKTOP)
    install(FILES LICENSE THIRD_PARTY_NOTICES.md docs/LICENSE-atk-control.txt docs/LICENSE-mchosectl.txt
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/battery-monitor)
    install(FILES docs/DISTRIBUTION.md VERSION DESTINATION ${CMAKE_INSTALL_DOCDIR})
endif()
if(BUILD_DBUS_SERVICE)
    install(TARGETS battery-monitor-service RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES packaging/udev/72-battery-monitor-atk.rules packaging/udev/72-battery-monitor-atk-wired.rules
        packaging/udev/72-battery-monitor-mchose.rules
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/udev/rules.d)
    set(HIDDEN false)
    set(EXEC "\"${CMAKE_INSTALL_FULL_BINDIR}/battery-monitor-service\"")
    set(TRY_EXEC "${CMAKE_INSTALL_FULL_BINDIR}/battery-monitor-service")
    configure_file(src/service/battery-monitor.desktop.in autostart/battery-monitor.desktop @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/autostart/battery-monitor.desktop"
        DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/xdg/autostart)
endif()
if(BUILD_DESKTOP)
    install(TARGETS battery-monitor RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES packaging/battery-monitor.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/battery-monitor.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    set(panel_dest "${CMAKE_INSTALL_DATADIR}/plasma/plasmoids/org.batterymonitor.panel")
    install(TARGETS batterybridge LIBRARY DESTINATION ${panel_dest}/contents/bridge COMPONENT Plasma)
    foreach(file IN LISTS panel_files ITEMS contents/ui/Glyph.qml)
        get_filename_component(dir "${file}" DIRECTORY)
        install(FILES "${panel_dir}/${file}" DESTINATION "${panel_dest}/${dir}" COMPONENT Plasma)
    endforeach()
endif()
