add_definitions(-DTRANSLATION_DOMAIN=\"kdeconnect-settings\")

add_executable(ddeconnect-settings
    main.cpp
    settingswindow.cpp
    pluginconfigdialogs.cpp
    plugincontrolsdialogs.cpp
    ${CMAKE_SOURCE_DIR}/plugins/sendnotifications/notifyingapplication.cpp
    ${CMAKE_SOURCE_DIR}/plugins/sendnotifications/notifyingapplicationmodel.cpp
    ${CMAKE_SOURCE_DIR}/plugins/sendnotifications/notifyingapplicationmodel.h
)

target_include_directories(ddeconnect-settings PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_BINARY_DIR}
    ${CMAKE_SOURCE_DIR}/interfaces
    ${CMAKE_BINARY_DIR}/interfaces
    ${CMAKE_SOURCE_DIR}/plugins/sendnotifications
)

target_link_libraries(ddeconnect-settings
    kdeconnectinterfaces
    ddeconnectcore
    kdeconnectversion
    Qt::Widgets
    Qt::DBus
    Qt::Gui
    Qt::Multimedia
    Dtk6::Gui
    Dtk6::Widget
    KF6::CoreAddons
    KF6::I18n
)

set_target_properties(ddeconnect-settings PROPERTIES AUTOMOC ON)

install(TARGETS ddeconnect-settings ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
install(FILES org.ddeconnect-settings.desktop DESTINATION ${KDE_INSTALL_APPDIR})
