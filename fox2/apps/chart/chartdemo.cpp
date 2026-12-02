#include "fx.h"
#include "FXSVGIcon.h"
#include "FXCharts.h"
#include "FXInteractivePlot.h"
#include "CSVReader.h"
#include "ChartDemoWindow.h"
#include "ChartAssignmentDialog.h"
#include "ChartInfoDialog.h"
#include "ChartDemoUtils.h"
#include "ChartExport.h"
#include "ChartTabItem.h"
#include "ChartDetachedWindow.h"
#include "icons.h"
#include <algorithm>
#include <memory>
#include <vector>
#include <cstdio>
#include <cstring>
#include <cmath>

#if defined(WIN32)
#include <windows.h>
#endif

namespace FXCHARTDEMO {

#define TOPIC_DND 1004

using namespace FX;
using namespace FXCHART;


class CSVLoadTask : public FXThread {
private:
  FXMutex progressMutex;
  FXuint progress;
  static void reportProgress(void* context,FXuint value){
    CSVLoadTask* task=(CSVLoadTask*)context;
    FXScopedMutex lock(task->progressMutex);
    task->progress=value;
    }
public:
  FXString filename;
  CSVTable table;
  FXString error;
  FXbool success;
  CSVLoadTask(const FXString& path):progress(0),filename(path),success(false){ }
  FXuint getProgress(){
    FXScopedMutex lock(progressMutex);
    return progress;
    }
  virtual FXint run() override {
    success=readCSV(filename,table,error,reportProgress,this);
    return success?0:1;
    }
  };


// Number of decimals needed to show a tick step without losing its value
static FXint tickDecimals(FXdouble step){
  FXdouble scaled=step;
  for(FXint decimals=0; decimals<3; decimals++){
    if(FXABS(scaled-Math::round(scaled))<=1.0e-7*FXMAX(1.0,FXABS(scaled))) return decimals;
    scaled*=10.0;
    }
  return 3;
  }


// Show elapsed time with the unit that fits the tick spacing
static FXString formatElapsedTick(FXdouble value,FXdouble spacing){
  FXdouble scale=1.0;
  const FXchar* suffix="s";
  if(spacing>=2.0*86400.0){ scale=86400.0; suffix="d"; }
  else if(spacing>=2.0*3600.0){ scale=3600.0; suffix="h"; }
  else if(spacing>=2.0*60.0){ scale=60.0; suffix="m"; }
  FXdouble step=spacing/scale;
  FXint decimals=tickDecimals(step);
  if(scale>1.0 && step>=10.0) decimals=0;
  return FXString::value("%.*f%s",decimals,value/scale,suffix);
  }


// Show an absolute timestamp as a date, month, year or clock time
static FXString formatDateTick(FXdouble value,FXdouble spacing,FXdouble origin){
  FXdouble absolute=value+origin;
  FXdouble day=std::floor(absolute/86400.0);
  FXdouble seconds=absolute-day*86400.0;
  FXint dayseconds=(FXint)std::floor(seconds+0.5);
  FXDate date;
  date.setTime((FXTime)Math::round(absolute*1.0e9));
  if(dayseconds>=86400){
    dayseconds-=86400;
    date.addDays(1);
    }
  FXint year=0,month=0,dayofmonth=0;
  date.getDate(year,month,dayofmonth);
  FXint hour=dayseconds/3600;
  FXint minute=(dayseconds/60)%60;
  FXint second=dayseconds%60;
  if(spacing>=86400.0*300.0) return FXString::value("%04d",year);
  if(spacing>=86400.0*20.0) return FXString::value("%04d-%02d",year,month);
  if(spacing>=86400.0) return FXString::value("%04d-%02d-%02d",year,month,dayofmonth);
  if(spacing>=60.0) return FXString::value("%02d-%02d %02d:%02d",month,dayofmonth,hour,minute);
  return FXString::value("%02d-%02d %02d:%02d:%02d",month,dayofmonth,hour,minute,second);
  }


// Format the x tick labels of a timestamp column
static FXString formatChartXAxisNumber(FXdouble value,FXdouble spacing,void* context){
  ChartDocument* document=(ChartDocument*)context;
  if(!document || !Math::fpFinite(value) || !Math::fpFinite(spacing) || spacing<=0.0) return FXString::value("%g",value);
  FXint column=document->selectedx;
  if(column<0 || column>=(FXint)document->table.columns.size() || !document->table.columns[column].timestamp) return FXString::value("%g",value);
  if(document->xdates) return formatDateTick(value,spacing,document->table.columns[column].timeOrigin);
  return formatElapsedTick(value,spacing);
  }


FXDEFMAP(ChartDemoWindow) ChartDemoWindowMap[]={
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_OPEN,ChartDemoWindow::onCmdOpen),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_QUIT,ChartDemoWindow::onCmdQuit),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_THEME_CLASSIC,ChartDemoWindow::onTheme),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_THEME_DARK,ChartDemoWindow::onTheme),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_THEME_BREEZE,ChartDemoWindow::onTheme),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_THEME_BREEZE_DARK,ChartDemoWindow::onTheme),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_THEME_BREEZE_DARK_LAYAN,ChartDemoWindow::onTheme),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_THEME_BONAFIDES_DARK,ChartDemoWindow::onTheme),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_XCOLUMN,ChartDemoWindow::onXColumn),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_X_AXIS_MODE,ChartDemoWindow::onXAxisMode),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_X_DESCRIPTION,ChartDemoWindow::onAxisDescription),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_Y_DESCRIPTION,ChartDemoWindow::onAxisDescription),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_AUTOFIT_Y,ChartDemoWindow::onAutoFitY),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_RESET_ZOOM,ChartDemoWindow::onResetZoom),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_SPLIT_CHART,ChartDemoWindow::onSplitChart),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_INFO,ChartDemoWindow::onInfo),
  FXMAPFUNC(SEL_TIMEOUT,ChartDemoWindow::ID_INFO_UPDATE,ChartDemoWindow::onInfoUpdate),
  FXMAPFUNC(SEL_CHANGED,ChartDemoWindow::ID_PLOT_CHANGED,ChartDemoWindow::onPlotChanged),
  FXMAPFUNC(SEL_RIGHTBUTTONPRESS,ChartDemoWindow::ID_PLOT_CHANGED,ChartDemoWindow::onPlotContext),
  FXMAPFUNCS(SEL_COMMAND,ChartDemoWindow::ID_COPY_SVG,ChartDemoWindow::ID_COPY_CSV,ChartDemoWindow::onCopy),
  FXMAPFUNC(SEL_CLIPBOARD_REQUEST,0,ChartDemoWindow::onClipboardRequest),
  FXMAPFUNCS(SEL_COMMAND,ChartDemoWindow::ID_EXPORT_SVG,ChartDemoWindow::ID_EXPORT_CSV,ChartDemoWindow::onExport),
  FXMAPFUNC(SEL_CHANGED,ChartDemoWindow::ID_XSCROLL,ChartDemoWindow::onXScroll),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_XSCROLL,ChartDemoWindow::onXScroll),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_SERIES,ChartDemoWindow::onSeries),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_SERIES_ALL,ChartDemoWindow::onSeriesSelection),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_SERIES_NONE,ChartDemoWindow::onSeriesSelection),
  FXMAPFUNC(SEL_TIMEOUT,ChartDemoWindow::ID_LOAD_POLL,ChartDemoWindow::onLoadPoll),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_SPLITTER_CHANGED,ChartDemoWindow::onSplitterChanged),
  FXMAPFUNC(SEL_CHANGED,ChartDemoWindow::ID_SERIES_FILTER,ChartDemoWindow::onSeriesFilter),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_SERIES_PANEL,ChartDemoWindow::onSeriesPanel),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_DETACH,ChartDemoWindow::onDetach),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_CLOSE_TAB,ChartDemoWindow::onCloseTab),
  FXMAPFUNC(SEL_DND_ENTER,ChartDemoWindow::ID_DETACH,ChartDemoWindow::onTabDNDEnter),
  FXMAPFUNC(SEL_DND_MOTION,ChartDemoWindow::ID_DETACH,ChartDemoWindow::onTabDNDMotion),
  FXMAPFUNC(SEL_DND_DROP,ChartDemoWindow::ID_DETACH,ChartDemoWindow::onTabDNDDrop),
  FXMAPFUNC(SEL_DND_ENTER,ChartDemoWindow::ID_TAB_DROP,ChartDemoWindow::onTabDNDEnter),
  FXMAPFUNC(SEL_DND_MOTION,ChartDemoWindow::ID_TAB_DROP,ChartDemoWindow::onTabDNDMotion),
  FXMAPFUNC(SEL_DND_DROP,ChartDemoWindow::ID_TAB_DROP,ChartDemoWindow::onTabDNDDrop),
  FXMAPFUNC(SEL_COMMAND,ChartDemoWindow::ID_PLOT_TOOL,ChartDemoWindow::onPlotTool),
  FXMAPFUNC(SEL_CLOSE,ChartDemoWindow::ID_DETACHED_CLOSE,ChartDemoWindow::onDetachedClose),
  FXMAPFUNC(SEL_CLOSE,ChartDemoWindow::ID_MAIN_CLOSE,ChartDemoWindow::onMainClose),
  };

FXIMPLEMENT(ChartDemoWindow,FXMainWindow,ChartDemoWindowMap,ARRAYNUMBER(ChartDemoWindowMap))


static const FXColor seriesColors[]={
  FXRGB(220,50,47),FXRGB(38,139,210),FXRGB(133,153,0),FXRGB(211,54,130),
  FXRGB(42,161,152),FXRGB(203,75,22),FXRGB(108,113,196),FXRGB(181,137,0),
  FXRGB(88,110,117),FXRGB(0,121,107),FXRGB(156,39,176),FXRGB(63,81,181)
  };


static void applyPlotColors(FX2DPlot* plot,FXColor background,FXColor foreground,FXColor majorgrid,FXColor minorgrid);


static FXInteractivePlot* createChartPlot(FXComposite* parent,FXObject* target,FXSelector selector,FXFont* verticalFont,FXFont* numberFont,FXint plotHeight){
  FXInteractivePlot* plot=new FXInteractivePlot(parent,target,selector,LAYOUT_FILL_X|LAYOUT_FIX_HEIGHT,0,0,0,plotHeight,12,12,12,12);
  plot->getAxis(FX2DChart::XHI)->setStyle(AXIS_OFF);
  plot->getAxis(FX2DChart::YHI)->setStyle(AXIS_OFF);
  plot->getAxis(FX2DChart::YLO)->setLabelFont(verticalFont);
  plot->getAxis(FX2DChart::YLO)->setLabelStyle(TEXT_JUSTIFY_CENTER|TEXT_ATTACH_RIGHT);
  plot->getAxis(FX2DChart::YLO)->setLabelOffset(40);
  plot->getAxis(FX2DChart::YHI)->setLabelFont(verticalFont);
  plot->getAxis(FX2DChart::YHI)->setLabelStyle(TEXT_JUSTIFY_CENTER|TEXT_ATTACH_LEFT);
  plot->getAxis(FX2DChart::YHI)->setLabelOffset(40);
  plot->getAxis(FX2DChart::XLO)->setLabelFont(numberFont);
  plot->getAxis(FX2DChart::XHI)->setLabelFont(numberFont);
  plot->getAxis(FX2DChart::XLO)->setNumberFont(numberFont);
  plot->getAxis(FX2DChart::XHI)->setNumberFont(numberFont);
  plot->getAxis(FX2DChart::YLO)->setNumberFont(numberFont);
  plot->getAxis(FX2DChart::YHI)->setNumberFont(numberFont);
  return plot;
  }


static void alignPlotAreas(ChartDocument* document);


static void updatePlotSizing(ChartDocument* document,FXint plotHeight){
  FXbool single=document->plots.size()==1;
  document->plotStack->setLayoutHints(single?(LAYOUT_FILL_X|LAYOUT_FILL_Y|LAYOUT_TOP):(LAYOUT_FILL_X|LAYOUT_TOP));
  for(FXuval p=0; p<document->plots.size(); p++){
    FX2DPlot* plot=document->plots[p];
    if(single) plot->setLayoutHints(LAYOUT_FILL_X|LAYOUT_FILL_Y);
    else{
      plot->setLayoutHints(LAYOUT_FILL_X|LAYOUT_FIX_HEIGHT);
      plot->setHeight(plotHeight);
      }
    }
  document->plotStack->recalc();
  document->plotStack->layout();
  document->plotScroll->recalc();
  document->plotScroll->layout();
  }


static void ensurePlotCount(ChartDocument* document,FXint count,FXFont* verticalFont,FXFont* numberFont,FXint plotHeight){
  FXObject* target=document->plot->getTarget();
  FXSelector selector=document->plot->getSelector();
  while((FXint)document->plots.size()>count){
    delete document->plots.back();
    document->plots.pop_back();
    }
  while((FXint)document->plots.size()<count){
    FXInteractivePlot* plot=createChartPlot(document->plotStack,target,selector,verticalFont,numberFont,plotHeight);
    document->plots.push_back(plot);
    if(document->plotStack->id()) plot->create();
    FXTheme* theme=document->plot->getApp()->getTheme();
    FXColor surface=theme->color(ROLE_SURFACE);
    applyPlotColors(plot,theme->color(ROLE_WINDOW_BG),theme->color(ROLE_TEXT),contrastColor(surface,20),contrastColor(surface,10));
    }
  document->plotCount=(FXint)document->plots.size();
  document->plot=document->plots[0];
  // The pointer in one plot also draws its vertical line in the others
  for(FXuval a=0; a<document->plots.size(); a++){
    for(FXuval b=a+1; b<document->plots.size(); b++){
      static_cast<FXInteractivePlot*>(document->plots[a])->linkCursor(static_cast<FXInteractivePlot*>(document->plots[b]));
      }
    }
  updatePlotSizing(document,plotHeight);
  }


static void alignPlotAreas(ChartDocument* document){
  FXint anchor=-1;
  FXint rightanchor=-1;
  for(FXuval p=0; p<document->plots.size(); p++){
    document->plots[p]->setPlotLeftAnchor(-1);
    document->plots[p]->setPlotRightAnchor(-1);
    anchor=FXMAX(anchor,document->plots[p]->getNaturalPlotLeft());
    rightanchor=FXMAX(rightanchor,document->plots[p]->getNaturalPlotRight());
    }
  for(FXuval p=0; p<document->plots.size(); p++){
    document->plots[p]->setPlotLeftAnchor(anchor);
    document->plots[p]->setPlotRightAnchor(rightanchor);
    }
  }


// Which Y axes of a plot have a visible curve
static void plotUses(FX2DPlot* plot,FXbool& left,FXbool& right){
  left=false;
  right=false;
  for(FXint i=0; i<plot->numCurves(); i++){
    FXCurve* curve=plot->getCurve(i);
    if(!curve->isVisible()) continue;
    if(curve->getYAxis()==FX2DChart::YHI) right=true;
    else left=true;
    }
  }


// After fitting: a plot with only right axis series shows that range on the left axis too,
// and charts marked "Y axes start at zero" keep zero inside the Y range.
static void adjustYAxes(ChartDocument* document,FXuval p){
  FX2DPlot* plot=document->plots[p];
  FXbool left,right;
  plotUses(plot,left,right);
  if(!left && right){
    FXAxis* ylo=plot->getAxis(FX2DChart::YLO);
    FXAxis* yhi=plot->getAxis(FX2DChart::YHI);
    ylo->setDataRange(yhi->getDataRangeMin(),yhi->getDataRangeMax());
    ylo->setAxisRange(yhi->getAxisRangeMin(),yhi->getAxisRangeMax());
    }
  if(p<document->charts.size() && document->charts[p].yFromZero){
    const FXint sides[2]={FX2DChart::YLO,FX2DChart::YHI};
    for(FXint s=0; s<2; s++){
      FXAxis* axis=plot->getAxis(sides[s]);
      FXdouble lo=axis->getAxisRangeMin();
      FXdouble hi=axis->getAxisRangeMax();
      if(lo>0.0) lo=0.0;
      else if(hi<0.0) hi=0.0;
      else continue;
      axis->setDataRange(lo,hi);
      axis->setAxisRange(lo,hi);
      }
    }
  }


static void updateSplitChartLayout(ChartDocument* document){
  FXint count=(FXint)document->plots.size();
  for(FXint i=0; i<count; i++){
    FX2DPlot* plot=document->plots[i];
    FXAxis* xaxis=plot->getAxis(FX2DChart::XLO);
    FXuint xstyle=xaxis->getStyle()|AXIS_NUMBERS;
    if(i==count-1){
      if(document->xtoggle->getState()) xstyle|=AXIS_LABEL;
      else xstyle&=~AXIS_LABEL;
      }
    else xstyle&=~(AXIS_LABEL|AXIS_NUMBERS);
    xaxis->setStyle(xstyle);
    FXAxis* yaxis=plot->getAxis(FX2DChart::YLO);
    if(document->ytoggle->getState()) yaxis->setStyle(yaxis->getStyle()|AXIS_LABEL);
    else yaxis->setStyle(yaxis->getStyle()&~AXIS_LABEL);
    ChartLayoutInfo none;
    const ChartLayoutInfo& info=(FXuval)i<document->charts.size()?document->charts[i]:none;
    yaxis->setLabel(info.leftTitle.empty()?FXString("Value"):info.leftTitle);
    FXAxis* yhigh=plot->getAxis(FX2DChart::YHI);
    yhigh->setLabel(info.rightTitle.empty()?FXString("Value 2"):info.rightTitle);
    FXbool hasleft,hasright;
    plotUses(plot,hasleft,hasright);
    if(hasright) yhigh->setStyle(AXIS_LINE|AXIS_NUMBERS|AXIS_TICKS_MAJOR|AXIS_TICKS_MINOR|AXIS_TICKS_INSIDE|AXIS_TICKS_AUTO|(document->ytoggle->getState()?AXIS_LABEL:0));
    else yhigh->setStyle(AXIS_OFF);
    }
  document->plotStack->recalc();
  document->plotStack->layout();
  document->plotScroll->recalc();
  document->plotScroll->layout();
  alignPlotAreas(document);
  }


static void applyPlotColors(FX2DPlot* plot,FXColor background,FXColor foreground,FXColor majorgrid,FXColor minorgrid){
  FillStyle back=plot->getBackStyle();
  back.forecolor=background;
  back.backcolor=background;
  back.lower=background;
  back.upper=background;
  plot->setBackStyle(back);
  FillStyle chart=plot->getChartStyle();
  chart.forecolor=background;
  chart.backcolor=background;
  chart.lower=background;
  chart.upper=background;
  plot->setChartStyle(chart);
  plot->setCaptionColor(foreground);
  for(FXint axis=0; axis<4; axis++){
    FXAxis* item=plot->getAxis(axis);
    item->setAxisColor(foreground);
    item->setTickColors(foreground,foreground);
    item->setGridColors(majorgrid,minorgrid);
    item->setLabelColor(foreground);
    item->setNumberColor(foreground);
    }
  }


static const FXchar detach_hover_svg[]="<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" height=\"16\" viewBox=\"0 0 16 16\"><rect x=\"0.5\" y=\"0.5\" width=\"15\" height=\"15\" rx=\"3\" fill=\"#dbeafe\" stroke=\"#60a5fa\"/><g fill=\"none\" stroke=\"#1d4ed8\" stroke-linecap=\"round\" stroke-linejoin=\"round\" stroke-width=\"1.4\"><path d=\"M9 3H4.5A1.5 1.5 0 0 0 3 4.5v7A1.5 1.5 0 0 0 4.5 13h7a1.5 1.5 0 0 0 1.5-1.5V7\"/><path d=\"M8 8l5-5m-4 0h4v4\"/></g></svg>";
static const FXchar detach_pressed_svg[]="<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" height=\"16\" viewBox=\"0 0 16 16\"><rect x=\"0.5\" y=\"0.5\" width=\"15\" height=\"15\" rx=\"3\" fill=\"#bfdbfe\" stroke=\"#2563eb\"/><g fill=\"none\" stroke=\"#1e40af\" stroke-linecap=\"round\" stroke-linejoin=\"round\" stroke-width=\"1.4\"><path d=\"M9 3H4.5A1.5 1.5 0 0 0 3 4.5v7A1.5 1.5 0 0 0 4.5 13h7a1.5 1.5 0 0 0 1.5-1.5V7\"/><path d=\"M8 8l5-5m-4 0h4v4\"/></g></svg>";
static const FXchar close_hover_svg[]="<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" height=\"16\" viewBox=\"0 0 16 16\"><rect x=\"0.5\" y=\"0.5\" width=\"15\" height=\"15\" rx=\"3\" fill=\"#dbeafe\" stroke=\"#60a5fa\"/><path d=\"M5 5l6 6M11 5l-6 6\" fill=\"none\" stroke=\"#1d4ed8\" stroke-width=\"1.4\" stroke-linecap=\"round\"/></svg>";
static const FXchar close_pressed_svg[]="<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"16\" height=\"16\" viewBox=\"0 0 16 16\"><rect x=\"0.5\" y=\"0.5\" width=\"15\" height=\"15\" rx=\"3\" fill=\"#bfdbfe\" stroke=\"#2563eb\"/><path d=\"M5 5l6 6M11 5l-6 6\" fill=\"none\" stroke=\"#1e40af\" stroke-width=\"1.4\" stroke-linecap=\"round\"/></svg>";


ChartDemoWindow::ChartDemoWindow(FXApp* app):FXMainWindow(app,"FOX Chart Demo",nullptr,nullptr,DECOR_ALL,20,20,1100,720){
    syncingPlots=false;
  plotMenu=nullptr;
  menuDocument=nullptr;
  clipFormat=CHART_EXPORT_SVG;
  svgType=pngType=pngNamedType=csvType=0;
  fontDPI=0;
  fontScale=0.0;
  pixelScale=0.0;
  verticalLabelFont=new FXFont(app,"helvetica",14,FXFont::Normal,FXFont::Straight,FONTENCODING_DEFAULT,FXFont::NonExpanded,FXFont::Scalable|FXFont::Rotatable);
  verticalLabelFontDesc=verticalLabelFont->getFontDesc();
  verticalLabelFont->setAngle(90*64);
  numberFont=app->getNormalFont();
  FXColor background=app->getTheme()->color(ROLE_WINDOW_BG);
  FXbool dark=(FXREDVAL(background)*299+FXGREENVAL(background)*587+FXBLUEVAL(background)*114)<128000;
    iconsDark=dark;
  detachIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_detach:chart_detach),FXRGB(192,192,192),0,16,16);
  detachHoverIcon=new FXSVGIcon(app,(const FXuchar*)detach_hover_svg,FXRGB(192,192,192),0,16,16);
  detachPressedIcon=new FXSVGIcon(app,(const FXuchar*)detach_pressed_svg,FXRGB(192,192,192),0,16,16);
  closeIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_close:chart_close),FXRGB(192,192,192),0,16,16);
  closeHoverIcon=new FXSVGIcon(app,(const FXuchar*)close_hover_svg,FXRGB(192,192,192),0,16,16);
  closePressedIcon=new FXSVGIcon(app,(const FXuchar*)close_pressed_svg,FXRGB(192,192,192),0,16,16);
  closeHoverIcon=new FXSVGIcon(app,(const FXuchar*)close_hover_svg,FXRGB(192,192,192),0,16,16);
  closePressedIcon=new FXSVGIcon(app,(const FXuchar*)close_pressed_svg,FXRGB(192,192,192),0,16,16);
  autoFitYIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_autofix_y_axis:chart_autofix_y_axis),FXRGB(192,192,192),0,20,20);
  resetZoomIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_reset_zoom:chart_reset_zoom),FXRGB(192,192,192),0,24,24);
  splitChartIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_split_chart:chart_split_chart),FXRGB(192,192,192),0,20,20);
  infoIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_info:chart_info),FXRGB(192,192,192),0,20,20);
  xAxisIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_x_axis_label:chart_x_axis_label),FXRGB(192,192,192),0,20,20);
  dateAxisIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_date_axis:chart_date_axis),FXRGB(192,192,192),0,20,20);
  yAxisIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_y_axis_label:chart_y_axis_label),FXRGB(192,192,192),0,20,20);
  seriesIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_data_series:chart_data_series),FXRGB(192,192,192),0,20,20);
  zoomIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_zoom:chart_zoom),FXRGB(192,192,192),0,20,20);
  dragIcon=new FXSVGIcon(app,(const FXuchar*)(dark?chart_dark_drag:chart_drag),FXRGB(192,192,192),0,20,20);
  menubar=new FXMenuBar(this,LAYOUT_SIDE_TOP|LAYOUT_FILL_X);
  filemenu=new FXMenuPane(this);
  new FXMenuCommand(filemenu,"&Open Data...\tCtl-O\tOpen delimited text, OpenDocument or Excel files",nullptr,this,ID_OPEN);
  new FXMenuCommand(filemenu,"&Quit\tCtl-Q",nullptr,this,ID_QUIT);
  new FXMenuTitle(menubar,"&File",nullptr,filemenu);
  plotMenu=new FXMenuPane(this);
  new FXMenuCommand(plotMenu,"Copy as SVG",nullptr,this,ID_COPY_SVG);
  new FXMenuCommand(plotMenu,"Copy as PNG",nullptr,this,ID_COPY_PNG);
  new FXMenuCommand(plotMenu,"Copy as CSV",nullptr,this,ID_COPY_CSV);
  new FXMenuSeparator(plotMenu);
  new FXMenuCommand(plotMenu,"Export as SVG...",nullptr,this,ID_EXPORT_SVG);
  new FXMenuCommand(plotMenu,"Export as PNG...",nullptr,this,ID_EXPORT_PNG);
  new FXMenuCommand(plotMenu,"Export as CSV...",nullptr,this,ID_EXPORT_CSV);
  FXMenuPane* thememenu=new FXMenuPane(this);
  classicTheme=new FXMenuRadio(thememenu,"FOX default",this,ID_THEME_CLASSIC);
  darkTheme=new FXMenuRadio(thememenu,"FOX dark",this,ID_THEME_DARK);
  breezeTheme=new FXMenuRadio(thememenu,"FOX Breeze Light",this,ID_THEME_BREEZE);
  breezeDarkTheme=new FXMenuRadio(thememenu,"FOX Breeze Dark",this,ID_THEME_BREEZE_DARK);
  breezeDarkLayanTheme=new FXMenuRadio(thememenu,"FOX Breeze Dark Layan",this,ID_THEME_BREEZE_DARK_LAYAN);
  bonaFidesDarkTheme=new FXMenuRadio(thememenu,"FOX BonaFides Dark",this,ID_THEME_BONAFIDES_DARK);
  FXColor surface=app->getTheme()->color(ROLE_SURFACE);
  if(surface==FXRGB(45,45,45)) themePreset=THEME_PRESET_DARK;
  else if(surface==FXRGB(239,240,241)) themePreset=THEME_PRESET_BREEZE;
  else if(surface==FXRGB(32,35,38)) themePreset=THEME_PRESET_BREEZE_DARK;
  else if(surface==FXRGB(49,49,58)) themePreset=THEME_PRESET_BREEZE_DARK_LAYAN;
  else if(surface==FXRGB(31,42,57)) themePreset=THEME_PRESET_BONAFIDES_DARK;
  else themePreset=THEME_PRESET_CLASSIC;
  classicTheme->setCheck(themePreset==THEME_PRESET_CLASSIC);
  darkTheme->setCheck(themePreset==THEME_PRESET_DARK);
  breezeTheme->setCheck(themePreset==THEME_PRESET_BREEZE);
  breezeDarkTheme->setCheck(themePreset==THEME_PRESET_BREEZE_DARK);
  breezeDarkLayanTheme->setCheck(themePreset==THEME_PRESET_BREEZE_DARK_LAYAN);
  bonaFidesDarkTheme->setCheck(themePreset==THEME_PRESET_BONAFIDES_DARK);
  new FXMenuTitle(menubar,"&Theme",nullptr,thememenu);

  statusbar=new FXStatusBar(this,LAYOUT_SIDE_BOTTOM|LAYOUT_FILL_X);
  statusbar->getStatusLine()->setNormalText("Ready");
  loadingBar=new FXProgressBar(statusbar,nullptr,0,PROGRESSBAR_PERCENTAGE|LAYOUT_FIX_WIDTH|LAYOUT_FILL_Y|FRAME_SUNKEN|FRAME_THICK,0,0,220);
  loadingBar->setTotal(100);
  loadingBar->hide();
  tabs=new FXTabBook(this,nullptr,0,TABBOOK_TOPTABS|LAYOUT_SIDE_TOP|LAYOUT_FILL_X|LAYOUT_FILL_Y);
  FXTabItem* welcomeTab=new FXTabItem(tabs,"Welcome");
  welcomeTab->setTarget(this);
  welcomeTab->setSelector(ID_TAB_DROP);
  welcomeTab->dropEnable();
  FXVerticalFrame* page=new FXVerticalFrame(tabs,LAYOUT_FILL_X|LAYOUT_FILL_Y|FRAME_THICK|FRAME_RAISED,0,0,0,0,12,12,12,12);
  welcome=new FXLabel(page,"Open one or more CSV, OpenDocument (.ods) or Excel (.xlsx) files to plot their numeric columns.\n\nThe importer detects common delimiters, quoted fields, UTF encodings and Windows-1252 text.\nDate/time columns are detected and selected as the default X axis when available.",nullptr,JUSTIFY_CENTER_X|JUSTIFY_CENTER_Y|LAYOUT_FILL_X|LAYOUT_FILL_Y);
  welcome->setTarget(this);
  welcome->setSelector(ID_TAB_DROP);
  welcome->dropEnable();
  setTarget(this);
  setSelector(ID_MAIN_CLOSE);
  }


// Create the main window and realize its chart font for the current monitor
void ChartDemoWindow::create(){
  FXMainWindow::create();
  svgType=getApp()->registerDragType("image/svg+xml");
  pngType=getApp()->registerDragType("image/png");
  csvType=getApp()->registerDragType("text/csv");
#if defined(WIN32)
  pngNamedType=getApp()->registerDragType("PNG");
#endif
  detachIcon->create();
  detachHoverIcon->create();
  detachPressedIcon->create();
  closeIcon->create();
  closeHoverIcon->create();
  closePressedIcon->create();
  autoFitYIcon->create();
  resetZoomIcon->create();
  splitChartIcon->create();
  infoIcon->create();
  xAxisIcon->create();
  dateAxisIcon->create();
  yAxisIcon->create();
  seriesIcon->create();
  zoomIcon->create();
  dragIcon->create();
  updateChartFonts();
  }


// Refresh chart fonts when the window moves to a monitor with another DPI
void ChartDemoWindow::applyTheme(FXTheme* theme){
  FXMainWindow::applyTheme(theme);
  FXbool dark=(FXREDVAL(theme->color(ROLE_WINDOW_BG))*299+FXGREENVAL(theme->color(ROLE_WINDOW_BG))*587+FXBLUEVAL(theme->color(ROLE_WINDOW_BG))*114)<128000;
  if(dark!=iconsDark) updateChartIcons(dark);
  updateChartFonts();
  updateChartColors(theme);
  }


void ChartDemoWindow::updateChartIcons(FXbool dark){
  FXSVGIcon* oldDetach=detachIcon;
  FXSVGIcon* oldClose=closeIcon;
  FXSVGIcon* oldAutoFitY=autoFitYIcon;
  FXSVGIcon* oldResetZoom=resetZoomIcon;
  FXSVGIcon* oldSplitChart=splitChartIcon;
  FXSVGIcon* oldInfo=infoIcon;
  FXSVGIcon* oldXAxis=xAxisIcon;
  FXSVGIcon* oldDateAxis=dateAxisIcon;
  FXSVGIcon* oldYAxis=yAxisIcon;
  FXSVGIcon* oldSeries=seriesIcon;
  FXSVGIcon* oldZoom=zoomIcon;
  FXSVGIcon* oldDrag=dragIcon;
  detachIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_detach:chart_detach),FXRGB(192,192,192),0,16,16);
  closeIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_close:chart_close),FXRGB(192,192,192),0,16,16);
  autoFitYIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_autofix_y_axis:chart_autofix_y_axis),FXRGB(192,192,192),0,20,20);
  resetZoomIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_reset_zoom:chart_reset_zoom),FXRGB(192,192,192),0,24,24);
  splitChartIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_split_chart:chart_split_chart),FXRGB(192,192,192),0,20,20);
  infoIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_info:chart_info),FXRGB(192,192,192),0,20,20);
  xAxisIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_x_axis_label:chart_x_axis_label),FXRGB(192,192,192),0,20,20);
  dateAxisIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_date_axis:chart_date_axis),FXRGB(192,192,192),0,20,20);
  yAxisIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_y_axis_label:chart_y_axis_label),FXRGB(192,192,192),0,20,20);
  seriesIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_data_series:chart_data_series),FXRGB(192,192,192),0,20,20);
  zoomIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_zoom:chart_zoom),FXRGB(192,192,192),0,20,20);
  dragIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_drag:chart_drag),FXRGB(192,192,192),0,20,20);
  detachIcon->create();
  closeIcon->create();
  autoFitYIcon->create();
  resetZoomIcon->create();
  splitChartIcon->create();
  infoIcon->create();
  xAxisIcon->create();
  dateAxisIcon->create();
  yAxisIcon->create();
  seriesIcon->create();
  zoomIcon->create();
  dragIcon->create();
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    ((ChartTabItem*)document->tabitem)->setDetachIcons(detachIcon,detachHoverIcon,detachPressedIcon);
    ((ChartTabItem*)document->tabitem)->setCloseIcons(closeIcon,closeHoverIcon,closePressedIcon);
    document->xtoggle->setIcon(xAxisIcon);
    document->xtoggle->setAltIcon(xAxisIcon);
    document->xmode->setIcon(dateAxisIcon);
    document->xmode->setAltIcon(dateAxisIcon);
    document->ytoggle->setIcon(yAxisIcon);
    document->ytoggle->setAltIcon(yAxisIcon);
    document->autofity->setIcon(autoFitYIcon);
    document->resetzoom->setIcon(resetZoomIcon);
    document->splitbutton->setIcon(splitChartIcon);
    document->infobutton->setIcon(infoIcon);
    document->seriesshow->setIcon(seriesIcon);
    document->seriesshow->setAltIcon(seriesIcon);
    document->zoombutton->setIcon(zoomIcon);
    document->zoombutton->setAltIcon(zoomIcon);
    document->dragbutton->setIcon(dragIcon);
    document->dragbutton->setAltIcon(dragIcon);
    }
  delete oldDetach;
  delete oldClose;
  delete oldAutoFitY;
  delete oldResetZoom;
  delete oldSplitChart;
  delete oldInfo;
  delete oldXAxis;
  delete oldDateAxis;
  delete oldYAxis;
  delete oldSeries;
  delete oldZoom;
  delete oldDrag;
  iconsDark=dark;
  }


void ChartDemoWindow::updateChartColors(FXTheme* theme){
  FXColor background=theme->color(ROLE_WINDOW_BG);
  FXColor surface=theme->color(ROLE_SURFACE);
  FXColor foreground=theme->color(ROLE_TEXT);
  FXColor majorgrid=contrastColor(surface,20);
  FXColor minorgrid=contrastColor(surface,10);
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    for(FXuval j=0; j<document->seriesrows.size(); j++){
      FXWindow* swatch=document->seriesrows[j]->getFirst();
      if(swatch) swatch->setBackColor(readableColor(seriesColors[j%(sizeof(seriesColors)/sizeof(seriesColors[0]))],background));
      }
    for(FXuval p=0; p<document->plots.size(); p++) applyPlotColors(document->plots[p],background,foreground,majorgrid,minorgrid);
    rebuild(document,true);
    }
  }


// Recreate application-owned fonts for this window's current display scale
void ChartDemoWindow::updateChartFonts(){
  FXint windowdpi=getWindowDPI();
  FXdouble scale=getDisplayScale();
  FXdouble pixelscale=getScale();
  FXFont* oldfont;
  if(windowdpi<=0) windowdpi=96;
  if(windowdpi==fontDPI && scale==fontScale && pixelscale==pixelScale) return;
  FXbool scalechanged=fontDPI>0 && (windowdpi!=fontDPI || pixelscale!=pixelScale);
  oldfont=verticalLabelFont;
  verticalLabelFont=makeChartFont(getApp(),verticalLabelFontDesc,oldfont->getAngle(),windowdpi,scale);
  numberFont=getApp()->getNormalFont(getWindowDPI());
  for(FXuval i=0; i<documents.size(); i++){
    if(documents[i]->detachWindow) continue;
    for(FXuval p=0; p<documents[i]->plots.size(); p++){
      FX2DPlot* plot=documents[i]->plots[p];
      plot->getAxis(FX2DChart::XLO)->setLabelFont(numberFont);
      plot->getAxis(FX2DChart::XHI)->setLabelFont(numberFont);
      plot->getAxis(FX2DChart::YLO)->setLabelFont(verticalLabelFont);
      plot->getAxis(FX2DChart::YHI)->setLabelFont(verticalLabelFont);
      plot->getAxis(FX2DChart::XLO)->setNumberFont(numberFont);
      plot->getAxis(FX2DChart::XHI)->setNumberFont(numberFont);
      plot->getAxis(FX2DChart::YLO)->setNumberFont(numberFont);
      plot->getAxis(FX2DChart::YHI)->setNumberFont(numberFont);
      }
    scaleDocumentWidgets(documents[i],this);
    if(documents[i]->splitter) documents[i]->splitter->setBarSize(this->scale(4));
    if(scalechanged && documents[i]->series->shown()){
      documents[i]->splitter->setSplit(1,this->scale(documents[i]->serieswidth));
      documents[i]->splitter->recalc();
      documents[i]->splitter->layout();
      }
    }
  releaseChartFont(oldfont);
  fontDPI=windowdpi;
  fontScale=scale;
  pixelScale=pixelscale;
  }


void ChartDemoWindow::scaleDocumentWidgets(ChartDocument* document,FXWindow* view){
  if(document->splitter) document->splitter->setBarSize(view->scale(4));
  updatePlotSizing(document,view->scale(280));
  if(document->plotStack){
    document->plotStack->setVSpacing(view->scale(4));
    document->plotStack->recalc();
    document->plotStack->layout();
    document->plotScroll->recalc();
    document->plotScroll->layout();
    }
  for(FXuval p=0; p<document->plots.size(); p++){
    FX2DPlot* plot=document->plots[p];
    plot->setMarginLeft(view->scale(48));
    plot->setMarginRight(view->scale(12));
    plot->setMarginTop(view->scale(12));
    plot->setMarginBottom(view->scale(12));
    plot->getAxis(FX2DChart::YLO)->setLabelOffset(view->scale(40));
    plot->getAxis(FX2DChart::YHI)->setLabelOffset(view->scale(40));
    }
  alignPlotAreas(document);
  document->xcolumn->setWidth(view->scale(280));
  document->series->setPadLeft(view->scale(5));
  document->series->setPadRight(view->scale(5));
  document->series->setPadTop(view->scale(5));
  document->series->setPadBottom(view->scale(5));
  for(FXuval i=0; i<document->seriesrows.size(); i++){
    FXWindow* swatch=document->seriesrows[i]->getFirst();
    if(swatch){
      swatch->setWidth(view->scale(12));
      swatch->setHeight(view->scale(12));
      }
    }
  }


void ChartDemoWindow::updateDetachedChartFonts(ChartDocument* document,FXTopWindow* view){
  FXint windowdpi=view->getWindowDPI();
  FXdouble scale=view->getDisplayScale();
  FXdouble pixelscale=view->getScale();
  FXFont* oldfont;
  if(windowdpi<=0) windowdpi=96;
  if(windowdpi==document->detachedFontDPI && scale==document->detachedFontScale && pixelscale==document->detachedPixelScale) return;
  oldfont=document->detachedVerticalFont;
  document->detachedVerticalFont=makeChartFont(getApp(),verticalLabelFontDesc,90*64,windowdpi,scale);
  document->detachedNumberFont=getApp()->getNormalFont(windowdpi);
  for(FXuval p=0; p<document->plots.size(); p++){
    FX2DPlot* plot=document->plots[p];
    plot->getAxis(FX2DChart::XLO)->setLabelFont(document->detachedNumberFont);
    plot->getAxis(FX2DChart::XHI)->setLabelFont(document->detachedNumberFont);
    plot->getAxis(FX2DChart::YLO)->setLabelFont(document->detachedVerticalFont);
    plot->getAxis(FX2DChart::YHI)->setLabelFont(document->detachedVerticalFont);
    plot->getAxis(FX2DChart::XLO)->setNumberFont(document->detachedNumberFont);
    plot->getAxis(FX2DChart::XHI)->setNumberFont(document->detachedNumberFont);
    plot->getAxis(FX2DChart::YLO)->setNumberFont(document->detachedNumberFont);
    plot->getAxis(FX2DChart::YHI)->setNumberFont(document->detachedNumberFont);
    }
  scaleDocumentWidgets(document,view);
  if(document->series->shown()) document->splitter->setSplit(1,view->scale(document->serieswidth));
  document->splitter->recalc();
  document->splitter->layout();
  releaseChartFont(oldfont);
  document->detachedFontDPI=windowdpi;
  document->detachedFontScale=scale;
  document->detachedPixelScale=pixelscale;
  }


long ChartDemoWindow::onCmdOpen(FXObject*,FXSelector,void*){
  FXString directory=FXSystem::getCurrentDirectory();
  const FXchar* lastdirectory=getApp()->reg().readStringEntry("SETTINGS","openDirectory");
  if(lastdirectory && *lastdirectory) directory=lastdirectory;
  FXString* filenames=FXFileDialog::getOpenFilenames(this,"Open data files",directory,"Data Files (*.csv,*.tsv,*.txt,*.ods,*.xlsx)\nCSV Files (*.csv,*.tsv,*.txt)\nSpreadsheets (*.ods,*.xlsx)\nOpenDocument Spreadsheets (*.ods)\nExcel Workbooks (*.xlsx)\nAll Files (*)");
  if(!filenames) return 1;
  if(!filenames[0].empty()){
    directory=FXPath::directory(filenames[0]);
    getApp()->reg().writeStringEntry("SETTINGS","openDirectory",directory.text());
    getApp()->reg().write();
    }
  for(FXint i=0; !filenames[i].empty(); i++) openFile(filenames[i]);
  delete [] filenames;
  return 1;
  }


long ChartDemoWindow::onCmdQuit(FXObject*,FXSelector,void*){
  getApp()->exit(0);
  return 1;
  }


long ChartDemoWindow::onTheme(FXObject*,FXSelector sel,void*){
  FXTheme theme=*getApp()->getTheme();
  FXString name;
  switch(FXSELID(sel)){
    case ID_THEME_DARK:
      theme.setDark();
      themePreset=THEME_PRESET_DARK;
      name="dark";
      break;
    case ID_THEME_BREEZE:
      theme.setBreezeLight();
      themePreset=THEME_PRESET_BREEZE;
      name="breeze";
      break;
    case ID_THEME_BREEZE_DARK:
      theme.setBreezeDark();
      themePreset=THEME_PRESET_BREEZE_DARK;
      name="breeze-dark";
      break;
    case ID_THEME_BREEZE_DARK_LAYAN:
      theme.setBreezeDarkLayan();
      themePreset=THEME_PRESET_BREEZE_DARK_LAYAN;
      name="breeze-dark-layan";
      break;
    case ID_THEME_BONAFIDES_DARK:
      theme.setBonaFidesDark();
      themePreset=THEME_PRESET_BONAFIDES_DARK;
      name="bonafides-dark";
      break;
    default:
      theme.setClassic();
      themePreset=THEME_PRESET_CLASSIC;
      name="classic";
      break;
    }
  classicTheme->setCheck(themePreset==THEME_PRESET_CLASSIC);
  darkTheme->setCheck(themePreset==THEME_PRESET_DARK);
  breezeTheme->setCheck(themePreset==THEME_PRESET_BREEZE);
  breezeDarkTheme->setCheck(themePreset==THEME_PRESET_BREEZE_DARK);
  breezeDarkLayanTheme->setCheck(themePreset==THEME_PRESET_BREEZE_DARK_LAYAN);
  bonaFidesDarkTheme->setCheck(themePreset==THEME_PRESET_BONAFIDES_DARK);
  getApp()->reg().writeStringEntry("SETTINGS","theme",name.text());
  getApp()->setTheme(theme);
  return 1;
  }


void ChartDemoWindow::openFile(const FXString& filename){
  for(FXuval i=0; i<documents.size(); i++){
    if(documents[i]->filename==filename){
      tabs->setCurrent((FXint)i+1);
      return;
      }
    }
  for(FXuval i=0; i<loaders.size(); i++) if(loaders[i]->filename==filename) return;
  for(FXuval i=0; i<pendingFiles.size(); i++) if(pendingFiles[i]==filename) return;
  pendingFiles.push_back(filename);
  if(loaders.empty() && pendingFiles.size()==1){
    loadingBar->setProgress(0);
    loadingBar->show();
    statusbar->recalc();
    }
  startNextLoad();
  if(!loaders.empty()){
    FXSelector poll=FXSEL(SEL_TIMEOUT,ID_LOAD_POLL);
    if(!getApp()->hasTimeout(this,poll)) getApp()->addTimeout(this,poll,100000000);
    }
  else if(pendingFiles.empty()){
    loadingBar->hide();
    statusbar->getStatusLine()->setText("");
    statusbar->getStatusLine()->setNormalText("Ready");
    statusbar->recalc();
    }
  }


long ChartDemoWindow::onTabDNDEnter(FXObject* sender,FXSelector,void* ptr){
  FXWindow* dropwindow=(FXWindow*)sender;
  FXEvent* event=(FXEvent*)ptr;
  if(dropwindow->offeredDNDType(FROM_DRAGNDROP,FXWindow::urilistType)){
    event->target=FXWindow::urilistType;
    dropwindow->acceptDrop(DRAG_COPY);
    FXTRACE(TOPIC_DND,"chart tab DND enter accepted by %s\n",dropwindow->getClassName());
    return 1;
    }
  FXTRACE(TOPIC_DND,"chart tab DND enter rejected: URI list not offered\n");
  return 0;
  }


long ChartDemoWindow::onTabDNDMotion(FXObject* sender,FXSelector,void* ptr){
  FXWindow* dropwindow=(FXWindow*)sender;
  if(dropwindow->offeredDNDType(FROM_DRAGNDROP,FXWindow::urilistType)){
    ((FXEvent*)ptr)->target=FXWindow::urilistType;
    dropwindow->acceptDrop(DRAG_COPY);
    FXTRACE(TOPIC_DND,"chart tab DND motion accepted by %s\n",dropwindow->getClassName());
    return 1;
    }
  FXTRACE(TOPIC_DND,"chart tab DND motion rejected: URI list not offered\n");
  return 0;
  }


long ChartDemoWindow::onTabDNDDrop(FXObject* sender,FXSelector,void*){
  FXWindow* dropwindow=(FXWindow*)sender;
  FXString urilist;
  if(dropwindow->getDNDData(FROM_DRAGNDROP,FXWindow::urilistType,urilist)){
    FXTRACE(TOPIC_DND,"chart tab DND data: %s\n",urilist.text());
    FXint pos=0;
    while(pos<urilist.length()){
      FXint end=urilist.find('\n',pos);
      if(end<0) end=urilist.length();
      FXString uri=urilist.mid(pos,end-pos);
      if(!uri.empty() && uri[uri.length()-1]=='\r') uri.trunc(uri.length()-1);
      if(!uri.empty() && uri[0]!='#'){
        FXString filename=FXURL::fileFromURL(uri);
        FXTRACE(TOPIC_DND,"chart tab DND URI %s decoded to %s\n",uri.text(),filename.text());
        if(!filename.empty()) openFile(filename);
        }
      pos=end+1;
      }
    return 1;
    }
  FXTRACE(TOPIC_DND,"chart tab DND drop failed to retrieve URI-list data\n");
  return 0;
  }


void ChartDemoWindow::startNextLoad(){
  FXint maxloaders=FXMAX(2,FXMIN(4,FXThread::processors()));
  while((FXint)loaders.size()<maxloaders && !pendingFiles.empty()){
    FXString filename=pendingFiles[0];
    pendingFiles.erase(pendingFiles.begin());
    CSVLoadTask* task=new CSVLoadTask(filename);
    if(!task->start()){
      delete task;
      FXMessageBox::error(this,MBOX_OK,"Import Failed","Could not start the CSV loading thread.");
      continue;
      }
    loaders.push_back(task);
    }
  FXint total=(FXint)(loaders.size()+pendingFiles.size());
  if(total>0) statusbar->getStatusLine()->setText(FXString::value("Importing %d file%s...",total,total==1?"":"s"));
  }


long ChartDemoWindow::onLoadPoll(FXObject*,FXSelector,void*){
  for(FXuval i=0; i<loaders.size();){
    CSVLoadTask* task=loaders[i];
    if(task->running()){
      i++;
      continue;
      }
    task->join();
    loaders.erase(loaders.begin()+i);
    if(task->success){
      addLoadedFile(task->filename,task->table);
      }
    else{
      FXMessageBox::error(this,MBOX_OK,"Import Failed","%s",task->error.text());
      }
    delete task;
    }
  startNextLoad();
  if(!loaders.empty() || !pendingFiles.empty()){
    FXuint progress=0;
    for(FXuval i=0; i<loaders.size(); i++) progress+=loaders[i]->getProgress();
    if(!loaders.empty()) loadingBar->setProgress(progress/(FXuint)loaders.size());
    getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_LOAD_POLL),100000000);
    }
  else{
    loadingBar->hide();
    statusbar->getStatusLine()->setText("");
    statusbar->getStatusLine()->setNormalText("Ready");
    statusbar->recalc();
    }
  return 1;
  }


void ChartDemoWindow::addLoadedFile(const FXString& filename,CSVTable& table){
  ChartDocument* document=new ChartDocument;
  document->filename=filename;
  document->table.columns.swap(table.columns);
  document->table.rows=table.rows;
  document->table.encoding=table.encoding;
  document->table.delimiter=table.delimiter;
  document->tabitem=nullptr;
  document->page=nullptr;
  document->placeholder=nullptr;
  document->detachWindow=nullptr;
  document->detachHost=nullptr;
  document->detachedVerticalFont=nullptr;
  document->detachedNumberFont=nullptr;
  document->detachedFontDPI=0;
  document->detachedFontScale=0.0;
  document->detachedPixelScale=0.0;
  document->plot=nullptr;
  document->plotCount=1;
  document->plots.clear();
  document->plotScroll=nullptr;
  document->plotStack=nullptr;
  document->xscroll=nullptr;
  document->info=nullptr;
  document->series=nullptr;
  document->seriesfilter=nullptr;
  document->serieslist=nullptr;
  document->splitter=nullptr;
  document->splitbutton=nullptr;
  document->infobutton=nullptr;
  document->infodialog=nullptr;
  document->infodirty=false;
  document->seriesshow=nullptr;
  document->seriesclose=nullptr;
  document->serieswidth=205;
  document->xdates=false;
  document->xmode=nullptr;
  document->seriesshown=true;
  document->filtertext="";
  document->selectedx=-1;
  for(FXint column=0; column<(FXint)document->table.columns.size(); column++){
    if(document->table.columns[column].numeric){
      document->xcolumns.push_back(column);
      document->seriesKeys.push_back(chartColumnKey(document->table,column));
      document->visible.push_back(true);
      document->seriesPlot.push_back(0);
      document->seriesRight.push_back(false);
      }
    }
  if(document->xcolumns.empty()){
    FXMessageBox::error(this,MBOX_OK,"Import Failed","No plottable columns were found.");
    delete document;
    return;
    }
  for(FXuval i=0; i<document->xcolumns.size(); i++){
    FXint column=document->xcolumns[i];
    if(document->table.columns[column].timestamp){
      document->selectedx=column;
      break;
      }
    }
  if(document->selectedx<0) document->selectedx=document->xcolumns[0];
  document->settingsSection=chartSchemaKey(document->seriesKeys);
  loadDocumentSettings(document);

  FXString tabtitle=displayFileName(filename);
  document->tabitem=new ChartTabItem(tabs,tabtitle,detachIcon,detachHoverIcon,detachPressedIcon,closeIcon,closeHoverIcon,closePressedIcon,this,ID_DETACH,ID_CLOSE_TAB);
  document->tabitem->dropEnable();
  FXVerticalFrame* page=new FXVerticalFrame(tabs,LAYOUT_FILL_X|LAYOUT_FILL_Y|FRAME_THICK|FRAME_RAISED,0,0,0,0,4,4,4,4);
  document->page=page;
  FXDockSite* docksite=new FXDockSite(page,LAYOUT_SIDE_TOP|LAYOUT_FILL_X);
  FXToolBarShell* axisshell=new FXToolBarShell(this,FRAME_RAISED);
  FXToolBar* axistoolbar=new FXToolBar(docksite,axisshell,LAYOUT_DOCK_NEXT|LAYOUT_SIDE_TOP|LAYOUT_FILL_X|FRAME_RAISED);
  new FXToolBarGrip(axistoolbar,axistoolbar,FXToolBar::ID_TOOLBARGRIP,TOOLBARGRIP_DOUBLE);
  new FXLabel(axistoolbar,"X axis:",nullptr,JUSTIFY_LEFT|LAYOUT_CENTER_Y);
  document->xcolumn=new FXComboBox(axistoolbar,32,this,ID_XCOLUMN,COMBOBOX_STATIC|FRAME_SUNKEN|FRAME_THICK|LAYOUT_CENTER_Y|LAYOUT_FIX_WIDTH,0,0,280);
  for(FXuval i=0; i<document->xcolumns.size(); i++) document->xcolumn->appendItem(document->table.columns[document->xcolumns[i]].name);
  for(FXuval i=0; i<document->xcolumns.size(); i++) if(document->xcolumns[i]==document->selectedx) document->xcolumn->setCurrentItem((FXint)i);
  document->xcolumn->setNumVisible(FXMIN((FXint)document->xcolumns.size(),8));

  FXToolBarShell* charttoolshell=new FXToolBarShell(this,FRAME_RAISED);
  FXToolBar* charttoolbar=new FXToolBar(docksite,charttoolshell,LAYOUT_DOCK_NEXT|LAYOUT_SIDE_TOP|LAYOUT_FILL_X|FRAME_RAISED);
  new FXToolBarGrip(charttoolbar,charttoolbar,FXToolBar::ID_TOOLBARGRIP,TOOLBARGRIP_DOUBLE);
  document->xtoggle=new FXToggleButton(charttoolbar,"","",xAxisIcon,xAxisIcon,this,ID_X_DESCRIPTION,TOGGLEBUTTON_TOOLBAR|TOGGLEBUTTON_KEEPSTATE|FRAME_RAISED|LAYOUT_CENTER_Y);
  document->xtoggle->setTipText("X Description");
  document->xtoggle->setAltTipText("X Description");
  document->xmode=new FXToggleButton(charttoolbar,"","",dateAxisIcon,dateAxisIcon,this,ID_X_AXIS_MODE,TOGGLEBUTTON_TOOLBAR|TOGGLEBUTTON_KEEPSTATE|FRAME_RAISED|LAYOUT_CENTER_Y);
  document->xmode->setTipText("Switch X axis between time since start and dates");
  document->xmode->setAltTipText("Switch X axis between time since start and dates");
  document->ytoggle=new FXToggleButton(charttoolbar,"","",yAxisIcon,yAxisIcon,this,ID_Y_DESCRIPTION,TOGGLEBUTTON_TOOLBAR|TOGGLEBUTTON_KEEPSTATE|FRAME_RAISED|LAYOUT_CENTER_Y);
  document->ytoggle->setTipText("Y Description");
  document->ytoggle->setAltTipText("Y Description");
  document->xtoggle->setState(true);
  document->ytoggle->setState(true);
  document->autofity=new FXButton(charttoolbar,"",autoFitYIcon,this,ID_AUTOFIT_Y,BUTTON_TOOLBAR|FRAME_RAISED|LAYOUT_CENTER_Y);
  document->autofity->setTipText("Auto-fit Y axis; preserve X view");
  document->resetzoom=new FXButton(charttoolbar,"",resetZoomIcon,this,ID_RESET_ZOOM,BUTTON_TOOLBAR|FRAME_RAISED|LAYOUT_CENTER_Y);
  document->resetzoom->setTipText("Reset zoom");
  document->resetzoom->disable();
  document->splitbutton=new FXButton(charttoolbar,"",splitChartIcon,this,ID_SPLIT_CHART,BUTTON_TOOLBAR|FRAME_RAISED|LAYOUT_CENTER_Y);
  document->splitbutton->setTipText("Assign series to subplots");
  if(document->xcolumns.size()<3) document->splitbutton->disable();
  document->infobutton=new FXButton(charttoolbar,"",infoIcon,this,ID_INFO,BUTTON_TOOLBAR|FRAME_RAISED|LAYOUT_CENTER_Y);
  document->infobutton->setTipText("Show minimum, maximum and mean of the visible data");
  document->seriesshow=new FXToggleButton(charttoolbar,"","",seriesIcon,seriesIcon,this,ID_SERIES_PANEL,TOGGLEBUTTON_TOOLBAR|TOGGLEBUTTON_KEEPSTATE|FRAME_RAISED|LAYOUT_CENTER_Y|LAYOUT_SIDE_RIGHT);
  document->seriesshow->setTipText("Show/hide the series panel");
  document->zoombutton=new FXToggleButton(charttoolbar,"","",zoomIcon,zoomIcon,this,ID_PLOT_TOOL,TOGGLEBUTTON_TOOLBAR|TOGGLEBUTTON_KEEPSTATE|FRAME_RAISED|LAYOUT_CENTER_Y|LAYOUT_SIDE_RIGHT);
  document->zoombutton->setTipText("Zoom to a rectangular plot selection");
  document->dragbutton=new FXToggleButton(charttoolbar,"","",dragIcon,dragIcon,this,ID_PLOT_TOOL,TOGGLEBUTTON_TOOLBAR|TOGGLEBUTTON_KEEPSTATE|FRAME_RAISED|LAYOUT_CENTER_Y|LAYOUT_SIDE_RIGHT);
  document->dragbutton->setTipText("Drag to pan the plot");
  document->zoombutton->setState(true);
  FXHorizontalFrame* controls=new FXHorizontalFrame(page,LAYOUT_FILL_X|LAYOUT_SIDE_TOP,0,0,0,0,4,4,4,4,6,0);
  document->info=new FXLabel(controls,"",nullptr,JUSTIFY_LEFT|LAYOUT_CENTER_Y|LAYOUT_FILL_X);

  FXSplitter* content=new FXSplitter(page,this,ID_SPLITTER_CHANGED,LAYOUT_FILL_X|LAYOUT_FILL_Y|LAYOUT_SIDE_TOP|SPLITTER_REVERSED|SPLITTER_TRACKING);
  content->setBarSize(scale(4));
  document->splitter=content;
  FXVerticalFrame* chartarea=new FXVerticalFrame(content,LAYOUT_FILL_X|LAYOUT_FILL_Y|FRAME_SUNKEN|FRAME_THICK,0,0,0,0,0,0,0,0,0,0);
  FXVerticalFrame* chartcolumn=new FXVerticalFrame(chartarea,LAYOUT_FILL_X|LAYOUT_FILL_Y,0,0,0,0,0,0,0,0,0,0);
  document->plotScroll=new FXScrollWindow(chartcolumn,LAYOUT_SIDE_TOP|LAYOUT_FILL_X|LAYOUT_FILL_Y|HSCROLLING_OFF);
  document->plotStack=new FXVerticalFrame(document->plotScroll,LAYOUT_FILL_X|LAYOUT_TOP|FRAME_NONE,0,0,0,0,0,0,0,0,0,scale(4));
  document->plot=createChartPlot(document->plotStack,this,ID_PLOT_CHANGED,verticalLabelFont,numberFont,scale(280));
  document->plots.push_back(document->plot);
  FXint plotcount=document->plotCount;
  for(FXuval i=0; i<document->seriesPlot.size(); i++) plotcount=FXMAX(plotcount,document->seriesPlot[i]+1);
  ensurePlotCount(document,plotcount,verticalLabelFont,numberFont,scale(280));
  document->xscroll=new FXScrollBar(chartcolumn,this,ID_XSCROLL,SCROLLBAR_HORIZONTAL|LAYOUT_FILL_X|LAYOUT_SIDE_BOTTOM);
  document->xscroll->setLine(1000);
  FXSettings& settings=getApp()->reg();
  FXbool xdescription=FXString(settings.readStringEntry(document->settingsSection.text(),"xdescription","1"))!="0";
  FXbool ydescription=FXString(settings.readStringEntry(document->settingsSection.text(),"ydescription","1"))!="0";
  document->xtoggle->setState(xdescription);
  document->ytoggle->setState(ydescription);
  document->filtertext=settings.readStringEntry(document->settingsSection.text(),"seriesfilter","");
  document->seriesshown=FXString(settings.readStringEntry(document->settingsSection.text(),"seriesshown","1"))!="0";
  updateSplitChartLayout(document);
  FXTheme* currentTheme=getApp()->getTheme();
  FXColor chartbackground=currentTheme->color(ROLE_WINDOW_BG);
  FXColor chartforeground=currentTheme->color(ROLE_TEXT);
  FXColor chartsurface=currentTheme->color(ROLE_SURFACE);
  for(FXuval p=0; p<document->plots.size(); p++) applyPlotColors(document->plots[p],chartbackground,chartforeground,contrastColor(chartsurface,20),contrastColor(chartsurface,10));
  document->series=new FXVerticalFrame(content,LAYOUT_FIX_WIDTH|LAYOUT_FILL_Y|LAYOUT_FILL_X|FRAME_SUNKEN|FRAME_THICK,0,0,205,0,5,5,5,5,1,1);
  FXHorizontalFrame* seriesheader=new FXHorizontalFrame(document->series,LAYOUT_FILL_X|LAYOUT_SIDE_TOP,0,0,0,0,2,2,2,2,0,0);
  new FXLabel(seriesheader,"Series",nullptr,JUSTIFY_LEFT|LAYOUT_CENTER_Y|LAYOUT_FILL_X);
  document->seriesclose=new FXButton(seriesheader,"x",nullptr,this,ID_SERIES_PANEL,BUTTON_TOOLBAR|FRAME_RAISED|LAYOUT_CENTER_Y);
  FXHorizontalFrame* filterframe=new FXHorizontalFrame(document->series,LAYOUT_FILL_X|LAYOUT_SIDE_TOP,0,0,0,0,2,2,2,2,0,0);
  document->seriesfilter=new FXTextField(filterframe,18,this,ID_SERIES_FILTER,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X);
  document->seriesfilter->setText(document->filtertext);
  document->seriesfilter->setHelpText("Filter series by name");
  FXHorizontalFrame* seriesbuttons=new FXHorizontalFrame(document->series,LAYOUT_FILL_X|LAYOUT_SIDE_TOP,0,0,0,0,0,0,0,0,3,0);
  document->selectAll=new FXButton(seriesbuttons,"Select All\tSelect all series",nullptr,this,ID_SERIES_ALL,FRAME_RAISED|LAYOUT_FILL_X);
  document->selectNone=new FXButton(seriesbuttons,"Select None\tSelect no series",nullptr,this,ID_SERIES_NONE,FRAME_RAISED|LAYOUT_FILL_X);
  FXComposite* listparent=document->series;
  if(document->xcolumns.size()>8) listparent=new FXScrollWindow(document->series,LAYOUT_FILL_X|LAYOUT_FILL_Y|VSCROLLING_ON);
  document->serieslist=new FXVerticalFrame(listparent,LAYOUT_FILL_X|LAYOUT_FILL_Y|LAYOUT_TOP|FRAME_NONE,0,0,0,0,2,2,2,2,0,0);
  for(FXuval i=0; i<document->xcolumns.size(); i++){
    FXint col=document->xcolumns[i];
    FXHorizontalFrame* row=new FXHorizontalFrame(document->serieslist,LAYOUT_FILL_X|LAYOUT_SIDE_TOP,0,0,0,0,2,1,2,1,4,0);
    FXFrame* swatch=new FXFrame(row,FRAME_SUNKEN|LAYOUT_FIX_WIDTH|LAYOUT_FIX_HEIGHT|LAYOUT_CENTER_Y,0,0,12,12);
    swatch->setBackColor(readableColor(seriesColors[i%(sizeof(seriesColors)/sizeof(seriesColors[0]))],getApp()->getTheme()->color(ROLE_WINDOW_BG)));
    FXCheckButton* check=new FXCheckButton(row,document->table.columns[col].name,this,ID_SERIES,JUSTIFY_LEFT|ICON_BEFORE_TEXT|LAYOUT_CENTER_Y|LAYOUT_FILL_X);
    check->setCheck(true);
    if(col==document->selectedx) check->disable();
    document->checks.push_back(check);
    document->seriesrows.push_back(row);
    }
  scaleDocumentWidgets(document,this);
  documents.push_back(document);
  rebuild(document);
  document->tabitem->create();
  page->create();
  tabs->setCurrent((FXint)documents.size());
  document->plotStack->layout();
  document->plotScroll->layout();
  alignPlotAreas(document);
  if(getApp()->reg().existingEntry(document->settingsSection.text(),"split")){
    FXint split=getApp()->reg().readIntEntry(document->settingsSection.text(),"split",205);
    if(split>0) document->serieswidth=FXCLAMP(180,split,400);
    }
  if(!document->seriesshown) document->series->hide();
  else content->setSplit(1,scale(document->serieswidth));
  document->seriesshow->setState(document->series->shown());
  applySeriesFilter(document);
  if(FXString(settings.readStringEntry(document->settingsSection.text(),"zoomed","0"))=="1" && settings.existingEntry(document->settingsSection.text(),"xminimum")){
    for(FXuval p=0; p<document->plots.size(); p++){
      FXString prefix=FXString::value("plot-%d-",(FXint)p);
      FXString zoomkey=prefix+"zoomed";
      FXString zoomdefault=p==0?"1":(p==1?settings.readStringEntry(document->settingsSection.text(),"lowerzoomed","0"):"0");
      if(FXString(settings.readStringEntry(document->settingsSection.text(),zoomkey.text(),zoomdefault.text()))!="1") continue;
      FXString ymin=prefix+"yminimum";
      FXString ymax=prefix+"ymaximum";
      const FXchar* oldymin=p==1?"loweryminimum":"yminimum";
      const FXchar* oldymax=p==1?"lowerymaximum":"ymaximum";
      document->plots[p]->setViewRange(settings.readRealEntry(document->settingsSection.text(),"xminimum"),settings.readRealEntry(document->settingsSection.text(),"xmaximum"),settings.readRealEntry(document->settingsSection.text(),ymin.text(),settings.readRealEntry(document->settingsSection.text(),oldymin)),settings.readRealEntry(document->settingsSection.text(),ymax.text(),settings.readRealEntry(document->settingsSection.text(),oldymax)));
      }
    document->resetzoom->enable();
    }
  saveDocumentSettings(document);
  }


void ChartDemoWindow::loadDocumentSettings(ChartDocument* document){
  FXSettings& settings=getApp()->reg();
  FXString xkey=settings.readStringEntry(document->settingsSection.text(),"xaxis","");
  if(!xkey.empty()){
    for(FXuval i=0; i<document->xcolumns.size(); i++){
      if(document->seriesKeys[i]==xkey){
        document->selectedx=document->xcolumns[i];
        break;
        }
      }
    }
  document->xdates=FXString(settings.readStringEntry(document->settingsSection.text(),"xaxisdates","0"))!="0";
  for(FXuval i=0; i<document->seriesKeys.size(); i++){
    FXString entry="series-"+chartHash(document->seriesKeys[i]);
    document->visible[i]=FXString(settings.readStringEntry(document->settingsSection.text(),entry,"1")).toInt()!=0;
    entry="plot-"+chartHash(document->seriesKeys[i]);
    FXString legacy="lower-"+chartHash(document->seriesKeys[i]);
    FXint defaultplot=FXString(settings.readStringEntry(document->settingsSection.text(),legacy.text(),"0")).toInt()!=0?1:0;
    document->seriesPlot[i]=FXString(settings.readStringEntry(document->settingsSection.text(),entry.text(),FXString::value("%d",defaultplot).text())).toInt();
    }
  document->plotCount=FXMAX(1,settings.readIntEntry(document->settingsSection.text(),"plotcount",1));
  for(FXuval i=0; i<document->seriesPlot.size(); i++) document->plotCount=FXMAX(document->plotCount,document->seriesPlot[i]+1);
  for(FXuval i=0; i<document->seriesKeys.size(); i++){
    FXString entry="right-"+chartHash(document->seriesKeys[i]);
    document->seriesRight[i]=FXString(settings.readStringEntry(document->settingsSection.text(),entry,"0")).toInt()!=0;
    }
  document->charts.assign(document->plotCount,ChartLayoutInfo());
  for(FXint p=0; p<document->plotCount; p++){
    FXString prefix=FXString::value("chart-%d-",p);
    document->charts[p].leftTitle=settings.readStringEntry(document->settingsSection.text(),(prefix+"lefttitle").text(),"");
    document->charts[p].rightTitle=settings.readStringEntry(document->settingsSection.text(),(prefix+"righttitle").text(),"");
    document->charts[p].yFromZero=FXString(settings.readStringEntry(document->settingsSection.text(),(prefix+"yfromzero").text(),"0")).toInt()!=0;
    }
  }


void ChartDemoWindow::saveDocumentSettings(ChartDocument* document){
  FXSettings& settings=getApp()->reg();
  settings.writeStringEntry(document->settingsSection.text(),"xaxis",chartColumnKey(document->table,document->selectedx).text());
  for(FXuval i=0; i<document->seriesKeys.size(); i++){
    FXString entry="series-"+chartHash(document->seriesKeys[i]);
    settings.writeStringEntry(document->settingsSection.text(),entry,document->visible[i]?"1":"0");
    entry="plot-"+chartHash(document->seriesKeys[i]);
    settings.writeIntEntry(document->settingsSection.text(),entry,document->seriesPlot[i]);
    entry="right-"+chartHash(document->seriesKeys[i]);
    settings.writeStringEntry(document->settingsSection.text(),entry,document->seriesRight[i]?"1":"0");
    }
  settings.writeIntEntry(document->settingsSection.text(),"plotcount",document->plotCount);
  for(FXuval p=0; p<document->charts.size(); p++){
    FXString prefix=FXString::value("chart-%d-",(FXint)p);
    settings.writeStringEntry(document->settingsSection.text(),(prefix+"lefttitle").text(),document->charts[p].leftTitle.text());
    settings.writeStringEntry(document->settingsSection.text(),(prefix+"righttitle").text(),document->charts[p].rightTitle.text());
    settings.writeStringEntry(document->settingsSection.text(),(prefix+"yfromzero").text(),document->charts[p].yFromZero?"1":"0");
    }
  settings.writeStringEntry(document->settingsSection.text(),"xaxisdates",document->xdates?"1":"0");
  settings.writeStringEntry(document->settingsSection.text(),"xdescription",document->xtoggle && document->xtoggle->getState()?"1":"0");
  settings.writeStringEntry(document->settingsSection.text(),"ydescription",document->ytoggle && document->ytoggle->getState()?"1":"0");
  settings.writeStringEntry(document->settingsSection.text(),"seriesfilter",document->seriesfilter?document->seriesfilter->getText().text():document->filtertext.text());
  settings.writeStringEntry(document->settingsSection.text(),"seriesshown",document->series && document->series->shown()?"1":"0");
  if(document->plot){
    FX2DPlot* reference=document->plot;
    for(FXuval p=0; p<document->plots.size(); p++) if(document->plots[p]->numCurves()>0){ reference=document->plots[p]; break; }
    FXAxis* xaxis=reference->getAxis(FX2DChart::XLO);
    FXAxis* yaxis=document->plot->getAxis(FX2DChart::YLO);
    FXbool zoomed=false;
    for(FXuval p=0; p<document->plots.size(); p++){
      FX2DPlot* plot=document->plots[p];
      FXString prefix=FXString::value("plot-%d-",(FXint)p);
      FXString zoomkey=prefix+"zoomed";
      FXString ymin=prefix+"yminimum";
      FXString ymax=prefix+"ymaximum";
      settings.writeStringEntry(document->settingsSection.text(),zoomkey.text(),plot->isZoomed()?"1":"0");
      settings.writeRealEntry(document->settingsSection.text(),ymin.text(),plot->getAxis(FX2DChart::YLO)->getAxisRangeMin());
      settings.writeRealEntry(document->settingsSection.text(),ymax.text(),plot->getAxis(FX2DChart::YLO)->getAxisRangeMax());
      if(plot->isZoomed()) zoomed=true;
      }
    settings.writeStringEntry(document->settingsSection.text(),"zoomed",zoomed?"1":"0");
    settings.writeRealEntry(document->settingsSection.text(),"xminimum",xaxis->getAxisRangeMin());
    settings.writeRealEntry(document->settingsSection.text(),"xmaximum",xaxis->getAxisRangeMax());
    settings.writeRealEntry(document->settingsSection.text(),"yminimum",yaxis->getAxisRangeMin());
    settings.writeRealEntry(document->settingsSection.text(),"ymaximum",yaxis->getAxisRangeMax());
    }
  if(document->splitter && document->series && document->series->shown()){
    FXint width=document->splitter->getSplit(1);
    FXdouble viewscale=document->detachWindow?document->detachWindow->getScale():getScale();
    if(width>0) document->serieswidth=(FXint)(width/viewscale+0.5);
    }
  settings.writeIntEntry(document->settingsSection.text(),"split",document->serieswidth);
  }


void ChartDemoWindow::applySeriesFilter(ChartDocument* document){
  FXString filter=document->seriesfilter?document->seriesfilter->getText():document->filtertext;
  filter.lower();
  document->filtertext=document->seriesfilter?document->seriesfilter->getText():document->filtertext;
  for(FXuval i=0; i<document->seriesrows.size(); i++){
    FXint column=document->xcolumns[i];
    FXString name=document->table.columns[column].name;
    name.lower();
    if(filter.empty() || name.find(filter)>=0) document->seriesrows[i]->show();
    else document->seriesrows[i]->hide();
    }
  if(document->serieslist){
    document->serieslist->recalc();
    document->serieslist->layout();
    document->serieslist->getParent()->recalc();
    document->serieslist->getParent()->layout();
    }
  }


void ChartDemoWindow::rebuild(ChartDocument* document,FXbool keepView){
  FXint xcol=document->selectedx;
  FXint xindex=-1;
  std::vector<FXbool> zoomed(document->plots.size(),false);
  std::vector<FXdouble> xmin(document->plots.size()),xmax(document->plots.size()),ymin(document->plots.size()),ymax(document->plots.size());
  for(FXuval p=0; p<document->plots.size(); p++){
    FX2DPlot* plot=document->plots[p];
    zoomed[p]=keepView && plot->isZoomed();
    xmin[p]=plot->getAxis(FX2DChart::XLO)->getAxisRangeMin();
    xmax[p]=plot->getAxis(FX2DChart::XLO)->getAxisRangeMax();
    ymin[p]=plot->getAxis(FX2DChart::YLO)->getAxisRangeMin();
    ymax[p]=plot->getAxis(FX2DChart::YLO)->getAxisRangeMax();
    }
  for(FXuval i=0; i<document->xcolumns.size(); i++) if(document->xcolumns[i]==xcol) xindex=(FXint)i;
  if(xindex<0) return;
  for(FXuval p=0; p<document->plots.size(); p++) document->plots[p]->clearCurves();
  std::shared_ptr<FXData> sharedx;
  FXint visiblecount=0;
  for(FXuval i=0; i<document->xcolumns.size(); i++){
    FXint col=document->xcolumns[i];
    document->checks[i]->setCheck(document->visible[i] && col!=xcol);
    if(col==xcol) document->checks[i]->disable();
    else document->checks[i]->enable();
    if(col==xcol) continue;
    if(document->seriesPlot[i]<0) continue;
    if(!document->visible[i]) continue;
    FXint plotindex=FXCLAMP(0,document->seriesPlot[i],(FXint)document->plots.size()-1);
    FX2DPlot* target=document->plots[plotindex];
    FXCurve* curve=new FXCurve(target,document->table.columns[col].name);
    if(!sharedx){
      sharedx=std::make_shared<FXData>();
      sharedx->assign(document->table.columns[xcol].values.data(),document->table.rows);
      }
    std::shared_ptr<FXData> ydata=std::make_shared<FXData>();
    ydata->assign(document->table.columns[col].values.data(),document->table.rows);
    curve->setXData(sharedx);
    curve->setYData(std::move(ydata));
    LineStyle line={readableColor(seriesColors[i%(sizeof(seriesColors)/sizeof(seriesColors[0]))],getApp()->getTheme()->color(ROLE_WINDOW_BG)),1,LINESTYLE_SOLID};
    curve->setLineStyle(line);
    curve->setYAxis(document->seriesRight[i]?FX2DChart::YHI:FX2DChart::YLO);
    target->appendCurve(curve);
    visiblecount++;
    }
  FXbool timeaxis=document->table.columns[xcol].timestamp;
  FXString xlabel=document->table.columns[xcol].name+(timeaxis&&!document->xdates?" (time since start)":"");
  for(FXuval p=0; p<document->plots.size(); p++){
    FX2DPlot* plot=document->plots[p];
    FXAxis* xaxis=plot->getAxis(FX2DChart::XLO);
    xaxis->setNumberFormat(timeaxis?formatChartXAxisNumber:nullptr,timeaxis?document:nullptr);
    xaxis->setLabel(xlabel);
    plot->getAxis(FX2DChart::YLO)->setLabel("Value");
    plot->fitData();
    adjustYAxes(document,p);
    if(zoomed[p]) plot->setViewRange(xmin[p],xmax[p],ymin[p],ymax[p]);
    }
  if(document->xmode){
    document->xmode->setState(timeaxis && document->xdates);
    if(timeaxis){
      document->xmode->enable();
      document->xmode->setTipText("Switch X axis between time since start and dates");
      document->xmode->setAltTipText("Switch X axis between time since start and dates");
      }
    else{
      document->xmode->disable();
      document->xmode->setTipText("Date axis needs a date/time X column");
      document->xmode->setAltTipText("Date axis needs a date/time X column");
      }
    }
  updateSplitChartLayout(document);
  alignPlotAreas(document);
  FXbool anyzoomed=false;
  for(FXuval p=0; p<document->plots.size(); p++){
    document->plots[p]->invalidateChart();
    if(document->plots[p]->isZoomed()) anyzoomed=true;
    }
  if(anyzoomed) document->resetzoom->enable();
  else document->resetzoom->disable();
  FXint ycount=0;
  for(FXuval i=0; i<document->xcolumns.size(); i++) if((FXint)i!=xindex) ycount++;
  document->info->setText(FXString::value(document->table.rows)+" rows; "+chartMemorySize(chartDataBufferBytes(document->table))+"; "+FXString::value(visiblecount)+" plotted / "+FXString::value(ycount)+" numeric series; "+document->table.delimiter+"; "+document->table.encoding);
  updateXScroll(document);
  }


long ChartDemoWindow::onXColumn(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(document->xcolumn==sender){
      FXint selected=document->xcolumn->getCurrentItem();
      if(selected>=0 && selected<(FXint)document->xcolumns.size()){
        document->selectedx=document->xcolumns[selected];
        rebuild(document);
        FXbool zoomed=false;
        for(FXuval p=0; p<document->plots.size(); p++) if(document->plots[p]->isZoomed()) zoomed=true;
        if(zoomed) document->resetzoom->enable();
        else document->resetzoom->disable();
        saveDocumentSettings(document);
        }
      return 1;
      }
    }
  return 0;
  }


long ChartDemoWindow::onXAxisMode(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(document->xmode==sender){
      document->xdates=document->xmode->getState();
      rebuild(document,true);
      saveDocumentSettings(document);
      return 1;
      }
    }
  return 0;
  }


long ChartDemoWindow::onAxisDescription(FXObject* sender,FXSelector sel,void*){
  FXbool shown=((FXToggleButton*)sender)->getState();
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(FXSELID(sel)==ID_X_DESCRIPTION && document->xtoggle==sender){
      FXAxis* axis=document->plot->getAxis(FX2DChart::XLO);
      if(shown) axis->setStyle(axis->getStyle()|AXIS_LABEL);
      else axis->setStyle(axis->getStyle()&~AXIS_LABEL);
      updateSplitChartLayout(document);
      for(FXuval p=0; p<document->plots.size(); p++) document->plots[p]->invalidateChart();
      saveDocumentSettings(document);
      return 1;
      }
    if(FXSELID(sel)==ID_Y_DESCRIPTION && document->ytoggle==sender){
      for(FXuval p=0; p<document->plots.size(); p++){
        FXAxis* axis=document->plots[p]->getAxis(FX2DChart::YLO);
        if(shown) axis->setStyle(axis->getStyle()|AXIS_LABEL);
        else axis->setStyle(axis->getStyle()&~AXIS_LABEL);
        document->plots[p]->invalidateChart();
        }
      updateSplitChartLayout(document);
      saveDocumentSettings(document);
      return 1;
      }
    }
  return 0;
  }


long ChartDemoWindow::onAutoFitY(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(document->autofity==sender){
      for(FXuval p=0; p<document->plots.size(); p++){
        document->plots[p]->fitY();
        adjustYAxes(document,p);
        document->plots[p]->invalidateChart();
        }
      saveDocumentSettings(document);
      return 1;
      }
    }
  return 0;
  }


long ChartDemoWindow::onSplitChart(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(document->splitbutton!=sender) continue;
    ChartAssignmentDialog dialog(this,document->table,document->xcolumns,document->selectedx,document->seriesPlot,document->seriesRight,document->charts,document->plotCount);
    if(!dialog.execute(PLACEMENT_OWNER)) return 1;
    FXint count=1;
    dialog.getAssignment(document->seriesPlot,document->seriesRight,document->charts,count);
    FXWindow* view=document->detachWindow?static_cast<FXWindow*>(document->detachWindow):this;
    ensurePlotCount(document,count,document->detachWindow?document->detachedVerticalFont:verticalLabelFont,document->detachWindow?document->detachedNumberFont:numberFont,view->scale(280));
    scaleDocumentWidgets(document,document->detachWindow?static_cast<FXWindow*>(document->detachWindow):this);
    updateSplitChartLayout(document);
    rebuild(document,false);
    document->plotStack->layout();
    document->plotScroll->layout();
    document->resetzoom->disable();
    saveDocumentSettings(document);
    getApp()->reg().write();
    return 1;
    }
  return 0;
  }


long ChartDemoWindow::onResetZoom(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(document->resetzoom==sender){
      syncingPlots=true;
      for(FXuval p=0; p<document->plots.size(); p++) document->plots[p]->resetZoom();
      syncingPlots=false;
      document->resetzoom->disable();
      updateXScroll(document);
      saveDocumentSettings(document);
      return 1;
      }
    }
  return 0;
  }


long ChartDemoWindow::onPlotTool(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(sender!=document->zoombutton && sender!=document->dragbutton) continue;
    FXbool panmode=sender==document->dragbutton && document->dragbutton->getState();
    document->zoombutton->setState(!panmode);
    document->dragbutton->setState(panmode);
    for(FXuval p=0; p<document->plots.size(); p++) static_cast<FXInteractivePlot*>(document->plots[p])->setPanMode(panmode);
    return 1;
    }
  return 0;
  }


long ChartDemoWindow::onPlotChanged(FXObject* sender,FXSelector,void* ptr){
  if(ptr) return 1;
  if(syncingPlots) return 1;
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    FX2DPlot* source=nullptr;
    for(FXuval p=0; p<document->plots.size(); p++) if(document->plots[p]==sender) source=document->plots[p];
    if(source){
      syncingPlots=true;
      for(FXuval p=0; p<document->plots.size(); p++){
        FX2DPlot* other=document->plots[p];
        if(other==source) continue;
        if(source->isZoomed()){
          FXdouble yminimum=other->getAxis(FX2DChart::YLO)->getAxisRangeMin();
          FXdouble ymaximum=other->getAxis(FX2DChart::YLO)->getAxisRangeMax();
          other->setViewRange(source->getAxis(FX2DChart::XLO)->getAxisRangeMin(),source->getAxis(FX2DChart::XLO)->getAxisRangeMax(),yminimum,ymaximum);
          }
        else other->resetZoom();
        other->invalidateChart();
        }
      syncingPlots=false;
      FXbool zoomed=false;
      for(FXuval p=0; p<document->plots.size(); p++) if(document->plots[p]->isZoomed()) zoomed=true;
      if(zoomed) document->resetzoom->enable();
      else document->resetzoom->disable();
      updateXScroll(document);
      saveDocumentSettings(document);
      return 1;
      }
    }
  return 0;
  }


// Right click on a plot opens the export menu
long ChartDemoWindow::onPlotContext(FXObject* sender,FXSelector,void* ptr){
  const FXEvent* event=(const FXEvent*)ptr;
  menuDocument=nullptr;
  for(FXuval i=0; i<documents.size() && !menuDocument; i++){
    for(FXuval p=0; p<documents[i]->plots.size(); p++) if(documents[i]->plots[p]==sender) menuDocument=documents[i];
    }
  if(!menuDocument || !event) return 0;
  plotMenu->create();
  plotMenu->popup(nullptr,event->root_x,event->root_y);
  return 1;
  }


// Export the chart of the document under the context menu
long ChartDemoWindow::onExport(FXObject*,FXSelector sel,void*){
  ChartDocument* document=menuDocument;
  if(!document || document->plots.empty()) return 1;
  FXString extension;
  FXString patterns;
  FXString caption;
  switch(FXSELID(sel)){
    case ID_EXPORT_SVG:
      extension="svg";
      patterns="SVG Files (*.svg)\nAll Files (*)";
      caption="Export chart as SVG";
      break;
    case ID_EXPORT_PNG:
      extension="png";
      patterns="PNG Files (*.png)\nAll Files (*)";
      caption="Export chart as PNG";
      break;
    default:
      extension="csv";
      patterns="CSV Files (*.csv)\nAll Files (*)";
      caption="Export visible data as CSV";
      break;
    }
  FXString directory=FXPath::directory(document->filename);
  const FXchar* lastdirectory=getApp()->reg().readStringEntry("SETTINGS","exportDirectory");
  if(lastdirectory && *lastdirectory) directory=lastdirectory;
  if(directory.empty()) directory=FXSystem::getCurrentDirectory();
  FXString suggestion=FXPath::stripExtension(FXPath::name(document->filename));
  if(suggestion.empty()) suggestion="chart";
  else if(extension=="csv") suggestion+="-export";
  FXString filename=FXFileDialog::getSaveFilename(this,caption,FXPath::absolute(directory,suggestion+"."+extension),patterns);
  if(filename.empty()) return 1;
  if(FXPath::extension(filename).empty()) filename+="."+extension;
  if(FXStat::exists(filename) && FXMessageBox::question(this,MBOX_YES_NO,"Overwrite File","%s already exists.\nDo you want to overwrite it?",filename.text())!=MBOX_CLICKED_YES) return 1;
  getApp()->reg().writeStringEntry("SETTINGS","exportDirectory",FXPath::directory(filename).text());
  getApp()->reg().write();
  FXbool ok;
  switch(FXSELID(sel)){
    case ID_EXPORT_SVG: ok=exportChart(document->plots,CHART_EXPORT_SVG,filename); break;
    case ID_EXPORT_PNG: ok=exportChart(document->plots,CHART_EXPORT_PNG,filename); break;
    default: ok=exportChart(document->plots,CHART_EXPORT_CSV,filename); break;
    }
  if(!ok) FXMessageBox::error(this,MBOX_OK,"Export Failed","Could not write %s.",filename.text());
  return 1;
  }


// Put the chart of the document under the context menu on the clipboard
long ChartDemoWindow::onCopy(FXObject*,FXSelector sel,void*){
  ChartDocument* document=menuDocument;
  if(!document || document->plots.empty()) return 1;
  ChartExportFormat format=CHART_EXPORT_CSV;
  if(FXSELID(sel)==ID_COPY_SVG) format=CHART_EXPORT_SVG;
  else if(FXSELID(sel)==ID_COPY_PNG) format=CHART_EXPORT_PNG;
  std::string rendered;
  std::string renderedDib;
  FXDragType types[6];
  FXuint numtypes=0;
  if(format==CHART_EXPORT_PNG){
    types[numtypes++]=pngType;
#if defined(WIN32)
    types[numtypes++]=pngNamedType;
    types[numtypes++]=imageType;                // CF_DIB, what GIMP and Office ask for
#endif
    }
  else{
    types[numtypes++]=(format==CHART_EXPORT_SVG) ? svgType : csvType;
    types[numtypes++]=utf8Type;
    types[numtypes++]=utf16Type;
    types[numtypes++]=textType;
    types[numtypes++]=stringType;
    }
  if(!renderChart(document->plots,format,rendered) ||
#if defined(WIN32)
     (format==CHART_EXPORT_PNG && !renderChart(document->plots,CHART_EXPORT_DIB,renderedDib)) ||
#endif
     !acquireClipboard(types,numtypes)){
    FXMessageBox::error(this,MBOX_OK,"Copy Failed","Could not copy the chart to the clipboard.");
    return 1;
    }
  clipData.swap(rendered);
  clipDib.swap(renderedDib);
  clipFormat=format;
  return 1;
  }


// A peer asks for the copied chart: image bytes for PNG, text for SVG and CSV
long ChartDemoWindow::onClipboardRequest(FXObject* sender,FXSelector sel,void* ptr){
  const FXEvent* event=(const FXEvent*)ptr;
  if(FXMainWindow::onClipboardRequest(sender,sel,ptr)) return 1;
  if(clipData.empty()) return 0;
#if defined(WIN32)
  if(event->target==imageType){
    FXuchar* bytes=nullptr;
    if(clipFormat!=CHART_EXPORT_PNG || clipDib.empty() || !allocElms(bytes,clipDib.size())) return 0;
    memcpy(bytes,clipDib.data(),clipDib.size());
    setDNDData(FROM_CLIPBOARD,event->target,bytes,(FXuint)clipDib.size());
    return 1;
    }
#endif
  if(event->target==pngType || (pngNamedType && event->target==pngNamedType)){
    FXuchar* bytes=nullptr;
    if(clipFormat!=CHART_EXPORT_PNG || !allocElms(bytes,clipData.size())) return 0;
    memcpy(bytes,clipData.data(),clipData.size());
    setDNDData(FROM_CLIPBOARD,event->target,bytes,(FXuint)clipData.size());
    return 1;
    }
  if(clipFormat==CHART_EXPORT_PNG) return 0;
  if(event->target==svgType || event->target==csvType || event->target==utf8Type || event->target==utf16Type || event->target==textType || event->target==stringType){
    setDNDData(FROM_CLIPBOARD,event->target,FXString(clipData.data(),(FXint)clipData.size()));
    return 1;
    }
  return 0;
  }


void ChartDemoWindow::updateXScroll(ChartDocument* document){
  FX2DPlot* reference=document->plot;
  for(FXuval p=0; p<document->plots.size(); p++) if(document->plots[p]->numCurves()>0){ reference=document->plots[p]; break; }
  FXAxis* axis=reference->getAxis(FX2DChart::XLO);
  FXdouble datamin=axis->getDataRangeMin();
  FXdouble datamax=axis->getDataRangeMax();
  FXdouble viewmin=axis->getAxisRangeMin();
  FXdouble viewmax=axis->getAxisRangeMax();
  FXdouble datarange=datamax-datamin;
  FXdouble viewrange=viewmax-viewmin;
  FXint range=1000000;
  FXint page=range;
  FXint position=0;
  if(datarange>0.0 && viewrange>0.0){
    page=FXCLAMP(1,(FXint)(viewrange/datarange*range+0.5),range);
    position=(FXint)((viewmin-datamin)/datarange*range+0.5);
    position=FXCLAMP(0,position,range-page);
    }
  document->xscroll->setRange(range,false);
  document->xscroll->setPage(page,false);
  document->xscroll->setPosition(position,false);
  scheduleInfoUpdate(document);
  }


// Format an X axis value for the range line of the info dialog
static FXString formatInfoX(ChartDocument* document,FXdouble value,FXdouble span){
  FXint column=document->selectedx;
  if(column>=0 && column<(FXint)document->table.columns.size() && document->table.columns[column].timestamp){
    if(document->xdates) return formatDateTick(value,1.0,document->table.columns[column].timeOrigin);
    return formatElapsedTick(value,span>0.0?span/10.0:1.0);
    }
  return FXString::value("%.8g",value);
  }


// Collect minimum, maximum and mean of every plotted series inside the visible X range
void ChartDemoWindow::updateInfo(ChartDocument* document){
  document->infodirty=false;
  if(!document->infodialog) return;
  std::vector<ChartSeriesStats> stats;
  FXdouble viewmin=0.0,viewmax=0.0;
  FXbool havemin=false;
  for(FXuval p=0; p<document->plots.size(); p++){
    FX2DPlot* plot=document->plots[p];
    FXAxis* xaxis=plot->getAxis(FX2DChart::XLO);
    FXdouble xlo=xaxis->getAxisRangeMin();
    FXdouble xhi=xaxis->getAxisRangeMax();
    for(FXint c=0; c<plot->numCurves(); c++){
      FXCurve* curve=plot->getCurve(c);
      if(!curve->isVisible()) continue;
      if(!havemin){
        viewmin=xlo;
        viewmax=xhi;
        havemin=true;
        }
      ChartSeriesStats entry;
      entry.name=curve->getLabel();
      entry.color=curve->getLineStyle().color;
      FXData* xdata=curve->getXData();
      FXData* ydata=curve->getYData();
      if(xdata && ydata){
        FXint n=FXMIN(xdata->no(),ydata->no());
        FXdouble factor=curve->getScale();
        FXdouble shift=curve->getOffset();
        FXdouble sum=0.0;
        for(FXint i=0; i<n; i++){
          FXdouble x=xdata->get(i);
          if(!(x>=xlo && x<=xhi)) continue;
          FXdouble y=ydata->get(i)*factor+shift;
          if(!Math::fpFinite(y)) continue;
          if(entry.count==0){
            entry.minimum=y;
            entry.maximum=y;
            }
          else{
            if(y<entry.minimum) entry.minimum=y;
            if(y>entry.maximum) entry.maximum=y;
            }
          sum+=y;
          entry.count++;
          }
        if(entry.count>0) entry.mean=sum/entry.count;
        }
      stats.push_back(entry);
      }
    }
  FXString range="No series are plotted";
  if(havemin){
    FXint column=document->selectedx;
    FXString name=(column>=0 && column<(FXint)document->table.columns.size())?document->table.columns[column].name:FXString::null;
    range="Visible range of "+name+": "+formatInfoX(document,viewmin,viewmax-viewmin)+" to "+formatInfoX(document,viewmax,viewmax-viewmin);
    }
  document->infodialog->setStats(range,stats);
  }


// Refresh the info dialog shortly after the view changed
void ChartDemoWindow::scheduleInfoUpdate(ChartDocument* document){
  if(!document->infodialog || !document->infodialog->shown()) return;
  document->infodirty=true;
  FXSelector update=FXSEL(SEL_TIMEOUT,ID_INFO_UPDATE);
  if(!getApp()->hasTimeout(this,update)) getApp()->addTimeout(this,update,100000000);
  }


long ChartDemoWindow::onInfoUpdate(FXObject*,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++) if(documents[i]->infodirty) updateInfo(documents[i]);
  return 1;
  }


long ChartDemoWindow::onInfo(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(document->infobutton!=sender) continue;
    if(!document->infodialog) document->infodialog=new ChartInfoDialog(this,"Series Info - "+displayFileName(document->filename));
    document->infodialog->create();
    updateInfo(document);
    if(document->infodialog->shown()) document->infodialog->raise();
    else document->infodialog->show(PLACEMENT_OWNER);
    return 1;
    }
  return 0;
  }


long ChartDemoWindow::onXScroll(FXObject* sender,FXSelector,void* ptr){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(document->xscroll!=sender) continue;
    FX2DPlot* reference=document->plot;
    for(FXuval p=0; p<document->plots.size(); p++) if(document->plots[p]->numCurves()>0){ reference=document->plots[p]; break; }
    FXAxis* axis=reference->getAxis(FX2DChart::XLO);
    FXdouble datamin=axis->getDataRangeMin();
    FXdouble datamax=axis->getDataRangeMax();
    FXdouble datarange=datamax-datamin;
    FXdouble viewrange=axis->getAxisRangeMax()-axis->getAxisRangeMin();
    if(datarange<=0.0 || viewrange<=0.0) return 1;
    FXint position=(FXint)(FXival)ptr;
    FXdouble xminimum=datamin+datarange*(FXdouble)position/document->xscroll->getRange();
    FXdouble xmaximum=xminimum+viewrange;
    syncingPlots=true;
    for(FXuval p=0; p<document->plots.size(); p++){
      FXAxis* yaxis=document->plots[p]->getAxis(FX2DChart::YLO);
      document->plots[p]->setViewRange(xminimum,xmaximum,yaxis->getAxisRangeMin(),yaxis->getAxisRangeMax());
      }
    syncingPlots=false;
    updateXScroll(document);
    saveDocumentSettings(document);
    return 1;
    }
  return 0;
  }


long ChartDemoWindow::onSeries(FXObject* sender,FXSelector,void* ptr){
  for(FXuval d=0; d<documents.size(); d++){
    ChartDocument* document=documents[d];
    for(FXuval i=0; i<document->checks.size(); i++){
      if(document->checks[i]==sender){
        document->visible[i]=(FXbool)(FXuval)ptr;
        rebuild(document,true);
        saveDocumentSettings(document);
        return 1;
        }
      }
    }
  return 0;
  }


long ChartDemoWindow::onSeriesSelection(FXObject* sender,FXSelector sel,void*){
  FXbool selected=FXSELID(sel)==ID_SERIES_ALL;
  for(FXuval d=0; d<documents.size(); d++){
    ChartDocument* document=documents[d];
    if(sender!=document->selectAll && sender!=document->selectNone) continue;
    for(FXuval i=0; i<document->visible.size(); i++) document->visible[i]=selected;
    rebuild(document,true);
    saveDocumentSettings(document);
    return 1;
    }
  return 0;
  }


long ChartDemoWindow::onSplitterChanged(FXObject* sender,FXSelector sel,void*){
  for(FXuval i=0; i<documents.size(); i++){
    if(documents[i]->splitter==sender){
      saveDocumentSettings(documents[i]);
      if(FXSELTYPE(sel)==SEL_COMMAND) getApp()->reg().write();
      return 1;
    }
  }
  return 0;
}


long ChartDemoWindow::onSeriesFilter(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    if(documents[i]->seriesfilter==sender){
      applySeriesFilter(documents[i]);
      saveDocumentSettings(documents[i]);
      return 1;
    }
  }
  return 0;
}


long ChartDemoWindow::onSeriesPanel(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(sender!=document->seriesshow && sender!=document->seriesclose) continue;
    FXbool shown=sender==document->seriesclose?false:document->seriesshow->getState();
    if(shown && !document->series->shown()){
      document->series->show();
      FXMainWindow* view=document->detachWindow?document->detachWindow:this;
      document->splitter->setSplit(1,view->scale(document->serieswidth));
      }
    else if(!shown && document->series->shown()){
      FXint width=document->splitter->getSplit(1);
      FXdouble viewscale=document->detachWindow?document->detachWindow->getScale():getScale();
      if(width>0) document->serieswidth=(FXint)(width/viewscale+0.5);
      document->series->hide();
      }
    document->seriesshow->setState(shown);
    document->splitter->recalc();
    document->splitter->layout();
    document->series->getParent()->recalc();
    document->series->getParent()->layout();
    saveDocumentSettings(document);
    return 1;
    }
  return 0;
}


long ChartDemoWindow::onDetach(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    if(documents[i]->tabitem==(FXTabItem*)sender){
      detachDocument(documents[i]);
      return 1;
    }
  }
  return 0;
}


long ChartDemoWindow::onCloseTab(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    ChartDocument* document=documents[i];
    if(document->tabitem!=(FXTabItem*)sender) continue;
    FXMainWindow* window=document->detachWindow;
    FXint tabIndex=(FXint)i+1;
    FXint current=tabs->getCurrent();
    saveDocumentSettings(document);
    if(window) attachDocument(document,false);
    delete document->tabitem;
    delete document->page;
    documents.erase(documents.begin()+i);
    if(menuDocument==document) menuDocument=nullptr;
    delete document->infodialog;
    delete document;
    if(window) window->close(false);
    if(current==tabIndex) current=documents.empty()?0:FXMIN(tabIndex,(FXint)documents.size());
    else if(current>tabIndex) current--;
    tabs->setCurrent(current);
    tabs->recalc();
    tabs->layout();
    return 1;
    }
  return 0;
}


void ChartDemoWindow::detachDocument(ChartDocument* document){
  if(!document || document->detachWindow) return;
  for(FXuval i=0; i<documents.size(); i++) if(documents[i]==document){
    tabs->setCurrent((FXint)i+1);
    break;
    }
  document->placeholder=new FXVerticalFrame(tabs,LAYOUT_FILL_X|LAYOUT_FILL_Y|FRAME_THICK|FRAME_RAISED,0,0,0,0,4,4,4,4);
  document->placeholder->create();
  document->placeholder->reparent(tabs,document->page);
  FXString windowTitle="FOX Chart Demo - "+displayFileName(document->filename);
  ChartDetachedWindow* window=new ChartDetachedWindow(getApp(),windowTitle,this,document);
  FXVerticalFrame* host=new FXVerticalFrame(window,LAYOUT_FILL_X|LAYOUT_FILL_Y|FRAME_NONE);
  window->setTarget(this);
  window->setSelector(ID_DETACHED_CLOSE);
  window->create();
  document->detachWindow=window;
  document->detachHost=host;
  document->page->reparent(host);
  document->splitter->setSplit(1,window->scale(document->serieswidth));
  document->page->show();
  document->tabitem->hide();
  document->placeholder->hide();
  host->recalc();
  host->layout();
  window->show(PLACEMENT_SCREEN);
  tabs->recalc();
  tabs->layout();
  saveDocumentSettings(document);
}


void ChartDemoWindow::attachDocument(ChartDocument* document,FXbool select){
  if(!document || !document->detachWindow) return;
  saveDocumentSettings(document);
  document->page->reparent(tabs,document->placeholder);
  delete document->placeholder;
  document->placeholder=nullptr;
  document->detachWindow=nullptr;
  document->detachHost=nullptr;
  document->tabitem->show();
  document->page->show();
  document->splitter->setSplit(1,scale(document->serieswidth));
  for(FXuval p=0; p<document->plots.size(); p++){
    FX2DPlot* plot=document->plots[p];
    plot->getAxis(FX2DChart::XLO)->setLabelFont(numberFont);
    plot->getAxis(FX2DChart::XHI)->setLabelFont(numberFont);
    plot->getAxis(FX2DChart::YLO)->setLabelFont(verticalLabelFont);
    plot->getAxis(FX2DChart::YHI)->setLabelFont(verticalLabelFont);
    plot->getAxis(FX2DChart::XLO)->setNumberFont(numberFont);
    plot->getAxis(FX2DChart::XHI)->setNumberFont(numberFont);
    plot->getAxis(FX2DChart::YLO)->setNumberFont(numberFont);
    plot->getAxis(FX2DChart::YHI)->setNumberFont(numberFont);
    }
  releaseChartFont(document->detachedVerticalFont);
  document->detachedVerticalFont=nullptr;
  document->detachedNumberFont=nullptr;
  document->detachedFontDPI=0;
  document->detachedFontScale=0.0;
  document->detachedPixelScale=0.0;
  if(select){
    for(FXuval i=0; i<documents.size(); i++) if(documents[i]==document){
      tabs->setCurrent((FXint)i+1);
      break;
      }
    }
  tabs->recalc();
  tabs->layout();
  tabs->getParent()->recalc();
  tabs->getParent()->layout();
  saveDocumentSettings(document);
}


long ChartDemoWindow::onDetachedClose(FXObject* sender,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    if(documents[i]->detachWindow==(FXMainWindow*)sender){
      attachDocument(documents[i]);
      return 0;
      }
    }
  return 0;
}


long ChartDemoWindow::onMainClose(FXObject*,FXSelector,void*){
  for(FXuval i=0; i<documents.size(); i++){
    if(documents[i]->detachWindow){
      FXMainWindow* window=documents[i]->detachWindow;
      attachDocument(documents[i],false);
      window->close(false);
      }
    }
  return 0;
}


ChartDemoWindow::~ChartDemoWindow(){
  getApp()->removeTimeout(this,FXSEL(SEL_TIMEOUT,ID_LOAD_POLL));
  getApp()->removeTimeout(this,FXSEL(SEL_TIMEOUT,ID_INFO_UPDATE));
  for(FXuval i=0; i<loaders.size(); i++){
    loaders[i]->join();
    delete loaders[i];
    }
  loaders.clear();
  for(FXuval i=0; i<documents.size(); i++){
    if(documents[i]->detachWindow){
      FXMainWindow* window=documents[i]->detachWindow;
      attachDocument(documents[i],false);
      delete window;
      }
    saveDocumentSettings(documents[i]);
    delete documents[i]->infodialog;
    delete documents[i];
    }
  documents.clear();
  pendingFiles.clear();
  delete tabs;
  getApp()->reg().write();
  releaseChartFont(verticalLabelFont);
  clearChartFonts();
  delete detachPressedIcon;
  delete detachHoverIcon;
  delete detachIcon;
  delete closeIcon;
  delete closeHoverIcon;
  delete closePressedIcon;
  delete autoFitYIcon;
  delete resetZoomIcon;
  delete splitChartIcon;
  delete infoIcon;
  delete xAxisIcon;
  delete dateAxisIcon;
  delete yAxisIcon;
  delete seriesIcon;
  delete zoomIcon;
  delete dragIcon;
  delete filemenu;
  delete plotMenu;
}

}















