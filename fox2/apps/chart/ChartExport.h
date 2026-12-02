#ifndef CHARTEXPORT_H
#define CHARTEXPORT_H

#include "fx.h"
#include "FXCharts.h"
#include <vector>

namespace FXCHARTDEMO {

using namespace FX;


// Export the stacked plots of a chart document as they are shown on screen.
// The plots must have been laid out and drawn once (plot area known).
// All functions return false if nothing could be written.

// Scalable vector graphics
FXbool exportChartSvg(const std::vector<FXCHART::FX2DPlot*>& plots,const FXString& filename);

// Bitmap, rendered with the window font
FXbool exportChartPng(const std::vector<FXCHART::FX2DPlot*>& plots,const FXString& filename);

// Visible series of the current X range as comma separated values
FXbool exportChartCsv(const std::vector<FXCHART::FX2DPlot*>& plots,const FXString& filename);

}

#endif
