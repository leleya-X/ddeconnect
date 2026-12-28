add_definitions(-DTRANSLATION_DOMAIN=\"kdeconnect-plugins\")

# The DDE KDE Connect widget only consumes these device interfaces.
add_subdirectory(ping)
add_subdirectory(connectivity-report)
if(NOT WIN32)
    # https://bugs.kde.org/show_bug.cgi?id=444612
    add_subdirectory(battery)
endif()
add_subdirectory(findmyphone)

# If we split notifications per plugin, in several notifyrc files, they won't
# appear in the same group in the Notifications KCM
install(FILES kdeconnect.notifyrc DESTINATION ${KDE_INSTALL_KNOTIFYRCDIR})
