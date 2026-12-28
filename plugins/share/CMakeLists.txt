kdeconnect_add_plugin(kdeconnect_share SOURCES shareplugin.cpp)
target_link_libraries(kdeconnect_share
    ddeconnectcore
    Qt::DBus
    Qt::Gui
    KF6::I18n
    Dtk6::Gui
)
