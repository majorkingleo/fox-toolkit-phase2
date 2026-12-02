set(CHART_ICON_SVGS
  icons/x-axis-label.svg
  icons/date-axis.svg
  icons/y-axis-label.svg
  icons/autofix-y-axis.svg
  icons/split-chart.svg
  icons/reset-zoom.svg
  icons/zoom.svg
  icons/data-series.svg
  icons/crop.svg
  icons/drag.svg
  icons/detach.svg
  icons/close.svg
  icons/broom.svg
  icons/info.svg
  icons/dark/x-axis-label.svg
  icons/dark/date-axis.svg
  icons/dark/y-axis-label.svg
  icons/dark/autofix-y-axis.svg
  icons/dark/split-chart.svg
  icons/dark/reset-zoom.svg
  icons/dark/zoom.svg
  icons/dark/data-series.svg
  icons/dark/crop.svg
  icons/dark/drag.svg
  icons/dark/detach.svg
  icons/dark/close.svg
  icons/dark/broom.svg
  icons/dark/info.svg)

set(CHART_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${CHART_GENERATED_DIR}")
set(CHART_ICONS_H "${CHART_GENERATED_DIR}/icons.h")
set(CHART_ICONS_CPP "${CHART_GENERATED_DIR}/icons.cpp")

set(CHART_ICON_RESOURCES
  -r chart_x_axis_label icons/x-axis-label.svg
  -r chart_date_axis icons/date-axis.svg
  -r chart_y_axis_label icons/y-axis-label.svg
  -r chart_autofix_y_axis icons/autofix-y-axis.svg
  -r chart_split_chart icons/split-chart.svg
  -r chart_reset_zoom icons/reset-zoom.svg
  -r chart_zoom icons/zoom.svg
  -r chart_data_series icons/data-series.svg
  -r chart_crop icons/crop.svg
  -r chart_drag icons/drag.svg
  -r chart_detach icons/detach.svg
  -r chart_close icons/close.svg
  -r chart_broom icons/broom.svg
  -r chart_info icons/info.svg
  -r chart_dark_x_axis_label icons/dark/x-axis-label.svg
  -r chart_dark_date_axis icons/dark/date-axis.svg
  -r chart_dark_y_axis_label icons/dark/y-axis-label.svg
  -r chart_dark_autofix_y_axis icons/dark/autofix-y-axis.svg
  -r chart_dark_split_chart icons/dark/split-chart.svg
  -r chart_dark_reset_zoom icons/dark/reset-zoom.svg
  -r chart_dark_zoom icons/dark/zoom.svg
  -r chart_dark_data_series icons/dark/data-series.svg
  -r chart_dark_crop icons/dark/crop.svg
  -r chart_dark_drag icons/dark/drag.svg
  -r chart_dark_detach icons/dark/detach.svg
  -r chart_dark_close icons/dark/close.svg
  -r chart_dark_broom icons/dark/broom.svg
  -r chart_dark_info icons/dark/info.svg)

add_custom_command(
  OUTPUT "${CHART_ICONS_H}" "${CHART_ICONS_CPP}"
  COMMAND $<TARGET_FILE:reswrap> -h -o "${CHART_ICONS_H}" -r marble marble.bmp
  COMMAND $<TARGET_FILE:reswrap> -h -a -oa "${CHART_ICONS_H}" ${CHART_ICON_RESOURCES}
  COMMAND $<TARGET_FILE:reswrap> -s -i "${CHART_ICONS_H}" -o "${CHART_ICONS_CPP}" -r marble marble.bmp
  COMMAND $<TARGET_FILE:reswrap> -s -a -oa "${CHART_ICONS_CPP}" ${CHART_ICON_RESOURCES}
  DEPENDS reswrap marble.bmp ${CHART_ICON_SVGS}
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  VERBATIM)

# The chart widgets (FXAxis, FXChart, FXData, FXCurve, FX2DChart, FX2DPlot) are part of libFOX
set(CHART_SOURCES
  "${CHART_ICONS_CPP}")

add_executable(charttest
  ${CHART_SOURCES}
  live/LiveSource.cpp
  charttest.cpp)
target_include_directories(charttest PRIVATE "${CHART_GENERATED_DIR}")
target_link_libraries(charttest PRIVATE FOX::FOX m)

add_executable(chartdemo
  ${CHART_SOURCES}
  "${CHART_ICONS_H}"
  CSVReader.h
  CSVReader.cpp
  ChartDemoWindow.h
  ChartAssignmentDialog.h
  ChartAssignmentDialog.cpp
  ChartInfoDialog.h
  ChartInfoDialog.cpp
  ChartExport.h
  ChartExport.cpp
  ChartDetachedWindow.h
  ChartDetachedWindow.cpp
  ChartDemoUtils.h
  ChartDemoUtils.cpp
  ChartTabItem.h
  ChartTabItem.cpp
  chartdemo.cpp
  chartdemo_main.cpp)
target_include_directories(chartdemo PRIVATE "${CHART_GENERATED_DIR}")
target_link_libraries(chartdemo PRIVATE FOX::FOX m)
if(FOX_ZLIB_LIBRARY)
  target_include_directories(chartdemo PRIVATE "${FOX_ZLIB_INCLUDE_DIR}")
  target_link_libraries(chartdemo PRIVATE "${FOX_ZLIB_LIBRARY}")
endif()
