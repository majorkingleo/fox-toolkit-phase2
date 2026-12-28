# Release version shown in the About box.  The release scripts pass it in;
# a local build asks scripts/foxterm-version.sh, which reads the git tag.
set(FOXTERM_VERSION "" CACHE STRING "FOXTerm release version")
if(FOXTERM_VERSION STREQUAL "")
  find_program(FOXTERM_BASH bash)
  if(FOXTERM_BASH)
    execute_process(
      COMMAND "${FOXTERM_BASH}" "${CMAKE_CURRENT_SOURCE_DIR}/../../../scripts/foxterm-version.sh"
      OUTPUT_VARIABLE FOXTERM_VERSION
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
      RESULT_VARIABLE FOXTERM_VERSION_RESULT)
    if(NOT FOXTERM_VERSION_RESULT EQUAL 0)
      set(FOXTERM_VERSION "")
    endif()
  endif()
endif()
if(FOXTERM_VERSION STREQUAL "")
  set(FOXTERM_VERSION "development")
endif()
message(STATUS "FOXTerm version: ${FOXTERM_VERSION}")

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
  desktopicon.cpp
  main.cpp)
target_link_libraries(foxterm PRIVATE FOX::FOX m)
target_compile_definitions(foxterm PRIVATE FOXTERM_VERSION_STRING="${FOXTERM_VERSION}")
if(WIN32)
  target_link_libraries(foxterm PRIVATE ole32 uuid shell32)
  file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/foxterm.ico" FOXTERM_ICON_NATIVE)
  file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/foxterm.manifest" FOXTERM_MANIFEST_NATIVE)
  set(FOXTERM_VERSION_COMMA "0,0,0,0")
  if(FOXTERM_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)")
    set(FOXTERM_VERSION_COMMA "${CMAKE_MATCH_1},${CMAKE_MATCH_2},${CMAKE_MATCH_3},0")
  endif()
  configure_file(foxterm.rc.in "${CMAKE_CURRENT_BINARY_DIR}/foxterm.rc" @ONLY)
  target_sources(foxterm PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/foxterm.rc")
endif()


add_custom_command(TARGET foxterm POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_CURRENT_SOURCE_DIR}/fonts
          $<TARGET_FILE_DIR:foxterm>/fonts
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${CMAKE_CURRENT_SOURCE_DIR}/foxterm.png
          $<TARGET_FILE_DIR:foxterm>/foxterm.png
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${CMAKE_CURRENT_SOURCE_DIR}/foxterm.ico
          $<TARGET_FILE_DIR:foxterm>/foxterm.ico)

install(DIRECTORY fonts DESTINATION ${CMAKE_INSTALL_DATADIR}/foxterm)
install(FILES foxterm.png foxterm.ico DESTINATION ${CMAKE_INSTALL_DATADIR}/foxterm)
