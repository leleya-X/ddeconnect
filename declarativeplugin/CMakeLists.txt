ecm_add_qml_module(ddeconnectdeclarativeplugin URI "org.ddeconnect" VERSION 1.0)

target_sources(ddeconnectdeclarativeplugin PRIVATE
    ddeconnectdeclarativeplugin.cpp
    responsewaiter.cpp
    objectfactory.cpp
    pointerlocker.cpp
)

ecm_target_qml_sources(ddeconnectdeclarativeplugin
    SOURCES
    qml/DBusProperty.qml
    qml/PluginChecker.qml
    qml/RemoteKeyboard.qml
    VERSION 1.0)

if(UNIX AND NOT APPLE)
    if (Qt6_VERSION VERSION_GREATER_EQUAL "6.8.0")
        set(private_code_option  "PRIVATE_CODE")
    endif()
    qt6_generate_wayland_protocol_client_sources(ddeconnectdeclarativeplugin FILES
        ${WaylandProtocols_DATADIR}/unstable/pointer-constraints/pointer-constraints-unstable-v1.xml
        ${private_code_option}
    )
    qt6_generate_wayland_protocol_client_sources(ddeconnectdeclarativeplugin FILES
        ${WaylandProtocols_DATADIR}/unstable/relative-pointer/relative-pointer-unstable-v1.xml
        ${private_code_option}
    )

    target_sources(ddeconnectdeclarativeplugin PRIVATE ${wayland_SRCS})
    target_link_libraries(ddeconnectdeclarativeplugin PRIVATE Wayland::Client Qt::WaylandClient Qt::GuiPrivate)
    target_sources(ddeconnectdeclarativeplugin PUBLIC pointerlockerwayland.cpp)
endif()

target_link_libraries(ddeconnectdeclarativeplugin PRIVATE Qt::Quick kdeconnectinterfaces ddeconnectcore)

ecm_finalize_qml_module(ddeconnectdeclarativeplugin DESTINATION ${KDE_INSTALL_QMLDIR})
