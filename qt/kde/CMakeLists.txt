# KDE Frameworks integration. Everything Qhostty-KDE adds on top of the
# shared frontend lives in this directory so that syncing the rest of the
# tree stays cheap. Without QHOSTTY_KDE the frontend builds as before.

option(QHOSTTY_KDE "Use KDE Frameworks for icons, menus and settings" ON)

if(QHOSTTY_KDE)
  find_package(KF6IconThemes QUIET)
endif()

if(NOT (QHOSTTY_KDE AND KF6IconThemes_FOUND))
  return()
endif()

qt_add_library(qhostty_kde STATIC
  ContextMenuDecoration.cpp
  KdeHooks.h
  KeySequenceFromTrigger.cpp
  KeySequenceFromTrigger.h
)
add_dependencies(qhostty_kde qhostty_libghostty)
target_include_directories(qhostty_kde PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(qhostty_kde PUBLIC cxx_std_20)
target_compile_definitions(qhostty_kde PUBLIC QHOSTTY_KDE=1)
target_compile_options(qhostty_kde PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(qhostty_kde PUBLIC
  Ghostty::Core
  Qt6::Widgets
  KF6::IconThemes
)

if(BUILD_TESTING)
  find_package(Qt6 6.5 REQUIRED COMPONENTS Test)

  qt_add_executable(qhostty_kde_menu_test tests/tst_ContextMenuDecoration.cpp)
  target_compile_options(qhostty_kde_menu_test PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(qhostty_kde_menu_test PRIVATE qhostty_kde Qt6::Test)
  set_target_properties(qhostty_kde_menu_test PROPERTIES
    BUILD_RPATH "${GHOSTTY_PREFIX}/lib")
  add_test(NAME qhostty_kde_menu COMMAND qhostty_kde_menu_test)
  set_tests_properties(qhostty_kde_menu PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
