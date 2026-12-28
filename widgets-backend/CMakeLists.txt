cmake_minimum_required(VERSION 3.16)
project(ddeconnectbackend LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Qml)

add_library(ddeconnectbackend SHARED
    ddeconnectbridge.cpp
    plugin.cpp
)
target_link_libraries(ddeconnectbackend PRIVATE
    Qt6::Core
    Qt6::DBus
    Qt6::Qml
)

add_executable(ddeconnect-probe
    ddeconnectbridge.cpp
    probe.cpp
)
target_link_libraries(ddeconnect-probe PRIVATE
    Qt6::Core
    Qt6::DBus
)
