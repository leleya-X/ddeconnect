kdeconnect_add_plugin(kdeconnect_clipboard SOURCES clipboardplugin.cpp clipboardlistener.cpp)

target_link_libraries(kdeconnect_clipboard ddeconnectcore
    Qt::DBus
    Qt::Gui
    KF6::GuiAddons
    KF6::CoreAddons
    ${kdeconnect_clipboard_WL_LINK_LIBS}
)
