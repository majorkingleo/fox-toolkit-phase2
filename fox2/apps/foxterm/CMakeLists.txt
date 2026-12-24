add_executable(foxterm
  LcarsButton.cpp
  LcarsFrame.cpp
  LcarsPalette.cpp
  Profiles.cpp
  TerminalTabBar.cpp
  TerminalWindow.cpp
  main.cpp)
target_link_libraries(foxterm PRIVATE FOX::FOX m)
