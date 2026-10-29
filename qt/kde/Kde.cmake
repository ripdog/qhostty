# KDE Frameworks integration. Everything Qhostty-KDE adds on top of the
# shared frontend lives in this directory so that syncing the rest of the
# tree stays cheap. Without QHOSTTY_KDE the frontend builds as before.
#
# Included from the top-level CMakeLists.txt rather than add_subdirectory'd,
# so the KF6 targets are visible to the qhostty executable.

option(QHOSTTY_KDE "Use KDE Frameworks for icons, menus and settings" ON)

# The frontend includes KdeHooks.h either way: its fallbacks do nothing.
set(QHOSTTY_KDE_DIR "${CMAKE_CURRENT_LIST_DIR}")
target_include_directories(qhostty_frontend PUBLIC "${QHOSTTY_KDE_DIR}")

if(QHOSTTY_KDE)
  find_package(KF6IconThemes QUIET)
  find_package(KF6I18n QUIET)
  find_package(KF6KIO QUIET)
  find_package(KF6Service QUIET)
  find_package(KF6JobWidgets QUIET)
  find_package(KF6XmlGui QUIET)
  find_package(KF6CoreAddons QUIET)
  find_package(KF6ConfigWidgets QUIET)
  find_package(KF6WidgetsAddons QUIET)
  find_package(KF6StatusNotifierItem QUIET)
  find_package(KF6Notifications QUIET)
  find_package(KF6NotifyConfig QUIET)
endif()

if(NOT (QHOSTTY_KDE AND KF6IconThemes_FOUND AND KF6I18n_FOUND AND
        KF6KIO_FOUND AND KF6Service_FOUND AND KF6JobWidgets_FOUND AND
        KF6XmlGui_FOUND AND KF6CoreAddons_FOUND AND
        KF6ConfigWidgets_FOUND AND KF6WidgetsAddons_FOUND AND
        KF6StatusNotifierItem_FOUND AND KF6Notifications_FOUND AND
        KF6NotifyConfig_FOUND))
  return()
endif()

qt_add_library(qhostty_kde STATIC
  ${QHOSTTY_KDE_DIR}/ContextMenuDecoration.cpp
  ${QHOSTTY_KDE_DIR}/ContextMenuEntries.cpp
  ${QHOSTTY_KDE_DIR}/ContextMenuEntries.h
  ${QHOSTTY_KDE_DIR}/KdeHooks.h
  ${QHOSTTY_KDE_DIR}/KeySequenceFromTrigger.cpp
  ${QHOSTTY_KDE_DIR}/KeySequenceFromTrigger.h
  ${QHOSTTY_KDE_DIR}/MainMenu.cpp
  ${QHOSTTY_KDE_DIR}/MainMenu.h
  ${QHOSTTY_KDE_DIR}/ManagedSettings.cpp
  ${QHOSTTY_KDE_DIR}/ManagedSettings.h
  ${QHOSTTY_KDE_DIR}/ProfileDialog.cpp
  ${QHOSTTY_KDE_DIR}/Profiles.cpp
  ${QHOSTTY_KDE_DIR}/Profiles.h
  ${QHOSTTY_KDE_DIR}/Notifications.cpp
  ${QHOSTTY_KDE_DIR}/SettingFields.cpp
  ${QHOSTTY_KDE_DIR}/SettingFields.h
  ${QHOSTTY_KDE_DIR}/SettingsDialog.cpp
  ${QHOSTTY_KDE_DIR}/SettingsDialog.h
  ${QHOSTTY_KDE_DIR}/SettingsSchema.cpp
  ${QHOSTTY_KDE_DIR}/SettingsSchema.h
  ${QHOSTTY_KDE_DIR}/ShortcutSettings.cpp
  ${QHOSTTY_KDE_DIR}/ShortcutSettings.h
  ${QHOSTTY_KDE_DIR}/ShortcutHints.cpp
  ${QHOSTTY_KDE_DIR}/ShortcutHints.h
  ${QHOSTTY_KDE_DIR}/TabMonitor.cpp
  ${QHOSTTY_KDE_DIR}/TabMonitor.h
  ${QHOSTTY_KDE_DIR}/TabStrip.cpp
  ${QHOSTTY_KDE_DIR}/TrayIcon.cpp
)
add_dependencies(qhostty_kde qhostty_libghostty)
target_include_directories(qhostty_kde PUBLIC "${QHOSTTY_KDE_DIR}")
target_compile_features(qhostty_kde PUBLIC cxx_std_20)
target_compile_definitions(qhostty_kde PUBLIC QHOSTTY_KDE=1)
target_compile_definitions(qhostty_kde PRIVATE TRANSLATION_DOMAIN="qhostty")
target_compile_options(qhostty_kde PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(qhostty_kde PUBLIC
  Ghostty::Core
  Qt6::Widgets
  KF6::ConfigWidgets
  KF6::CoreAddons
  KF6::I18n
  KF6::IconThemes
  KF6::JobWidgets
  KF6::KIOGui
  KF6::KIOWidgets
  KF6::Notifications
  KF6::NotifyConfig
  KF6::StatusNotifierItem
  KF6::Service
  KF6::WidgetsAddons
  KF6::XmlGui
)

# Plasma finds the application's events on its notification settings page
# through this file.
install(FILES ${QHOSTTY_KDE_DIR}/qhostty.notifyrc
  DESTINATION "${CMAKE_INSTALL_DATADIR}/knotifications6")

if(BUILD_TESTING)
  find_package(Qt6 6.5 REQUIRED COMPONENTS Test)

  qt_add_executable(qhostty_kde_menu_test ${QHOSTTY_KDE_DIR}/tests/tst_ContextMenuDecoration.cpp)
  target_compile_options(qhostty_kde_menu_test PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(qhostty_kde_menu_test PRIVATE qhostty_kde Qt6::Test)
  set_target_properties(qhostty_kde_menu_test PROPERTIES
    BUILD_RPATH "${GHOSTTY_PREFIX}/lib")
  add_test(NAME qhostty_kde_menu COMMAND qhostty_kde_menu_test)
  set_tests_properties(qhostty_kde_menu PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

  qt_add_executable(qhostty_kde_tabs_test
    ${QHOSTTY_KDE_DIR}/tests/tst_TabStrip.cpp)
  target_compile_options(qhostty_kde_tabs_test PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(qhostty_kde_tabs_test PRIVATE qhostty_kde Qt6::Test)
  set_target_properties(qhostty_kde_tabs_test PROPERTIES
    BUILD_RPATH "${GHOSTTY_PREFIX}/lib")
  add_test(NAME qhostty_kde_tabs COMMAND qhostty_kde_tabs_test)
  set_tests_properties(qhostty_kde_tabs PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

  qt_add_executable(qhostty_kde_settings_test
    ${QHOSTTY_KDE_DIR}/tests/tst_Settings.cpp)
  target_compile_options(qhostty_kde_settings_test PRIVATE
    -Wall -Wextra -Wpedantic)
  target_link_libraries(qhostty_kde_settings_test PRIVATE
    qhostty_kde Qt6::Test)
  set_target_properties(qhostty_kde_settings_test PROPERTIES
    BUILD_RPATH "${GHOSTTY_PREFIX}/lib")
  add_test(NAME qhostty_kde_settings COMMAND qhostty_kde_settings_test)
  set_tests_properties(qhostty_kde_settings PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

  qt_add_executable(qhostty_kde_tray_test
    ${QHOSTTY_KDE_DIR}/tests/tst_TrayIcon.cpp)
  target_compile_options(qhostty_kde_tray_test PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(qhostty_kde_tray_test PRIVATE qhostty_kde Qt6::Test)
  set_target_properties(qhostty_kde_tray_test PROPERTIES
    BUILD_RPATH "${GHOSTTY_PREFIX}/lib")
  add_test(NAME qhostty_kde_tray COMMAND qhostty_kde_tray_test)
  set_tests_properties(qhostty_kde_tray PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

  qt_add_executable(qhostty_kde_notifications_test
    ${QHOSTTY_KDE_DIR}/tests/tst_Notifications.cpp)
  target_compile_options(qhostty_kde_notifications_test PRIVATE
    -Wall -Wextra -Wpedantic)
  target_compile_definitions(qhostty_kde_notifications_test PRIVATE
    QHOSTTY_NOTIFYRC="${QHOSTTY_KDE_DIR}/qhostty.notifyrc")
  target_link_libraries(qhostty_kde_notifications_test PRIVATE
    qhostty_kde Qt6::Test)
  set_target_properties(qhostty_kde_notifications_test PROPERTIES
    BUILD_RPATH "${GHOSTTY_PREFIX}/lib")
  # No session bus, so the test's notifications are not shown on the desktop.
  add_test(NAME qhostty_kde_notifications
    COMMAND qhostty_kde_notifications_test)
  set_tests_properties(qhostty_kde_notifications PROPERTIES
    ENVIRONMENT
      "QT_QPA_PLATFORM=offscreen;DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent")

  qt_add_executable(qhostty_kde_profiles_test
    ${QHOSTTY_KDE_DIR}/tests/tst_Profiles.cpp)
  target_compile_options(qhostty_kde_profiles_test PRIVATE
    -Wall -Wextra -Wpedantic)
  target_link_libraries(qhostty_kde_profiles_test PRIVATE
    qhostty_kde Qt6::Test)
  set_target_properties(qhostty_kde_profiles_test PROPERTIES
    BUILD_RPATH "${GHOSTTY_PREFIX}/lib")
  add_test(NAME qhostty_kde_profiles COMMAND qhostty_kde_profiles_test)
  set_tests_properties(qhostty_kde_profiles PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

  qt_add_executable(qhostty_kde_tabs_integration_test
    ${QHOSTTY_KDE_DIR}/tests/tst_TabStripIntegration.cpp)
  target_compile_options(qhostty_kde_tabs_integration_test PRIVATE
    -Wall -Wextra -Wpedantic)
  target_link_libraries(qhostty_kde_tabs_integration_test PRIVATE
    qhostty_frontend Qt6::Test)
  set_target_properties(qhostty_kde_tabs_integration_test PROPERTIES
    BUILD_RPATH "${GHOSTTY_PREFIX}/lib")
  add_test(NAME qhostty_kde_tabs_integration
    COMMAND qhostty_kde_tabs_integration_test)
  set_tests_properties(qhostty_kde_tabs_integration PROPERTIES
    ENVIRONMENT
      "QT_QPA_PLATFORM=offscreen;QHOSTTY_DISABLE_GLOBAL_SHORTCUTS=1")
endif()
