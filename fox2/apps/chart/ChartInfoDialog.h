#ifndef CHARTINFODIALOG_H
#define CHARTINFODIALOG_H

#include "fx.h"
#include <vector>

namespace FXCHARTDEMO {

using namespace FX;


/// Statistics of one plotted series over the visible part of a chart
struct ChartSeriesStats {
  FXString name;
  FXColor color;
  FXint count;
  FXdouble minimum;
  FXdouble maximum;
  FXdouble mean;
  ChartSeriesStats():color(0),count(0),minimum(0.0),maximum(0.0),mean(0.0){ }
  };


/// Non-modal dialog listing minimum, maximum and mean of the plotted series
class ChartInfoDialog : public FXDialogBox {
  FXDECLARE(ChartInfoDialog)
protected:
  FXLabel* rangeLabel;
  FXIconList* list;
  FXdouble layoutScale;
  std::vector<FXIcon*> swatches;
  std::vector<FXColor> swatchColors;
  FXint swatchWidth;
  FXint swatchHeight;
  void applyLayoutScale(FXdouble factor);
  void applyColumnWidths();
  FXIcon* makeSwatch(FXColor color);
  void clearSwatches();
private:
  ChartInfoDialog(){ }
  ChartInfoDialog(const ChartInfoDialog&);
  ChartInfoDialog& operator=(const ChartInfoDialog&);
public:
  ChartInfoDialog(FXWindow* owner,const FXString& title);
  virtual ~ChartInfoDialog();
  virtual void applyTheme(FXTheme* theme) override;

  /// Show the description of the visible range and the statistics of every series
  void setStats(const FXString& range,const std::vector<ChartSeriesStats>& stats);
  };

}

#endif
