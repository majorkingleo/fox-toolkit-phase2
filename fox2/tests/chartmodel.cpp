// No-display tests for chart curve scaling and axis label formatting.
#include "fx.h"
#include "FXChartDefs.h"
#include "FXAxis.h"
#include "FXCurve.h"
#include "FXChartUtils.h"
#include "FXData.h"
#include "FXFollowView.h"

#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <string>

using namespace FXCHART;

namespace {

bool scaledRangeSupportsPositiveScaleAndOffset(){
  FXCurve curve(nullptr);
  auto data=std::make_shared<FXData>();
  data->append(1.0);
  data->append(3.0);
  curve.setYData(data);
  curve.setScale(2.0,1.0);
  FXdouble lo=0.0,hi=0.0;
  return curve.getScale()==2.0 && curve.getYRange(lo,hi) && lo==3.0 && hi==7.0;
  }

bool scaledRangeReordersNegativeScale(){
  FXCurve curve(nullptr);
  auto data=std::make_shared<FXData>();
  data->append(1.0);
  data->append(3.0);
  curve.setYData(data);
  curve.setScale(-2.0,3.0);
  FXdouble lo=0.0,hi=0.0;
  return curve.getYRange(lo,hi) && lo==-3.0 && hi==1.0;
  }

bool emptyAndDefaultRangesArePreserved(){
  FXCurve curve(nullptr);
  FXdouble lo=0.0,hi=0.0;
  if(curve.getScale()!=1.0 || curve.getOffset()!=0.0 || curve.getYRange(lo,hi)) return false;
  auto data=std::make_shared<FXData>();
  data->append(-4.0);
  data->append(2.0);
  curve.setYData(data);
  return curve.getYRange(lo,hi) && lo==-4.0 && hi==2.0;
  }

bool customFormatterReceivesTickValue(){
  FXdouble seen=0.0;
  FXint calls=0;
  const std::function<FXString(FXdouble)> formatter=[&](FXdouble value){
    seen=value;
    ++calls;
    return FXString("custom");
    };
  const FXString text=FXAxis::formatLabel(12.5,0.5,formatter);
  return text=="custom" && calls==1 && seen==12.5;
  }

bool emptyFormatterUsesDefault(){
  return FXAxis::formatLabel(2.5,0.5,{})=="2.5";
  }

bool pickNearestFindsClosestPointOnSegment(){
  FXPointF points[3];
  points[0].x=0.0f; points[0].y=0.0f;
  points[1].x=10.0f; points[1].y=0.0f;
  points[2].x=10.0f; points[2].y=10.0f;
  FXdouble distance=-1.0;
  FXint index=pickNearest(points,3,5,1,1,&distance);
  return index==0 && distance==1.0;
  }

bool pickNearestFindsSinglePointAndHonorsRadius(){
  FXPointF point;
  point.x=4.0f;
  point.y=7.0f;
  FXdouble distance=-1.0;
  if(pickNearest(&point,1,7,11,5,&distance)!=0 || distance!=25.0) return false;
  if(pickNearest(&point,1,7,11,4,&distance)>=0) return false;
  return pickNearest(nullptr,0,0,0,8)==-1 && pickNearest(&point,1,0,0,-1)==-1;
  }

bool pickNearestDoesNotBridgeNonFiniteGaps(){
  FXPointF points[3];
  points[0].x=0.0f; points[0].y=0.0f;
  points[1].x=std::numeric_limits<FXfloat>::quiet_NaN();
  points[1].y=std::numeric_limits<FXfloat>::quiet_NaN();
  points[2].x=10.0f; points[2].y=0.0f;
  return pickNearest(points,3,5,0,1)==-1;
  }

bool curveSegmentsSplitAndBridgeMissingValues(){
  FXPointF points[8];
  points[0].x=0.0f; points[0].y=0.0f;
  points[1].x=1.0f; points[1].y=1.0f;
  points[2].x=std::numeric_limits<FXfloat>::quiet_NaN();
  points[2].y=std::numeric_limits<FXfloat>::quiet_NaN();
  points[3].x=std::numeric_limits<FXfloat>::quiet_NaN();
  points[3].y=std::numeric_limits<FXfloat>::quiet_NaN();
  points[4].x=4.0f; points[4].y=4.0f;
  points[5].x=5.0f; points[5].y=5.0f;
  points[6].x=std::numeric_limits<FXfloat>::quiet_NaN();
  points[6].y=std::numeric_limits<FXfloat>::quiet_NaN();
  points[7].x=7.0f; points[7].y=7.0f;
  std::vector<FXCurveSegment> segments;
  getCurveSegments(points,8,segments);
  if(segments.size()!=5) return false;
  return segments[0].first==0 && segments[0].count==2 && !segments[0].gap &&
         segments[1].first==1 && segments[1].count==2 && segments[1].gap &&
         segments[2].first==4 && segments[2].count==2 && !segments[2].gap &&
         segments[3].first==5 && segments[3].count==2 && segments[3].gap &&
         segments[4].first==7 && segments[4].count==1 && !segments[4].gap;
  }

bool curveSegmentsHandleLeadingTrailingAndEmptyGaps(){
  FXPointF points[4];
  points[0].x=std::numeric_limits<FXfloat>::quiet_NaN();
  points[0].y=std::numeric_limits<FXfloat>::quiet_NaN();
  points[1].x=1.0f; points[1].y=1.0f;
  points[2].x=std::numeric_limits<FXfloat>::quiet_NaN();
  points[2].y=std::numeric_limits<FXfloat>::quiet_NaN();
  points[3].x=std::numeric_limits<FXfloat>::quiet_NaN();
  points[3].y=std::numeric_limits<FXfloat>::quiet_NaN();
  std::vector<FXCurveSegment> segments;
  getCurveSegments(points,4,segments);
  if(segments.size()!=1 || segments[0].first!=1 || segments[0].count!=1 || segments[0].gap) return false;
  getCurveSegments(points,1,segments);
  if(!segments.empty()) return false;
  getCurveSegments(nullptr,0,segments);
  return segments.empty();
  }

bool followViewDefaultsAndClampsWindow(){
  FXFollowView view;
  if(view.getWindowLength()!=30.0 || !view.isFollowing()) return false;
  view.setWindowLength(0.0);
  if(view.getWindowLength()!=1.0) return false;
  view.setWindowLength(9000.0);
  if(view.getWindowLength()!=9000.0) return false;
  view.setWindowLength(1.0e9);
  if(view.getWindowLength()!=(FXdouble)FXFollowView::MAX_WINDOW_SECONDS) return false;
  view.setWindowLength(std::numeric_limits<FXdouble>::quiet_NaN());
  return view.getWindowLength()==30.0;
  }

bool followViewTracksLatestAndWindowChanges(){
  FXFollowView view;
  view.update(100.0);
  if(view.getViewLeft()!=70.0 || view.getViewRight()!=100.0) return false;
  view.update(110.0);
  if(view.getViewLeft()!=80.0) return false;
  view.setWindowLength(20.0);
  return view.getViewLeft()==90.0 && view.getViewRight()==110.0;
  }

bool followViewScrollbarScrollAndResume(){
  FXFollowView view;
  view.update(100.0);
  FXint range=0,page=0,position=0;
  view.getScrollBar(0.0,100.0,range,page,position);
  if(range!=FXFollowView::SCROLLBAR_RANGE || page!=300000 || position!=range-page) return false;
  view.scrollTo(350000,range,0.0,100.0);
  if(view.isFollowing() || view.getViewLeft()!=35.0) return false;
  view.update(110.0);
  if(view.isFollowing() || view.getViewLeft()!=35.0) return false;
  view.getScrollBar(0.0,110.0,range,page,position);
  if(position>=range-page) return false;
  view.scrollTo(range-page,range,0.0,110.0);
  return view.isFollowing() && view.getViewLeft()==80.0 && view.getViewRight()==110.0;
  }

bool followViewShortHistoryFollowsLatest(){
  FXFollowView view;
  view.update(10.0);
  FXint range=0,page=0,position=0;
  view.getScrollBar(0.0,10.0,range,page,position);
  if(range!=page || position!=0) return false;
  view.scrollTo(0,range,0.0,10.0);
  return view.isFollowing() && view.getViewLeft()==-20.0;
  }

}

int main(){
  struct Test { const char* name; bool (*run)(); };
  const Test tests[]={
    {"scaled range with offset",scaledRangeSupportsPositiveScaleAndOffset},
    {"negative scale range ordering",scaledRangeReordersNegativeScale},
    {"default and empty ranges",emptyAndDefaultRangesArePreserved},
    {"custom tick label formatter",customFormatterReceivesTickValue},
    {"default tick label formatter",emptyFormatterUsesDefault},
    {"curve picking segment distance",pickNearestFindsClosestPointOnSegment},
    {"curve picking point and radius",pickNearestFindsSinglePointAndHonorsRadius},
    {"curve picking respects non-finite gaps",pickNearestDoesNotBridgeNonFiniteGaps},
    {"curve segments split and bridge gaps",curveSegmentsSplitAndBridgeMissingValues},
    {"curve segments handle edge gaps",curveSegmentsHandleLeadingTrailingAndEmptyGaps},
    {"follow view defaults and window clamp",followViewDefaultsAndClampsWindow},
    {"follow view tracks latest timestamps",followViewTracksLatestAndWindowChanges},
    {"follow view scrollbar transitions",followViewScrollbarScrollAndResume},
    {"follow view short history",followViewShortHistoryFollowsLatest}
    };
  int failures=0;
  for(const Test& test : tests){
    if(test.run()) std::cout << "PASS " << test.name << '\n';
    else{
      std::cerr << "FAIL " << test.name << '\n';
      ++failures;
      }
    }
  return failures==0 ? 0 : 1;
  }