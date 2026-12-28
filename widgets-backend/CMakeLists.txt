cmake_minimum_required(VERSION 3.16)
project(kdeconnectbackend LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Qml)

add_library(kdeconnectbackend SHARED
    kdeconnectbridge.cpp
    plugin.cpp
)
target_link_libraries(kdeconnectbackend PRIVATE
    Qt6::Core
    Qt6::DBus
    Qt6::Qml
)

add_executable(kdeconnect-probe
    kdeconnectbridge.cpp
    probe.cpp
)
target_link_libraries(kdeconnect-probe PRIVATE
    Qt6::Core
    Qt6::DBus
)
