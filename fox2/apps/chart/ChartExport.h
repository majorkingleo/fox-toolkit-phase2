#ifndef CHARTEXPORT_H
#define CHARTEXPORT_H

#include "fx.h"
#include "FXCharts.h"
#include <string>
#include <vector>

namespace FXCHARTDEMO {

using namespace FX;


// Export the stacked plots of a chart document as they are shown on screen.
// The plots must have been laid out and drawn once (plot area known).
// All functions return false if nothing could be written.

enum ChartExportFormat {
  CHART_EXPORT_SVG,             // Scalable vector graphics
  CHART_EXPORT_PNG,             // Bitmap, rendered with the window font
  CHART_EXPORT_CSV,             // Visible series of the current X range
  CHART_EXPORT_DIB              // Bitmap as CF_DIB bytes, for the Windows clipboard
  };

// Render the chart in the given format into memory (UTF-8 text or PNG bytes)
FXbool renderChart(const std::vector<FXCHART::FX2DPlot*>& plots,ChartExportFormat format,std::string& data);

// Render the chart and write it to a file
FXbool exportChart(const std::vector<FXCHART::FX2DPlot*>& plots,ChartExportFormat format,const FXString& filename);

}

#endif
