/********************************************************************************
*                                                                               *
*              T w o - D i m e n s i o n a l   P l o t   W i d g e t            *
*                                                                               *
*********************************************************************************
* Copyright (C) 2007,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
*********************************************************************************
* This library is free software; you can redistribute it and/or modify          *
* it under the terms of the GNU Lesser General Public License as published by   *
* the Free Software Foundation; either version 3 of the License, or             *
* (at your option) any later version.                                           *
*                                                                               *
* This library is distributed in the hope that it will be useful,               *
* but WITHOUT ANY WARRANTY; without even the implied warranty of                *
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the                 *
* GNU Lesser General Public License for more details.                           *
*                                                                               *
* You should have received a copy of the GNU Lesser General Public License      *
* along with this program.  If not, see <http://www.gnu.org/licenses/>          *
********************************************************************************/
#include "fx.h"
#include "FXChartDefs.h"
#include "FXChartUtils.h"
#include "FXAxis.h"
#include "FXChart.h"
#include "FXData.h"
#include "FXCurve.h"
#include "FX2DChart.h"
#include "FX2DPlot.h"

#include <limits>

/*
  Notes:
*/


using namespace FXCHART;

/*******************************************************************************/

namespace FXCHART {

// Object implementation
FXIMPLEMENT(FX2DPlot,FX2DChart,nullptr,0)


// Init
FX2DPlot::FX2DPlot(){
  lastdraw=0;
  }


// Construct two-dimensional plot widget
FX2DPlot::FX2DPlot(FXComposite* p,FXObject* tgt,FXSelector sel,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FX2DChart(p,tgt,sel,opts,x,y,w,h,pl,pr,pt,pb){
  lastdraw=0;
  }


// Widen a range by five percent so curves do not touch the frame
static void widenRange(FXdouble& lo,FXdouble& hi){
  FXdouble margin;
  if(lo>hi) return;
  margin=(lo==hi) ? FXMAX(1.0,FXABS(lo)*0.05) : (hi-lo)*0.05;
  lo-=margin;
  hi+=margin;
  }


// Map chart line style to a DC line style
static FXLineStyle dcLineStyle(FXuchar style){
  if(style==LINESTYLE_DOTDASHED) return LINE_DOUBLE_DASH;
  if(style==LINESTYLE_NONE) return LINE_SOLID;
  if(style==LINESTYLE_SOLID) return LINE_SOLID;
  return LINE_ONOFF_DASH;
  }


// Find range of x samples on one axis; lo>hi when there is no data
void FX2DPlot::rangeX(FXint axis,FXdouble& lo,FXdouble& hi) const {
  FXint i;
  FXdouble dlo,dhi;
  FXbool any=false;
  for(i=0; i<curves.no(); i++){
    FXCurve *curve=curves[i];
    FXData *data;
    if(!curve->isVisible() || curve->getXAxis()!=axis) continue;
    data=curve->getXData();
    if(!data || !data->getRange(dlo,dhi)) continue;
    if(!any){ lo=dlo; hi=dhi; any=true; }
    else{
      if(dlo<lo) lo=dlo;
      if(dhi>hi) hi=dhi;
      }
    }
  if(!any){ lo=1.0; hi=0.0; }
  }


// Find range of y samples on one axis; lo>hi when there is no data
void FX2DPlot::rangeY(FXint axis,FXdouble& lo,FXdouble& hi) const {
  FXint i;
  FXdouble dlo,dhi;
  FXbool any=false;
  for(i=0; i<curves.no(); i++){
    FXCurve *curve=curves[i];
    if(!curve->isVisible() || curve->getYAxis()!=axis) continue;
    if(!curve->getYRange(dlo,dhi)) continue;
    if(!any){ lo=dlo; hi=dhi; any=true; }
    else{
      if(dlo<lo) lo=dlo;
      if(dhi>hi) hi=dhi;
      }
    }
  if(!any){ lo=1.0; hi=0.0; }
  }


// Fit all axis ranges to the curve data
void FX2DPlot::fitData(){
  FXdouble lo,hi;
  FXint axis;
  clearZoom();
  skipFades();
  for(axis=0; axis<4; axis++){
    rangeX(axis,lo,hi);
    if(lo<=hi){
      widenRange(lo,hi);
      getAxis(axis)->setDataRange(lo,hi);
      getAxis(axis)->setAxisRange(lo,hi);
      }
    else if(axis==FX2DChart::XHI){
      getAxis(axis)->setDataRange(getAxis(FX2DChart::XLO)->getDataRangeMin(),getAxis(FX2DChart::XLO)->getDataRangeMax());
      getAxis(axis)->setAxisRange(getAxis(FX2DChart::XLO)->getAxisRangeMin(),getAxis(FX2DChart::XLO)->getAxisRangeMax());
      }
    rangeY(axis,lo,hi);
    if(lo<=hi){
      widenRange(lo,hi);
      getAxis(axis)->setDataRange(lo,hi);
      getAxis(axis)->setAxisRange(lo,hi);
      }
    else if(axis==FX2DChart::YHI){
      getAxis(axis)->setDataRange(getAxis(FX2DChart::YLO)->getDataRangeMin(),getAxis(FX2DChart::YLO)->getDataRangeMax());
      getAxis(axis)->setAxisRange(getAxis(FX2DChart::YLO)->getAxisRangeMin(),getAxis(FX2DChart::YLO)->getAxisRangeMax());
      }
    }
  }


// Fit the y axis ranges to the curve data; a partial fit keeps the zoom record
void FX2DPlot::fitY(){
  FXdouble lo,hi;
  FXint axis;
  for(axis=0; axis<4; axis++){
    rangeY(axis,lo,hi);
    if(lo<=hi){
      widenRange(lo,hi);
      getAxis(axis)->setDataRange(lo,hi);
      getAxis(axis)->setAxisRange(lo,hi);
      }
    else if(axis==FX2DChart::YHI){
      getAxis(axis)->setDataRange(getAxis(FX2DChart::YLO)->getDataRangeMin(),getAxis(FX2DChart::YLO)->getDataRangeMax());
      getAxis(axis)->setAxisRange(getAxis(FX2DChart::YLO)->getAxisRangeMin(),getAxis(FX2DChart::YLO)->getAxisRangeMax());
      }
    }
  }


// Append a point unless it repeats the previous one; the library is built with
// -ffast-math, where comparing against a NaN gap point is unreliable, so test it first
static void appendCurvePoint(FXArray<FXPointF>& points,FXfloat x,FXfloat y){
  if(points.no()==0 || !Math::fpFinite(points.tail().x) || !Math::fpFinite(points.tail().y) || points.tail().x!=x || points.tail().y!=y) points.append(FXPointF(x,y));
  }


// Find the samples [first,last) that can reach the visible x range, plus one
// neighbour on each side so the lines leaving the view are still drawn.
// This needs x sorted ascending; otherwise all samples are used.
static void visibleSamples(const FXData* xdata,FXint count,FXdouble xmin,FXdouble xmax,FXint& first,FXint& last){
  FXint lo,hi,mid,i;
  FXdouble prev,x;
  first=0;
  last=count;
  if(count<3) return;
  prev=xdata->get(0);
  if(!Math::fpFinite(prev)) return;
  for(i=1; i<count; i++){
    x=xdata->get(i);
    if(!(x>=prev)) return;
    prev=x;
    }
  lo=0;
  hi=count;
  while(lo<hi){
    mid=(lo+hi)/2;
    if(xdata->get(mid)<xmin) lo=mid+1; else hi=mid;
    }
  first=(0<lo) ? lo-1 : 0;
  lo=first;
  hi=count;
  while(lo<hi){
    mid=(lo+hi)/2;
    if(xdata->get(mid)<=xmax) lo=mid+1; else hi=mid;
    }
  last=(lo<count) ? lo+1 : count;
  }


// Add a non-finite separator between disjoint curve runs
static void appendCurveGap(FXArray<FXPointF>& points){
  if(points.no()==0 || (Math::fpFinite(points.tail().x) && Math::fpFinite(points.tail().y))){
    FXfloat nan=std::numeric_limits<FXfloat>::quiet_NaN();
    points.append(FXPointF(nan,nan));
    }
  }


// Add the vertical extent of one pixel column, starting nearest the last point
static void flushCurveBucket(FXArray<FXPointF>& points,FXfloat x,FXfloat lo,FXfloat hi){
  if(lo==hi){
    appendCurvePoint(points,x,lo);
    return;
    }
  if(points.no() && Math::fpFinite(points.tail().y) && FXABS(points.tail().y-hi)<FXABS(points.tail().y-lo)){
    appendCurvePoint(points,x,hi);
    appendCurvePoint(points,x,lo);
    }
  else{
    appendCurvePoint(points,x,lo);
    appendCurvePoint(points,x,hi);
    }
  }


// Draw all visible curves
void FX2DPlot::drawPlot(FXDC& dc,FXint plotleft,FXint plottop,FXint plotright,FXint plotbottom) const {
  FXRectangle save=dc.getClipRectangle();
  FXint i,j,px,py;
  FXdouble xmin,xmax,ymin,ymax,xscale,yscale;
  FXdouble x,y;
  FXfloat fx,fy;
  FXTime start;
  if(plotleft>=plotright || plottop>=plotbottom) return;
  start=FXThread::steadytime();
  dc.setClipRectangle(plotleft,plottop,plotright-plotleft,plotbottom-plottop);
  dc.setAntialias(true);
  for(i=0; i<curves.no(); i++){
    FXCurve *curve=curves[i];
    FXAxis *xaxis;
    FXAxis *yaxis;
    FXData *xdata;
    FXData *ydata;
    FXArray<FXPointF> points;
    FXint count;
    FXint jfirst,jlast;
    if(!curve->isVisible()) continue;
    xaxis=getAxis(curve->getXAxis());
    yaxis=getAxis(curve->getYAxis());
    xdata=curve->getXData();
    ydata=curve->getYData();
    if(!xdata || !ydata) continue;
    xmin=xaxis->getAxisRangeMin();
    xmax=xaxis->getAxisRangeMax();
    ymin=yaxis->getAxisRangeMin();
    ymax=yaxis->getAxisRangeMax();
    if(!(xmax>xmin) || !(ymax>ymin)) continue;
    count=FXMIN(xdata->no(),ydata->no());
    if(count<=0) continue;
    visibleSamples(xdata,count,xmin,xmax,jfirst,jlast);
    xscale=((FXdouble)(plotright-plotleft))/(xmax-xmin);
    yscale=((FXdouble)(plotbottom-plottop))/(ymax-ymin);
    // Curves; keep the min/max envelope of each pixel column when the
    // samples are much denser than the plot
    if(curve->getLineStyle().style!=LINESTYLE_NONE){
      dc.setForeground(curve->getLineStyle().color);
      dc.setLineWidth(curve->getLineStyle().weight);
      FXLineStyle linestyle=dcLineStyle(curve->getLineStyle().style);
      if(jlast-jfirst>2*FXMAX(1,plotright-plotleft)){
        FXbool active=false;
        FXint bucketx=0;
        FXfloat bucketlo=0.0f,buckethi=0.0f;
        for(j=jfirst; j<jlast; j++){
          x=xdata->get(j);
          y=ydata->get(j);
          if(!Math::fpFinite(x) || !Math::fpFinite(y)){
            if(active) flushCurveBucket(points,(FXfloat)bucketx,bucketlo,buckethi);
            active=false;
            appendCurveGap(points);
            continue;
            }
          fx=(FXfloat)(plotleft+(x-xmin)*xscale);
          y=y*curve->getScale()+curve->getOffset();
          if(!Math::fpFinite(y)){
            if(active) flushCurveBucket(points,(FXfloat)bucketx,bucketlo,buckethi);
            active=false;
            appendCurveGap(points);
            continue;
            }
          fy=(FXfloat)(plotbottom-(y-ymin)*yscale);
          px=(FXint)Math::lrint(fx);
          if(!active){
            active=true;
            bucketx=px;
            bucketlo=buckethi=fy;
            }
          else if(px==bucketx){
            if(fy<bucketlo) bucketlo=fy;
            if(fy>buckethi) buckethi=fy;
            }
          else{
            flushCurveBucket(points,(FXfloat)bucketx,bucketlo,buckethi);
            bucketx=px;
            bucketlo=buckethi=fy;
            }
          }
        if(active) flushCurveBucket(points,(FXfloat)bucketx,bucketlo,buckethi);
        }
      else{
        for(j=jfirst; j<jlast; j++){
          x=xdata->get(j);
          y=ydata->get(j);
          if(!Math::fpFinite(x) || !Math::fpFinite(y)){
            appendCurveGap(points);
            continue;
            }
          y=y*curve->getScale()+curve->getOffset();
          if(!Math::fpFinite(y)){
            appendCurveGap(points);
            continue;
            }
          fx=(FXfloat)(plotleft+(x-xmin)*xscale);
          fy=(FXfloat)(plotbottom-(y-ymin)*yscale);
          appendCurvePoint(points,fx,fy);
          }
        }
      std::vector<FXCurveSegment> segments;
      getCurveSegments(points.data(),points.no(),segments);
      for(FXuval segment=0; segment<segments.size(); segment++){
        FXCurveSegment part=segments[segment];
        if(part.gap){
          // A bridge starts at the last point of a run and ends at the next finite point
          FXint next=part.first+1;
          while(next<points.no() && !(Math::fpFinite(points[next].x) && Math::fpFinite(points[next].y))) next++;
          if(next>=points.no()) continue;
          FXPointF bridge[2]={points[part.first],points[next]};
          dc.setLineStyle(LINE_ONOFF_DASH);
          dc.drawLinesF(bridge,2);
          continue;
          }
        if(part.count==1){
          // An isolated sample has no line; show it as a dot so the series stays visible
          FXint radius=FXMAX(1,curve->getLineStyle().weight);
          dc.setLineStyle(LINE_SOLID);
          dc.fillEllipse((FXint)Math::lrint(points[part.first].x)-radius,(FXint)Math::lrint(points[part.first].y)-radius,2*radius+1,2*radius+1);
          continue;
          }
        if(part.count<2) continue;
        dc.setLineStyle(linestyle);
        dc.drawLinesF(points.data()+part.first,part.count);
        }
      dc.setLineStyle(linestyle);
      }

    // Markers; with dense data keep only the first marker in each pixel column
    if(curve->getMarkerStyle().style!=MARKER_NONE && curve->getMarkerStyle().size>0){
      if(jlast-jfirst>2*FXMAX(1,plotright-plotleft)){
        FXbool first=true;
        FXint lastpx=0;
        for(j=jfirst; j<jlast; j++){
          x=xdata->get(j);
          y=ydata->get(j);
          if(!Math::fpFinite(x) || !Math::fpFinite(y)) continue;
          px=plotleft+(FXint)Math::lrint((x-xmin)*xscale);
          y=y*curve->getScale()+curve->getOffset();
          if(!Math::fpFinite(y)) continue;
          py=plotbottom-(FXint)Math::lrint((y-ymin)*yscale);
          if(first || px!=lastpx){
            drawMarker(dc,curve->getMarkerStyle(),px,py);
            lastpx=px;
            first=false;
            }
          }
        }
      else{
        for(j=jfirst; j<jlast; j++){
          x=xdata->get(j);
          y=ydata->get(j);
          if(!Math::fpFinite(x) || !Math::fpFinite(y)) continue;
          px=plotleft+(FXint)Math::lrint((x-xmin)*xscale);
          y=y*curve->getScale()+curve->getOffset();
          if(!Math::fpFinite(y)) continue;
          py=plotbottom-(FXint)Math::lrint((y-ymin)*yscale);
          drawMarker(dc,curve->getMarkerStyle(),px,py);
          }
        }
      }
    }
  dc.setAntialias(false);
  dc.setClipRectangle(save);
  lastdraw=FXThread::steadytime()-start;
  }


// Replace curve at index
void FX2DPlot::setCurve(FXint index,FXCurve* c){
  if(curves[index]!=c){
    delete curves[index];
    curves[index]=c;
    recalc();
    }
  }


// Append curve
void FX2DPlot::appendCurve(FXCurve* c){
  curves.append(c);
  recalc();
  }


// Insert curve at given position
void FX2DPlot::insertCurve(FXint index,FXCurve* c){
  curves.insert(index,c);
  recalc();
  }


// Remove curve at given position
void FX2DPlot::eraseCurve(FXint index){
  delete curves[index];
  curves.erase(index);
  recalc();
  }


// Remove all curves
void FX2DPlot::clearCurves(){
  for(FXint i=0; i<curves.no(); i++){
    delete curves[i];
    }
  curves.clear();
  recalc();
  }


// Save data
void FX2DPlot::save(FXStream& store) const {
  FX2DChart::save(store);
  ////
  }


// Load data
void FX2DPlot::load(FXStream& store){
  FX2DChart::load(store);
  ////
  }


// Destroy
FX2DPlot::~FX2DPlot(){
  clearCurves();
  }

}
