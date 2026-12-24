add_executable(foxterm
  icons.h
  HistoryDialog.cpp
  HistoryView.cpp
  LcarsButton.cpp
  LcarsFrame.cpp
  LcarsPalette.cpp
  Profiles.cpp
  RailShells.cpp
  RailShells_win32.cpp
  TerminalTabBar.cpp
  TerminalWindow.cpp
  main.cpp)
target_link_libraries(foxterm PRIVATE FOX::FOX m)


add_custom_command(TARGET foxterm POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/fonts
          $<TARGET_FILE_DIR:foxterm>/fonts)

install(DIRECTORY fonts DESTINATION ${CMAKE_INSTALL_DATADIR}/foxterm)
