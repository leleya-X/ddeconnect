cmake_minimum_required(VERSION 3.16)
project(ddeconnectbackend LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Gui Widgets Qml Quick)
find_package(Dtk6 REQUIRED COMPONENTS Gui Widget)

add_library(ddeconnectbackend SHARED
    ddeconnectbridge.cpp
    plugin.cpp
)
target_link_libraries(ddeconnectbackend PRIVATE
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Widgets
    Qt6::Qml
    Qt6::Quick
    Dtk6::Gui
    Dtk6::Widget
)

add_executable(ddeconnect-probe
    ddeconnectbridge.cpp
    probe.cpp
)
target_link_libraries(ddeconnect-probe PRIVATE
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Widgets
    Dtk6::Gui
    Dtk6::Widget
)

if (NOT DEFINED KDE_INSTALL_DATADIR)
    set(KDE_INSTALL_DATADIR "share")
endif()
install(TARGETS ddeconnectbackend
    LIBRARY DESTINATION ${KDE_INSTALL_DATADIR}/dde-shell/org.ddeconnect/backend
)
