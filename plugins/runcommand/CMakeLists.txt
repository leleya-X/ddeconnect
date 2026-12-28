kdeconnect_add_plugin(kdeconnect_runcommand SOURCES runcommandplugin.cpp)
target_link_libraries(kdeconnect_runcommand
    ddeconnectcore
    Qt::DBus
    KF6::I18n)
