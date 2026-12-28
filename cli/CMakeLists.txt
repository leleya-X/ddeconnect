add_definitions(-DTRANSLATION_DOMAIN=\"kdeconnect-cli\")

add_executable(ddeconnect-cli ddeconnect-cli.cpp)
ecm_mark_nongui_executable(ddeconnect-cli)

target_link_libraries(ddeconnect-cli
    kdeconnectinterfaces
    ddeconnectcore
    kdeconnectversion
    KF6::CoreAddons
    KF6::I18n
    KF6::Crash
)

install(TARGETS ddeconnect-cli ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})

install(FILES ddeconnect.zsh RENAME _ddeconnect DESTINATION ${KDE_INSTALL_ZSHAUTOCOMPLETEDIR})
