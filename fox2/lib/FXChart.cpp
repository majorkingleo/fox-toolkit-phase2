/********************************************************************************
*                                                                               *
*                        C h a r t   B a s e   W i d g e t                      *
*                                                                               *
*********************************************************************************
* Copyright (C) 2003,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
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

/*
  Notes:
*/

#define CAPTION_MASK    (CAPTION_ABOVE|CAPTION_BELOW|CAPTION_LEFT|CAPTION_RIGHT|CAPTION_SHOWN)

using namespace FXCHART;


/*******************************************************************************/

namespace FXCHART {

// Map
FXDEFMAP(FXChart) FXChartMap[]={
  FXMAPFUNC(SEL_PAINT,0,FXChart::onPaint),
  FXMAPFUNC(SEL_CLIPBOARD_LOST,0,FXChart::onClipboardLost),
  FXMAPFUNC(SEL_CLIPBOARD_REQUEST,0,FXChart::onClipboardRequest),
  FXMAPFUNC(SEL_QUERY_TIP,0,FXChart::onQueryTip),
  FXMAPFUNC(SEL_QUERY_HELP,0,FXChart::onQueryHelp),
  FXMAPFUNC(SEL_TIMEOUT,FXChart::ID_FADE,FXChart::onFade),
  };


// Object implementation
FXIMPLEMENT(FXChart,FXComposite,FXChartMap,ARRAYNUMBER(FXChartMap))


// Drag types
FXDragType FXChart::bmpType=0;
FXDragType FXChart::gifType=0;
FXDragType FXChart::jpgType=0;
FXDragType FXChart::pngType=0;
FXDragType FXChart::csvType=0;
FXDragType FXChart::tifType=0;


// Axis numbers fade in and out over this time
const FXTime fadetime=200000000;


// Default back fill style; the colors are replaced by the theme colors
const FillStyle defaultBackStyle={
  nullptr,FXRGB(255,255,255),FXRGBA(0,0,0,0),FXRGB(255,255,255),FXRGB(0,0,255),STIPPLE_NONE,FILLSTYLE_SOLID
  };

/*******************************************************************************/

// Init
FXChart::FXChart(){
  flags|=FLAG_SHOWN|FLAG_ENABLED|FLAG_DROPTARGET;
  captionfont=(FXFont*)-1L;
  captioncolor=0;
  captionoffset=0;
  chart=(FXImage*)-1L;
  backbuffer=nullptr;
  chartdirty=false;
  fading=false;
  fadestart=0;
  fadeextern=0;
  fadeself=false;
  lastupdatetime=0;
  margintop=0;
  marginbottom=0;
  marginleft=0;
  marginright=0;
  plotleftanchor=-1;
  plotrightanchor=-1;
  }


// Make a chart
FXChart::FXChart(FXComposite* p,FXObject* tgt,FXSelector sel,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FXComposite(p,opts,x,y,w,h){
  flags|=FLAG_SHOWN|FLAG_ENABLED|FLAG_DROPTARGET;
  chart=new FXImage(getApp(),nullptr,IMAGE_DITHER|IMAGE_SHMI|IMAGE_SHMP|IMAGE_OPAQUE,w,h);
  backbuffer=nullptr;
  captionfont=getApp()->getNormalFont();
  captioncolor=getApp()->getForeColor();
  captionoffset=5;
  backstyle=defaultBackStyle;
  backstyle.forecolor=getApp()->getBackColor();
  backstyle.lower=backstyle.upper=getApp()->getBackColor();
  chartdirty=false;
  fading=false;
  fadestart=0;
  fadeextern=0;
  fadeself=false;
  lastupdatetime=0;
  target=tgt;
  message=sel;
  margintop=pt;
  marginbottom=pb;
  marginleft=pl;
  marginright=pr;
  plotleftanchor=-1;
  plotrightanchor=-1;
  }


// Create window; register drag types
void FXChart::create(){
  FXComposite::create();
  chart->create();
  captionfont->create();
  if(backstyle.image) backstyle.image->create();
  if(!colorType) colorType=getApp()->registerDragType(colorTypeName);
  if(!textType) textType=getApp()->registerDragType(textTypeName);
  if(!bmpType) bmpType=getApp()->registerDragType(FXBMPImage::mimeType);
  if(!gifType) gifType=getApp()->registerDragType(FXGIFImage::mimeType);
  if(!jpgType) jpgType=getApp()->registerDragType(FXJPGImage::mimeType);
  if(!pngType) pngType=getApp()->registerDragType(FXPNGImage::mimeType);
  if(!tifType) tifType=getApp()->registerDragType(FXTIFImage::mimeType);
  if(!csvType) csvType=getApp()->registerDragType("Csv");
  }


// Re-resolve the normal fonts for the window's monitor
void FXChart::applyTheme(FXTheme* theme){
  FXComposite::applyTheme(theme);
  setCaptionFont(getApp()->retargetNormalFont(captionfont,getWindowDPI()));
  }


// Detach window; zero out drag types
void FXChart::detach(){
  FXComposite::detach();
  chart->detach();
  if(backbuffer) backbuffer->detach();
  captionfont->detach();
  if(backstyle.image) backstyle.image->detach();
  textType=0;
  colorType=0;
  bmpType=0;
  gifType=0;
  jpgType=0;
  pngType=0;
  csvType=0;
  tifType=0;
  }


// Draw contents of chart
void FXChart::drawSelf(FXDC& dc) const {
  drawRectangle(dc,backstyle,dc.getClipX(),dc.getClipY(),dc.getClipWidth(),dc.getClipHeight());
  }


// Update chart
void FXChart::updateChart(){
  FXTime start=FXThread::steadytime();
  FXDCWindow dc(chart);
  drawSelf(dc);
  lastupdatetime=FXThread::steadytime()-start;
  chartdirty=false;
  }


// Redraw the chart image on the next paint
void FXChart::invalidateChart(){
  if(!chartdirty){
    chartdirty=true;
    if(!fadeself && fading) fadeextern++;
    update();
    }
  }


// Start fading axis numbers that changed against the new ones
void FXChart::startFade(){
  FXTime tick;
  fadestart=FXThread::steadytime();
  if(fading) return;
  tick=getApp()->getAnimSpeed();
  if(tick<=0) tick=20000000;
  fading=true;
  fadeextern=0;
  getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_FADE),tick);
  }


// Return the time a number takes to fade in or out
FXTime FXChart::getFadeTime() const {
  return fadetime;
  }


// Advance the fade; the axis numbers are drawn again at the new blend.  The
// timer runs the fade on its own clock, so it does not wait for the steps in
// which live data redraws the chart.  Every draw that still has numbers on
// their way renews the request; the timer ends once none came for a while.
long FXChart::onFade(FXObject*,FXSelector,void*){
  FXTime tick=getApp()->getAnimSpeed();
  if(tick<=0) tick=20000000;
  if(fading){
    if((FXThread::steadytime()-fadestart)>=4*tick){
      fading=false;
      }
    else{
      getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_FADE),tick);
      }
    fadeself=true;
    invalidateChart();
    fadeself=false;
    }
  return 1;
  }


// Return the chart background color at a point
FXColor FXChart::backColorAt(FXint x,FXint y) const {
  FXint percent;
  if(backstyle.style==FILLSTYLE_HORIZONTAL){
    if(width>1){
      percent=100*FXMAX(0,FXMIN(x,width-1))/(width-1);
      return makeBlendColor(backstyle.lower,backstyle.upper,percent);
      }
    }
  else if(backstyle.style==FILLSTYLE_VERTICAL){
    if(height>1){
      percent=100*FXMAX(0,FXMIN(y,height-1))/(height-1);
      return makeBlendColor(backstyle.lower,backstyle.upper,percent);
      }
    }
  return backstyle.forecolor;
  }


// Layout the chart
void FXChart::layout(){
  FXuint dirty=(flags&FLAG_DIRTY);
  FXTime t0=FXThread::steadytime();
  FXComposite::layout();
  FXTime t1=FXThread::steadytime();
  FXTime t2=t1,t3=t1;
  if((chart->getWidth()!=width) || (chart->getHeight()!=height) || dirty){
    if((chart->getWidth()!=width) || (chart->getHeight()!=height)){
      chart->resize(width,height);
      skipFades();
      }
    t2=FXThread::steadytime();
    updateChart();
    t3=FXThread::steadytime();
    }
  FXTRACE(1022,"%s::layout %dx%d composite=%.3f imageresize=%.3f updateChart=%.3f ms\n",getClassName(),width,height,(t1-t0)/1e6,(t2-t1)/1e6,(t3-t2)/1e6);
  }


// Draw the axis numbers without fading; subclasses pass this to their axes
void FXChart::skipFades(){
  }


// We were asked about tip text
long FXChart::onQueryTip(FXObject* sender,FXSelector sel,void* ptr){
  if(FXWindow::onQueryTip(sender,sel,ptr)) return 1;
  if((flags&FLAG_TIP) && !tip.empty()){
    sender->handle(this,FXSEL(SEL_COMMAND,ID_SETSTRINGVALUE),(void*)&tip);
    return 1;
    }
  return 0;
  }


// We were asked about status text
long FXChart::onQueryHelp(FXObject* sender,FXSelector sel,void* ptr){
  if(FXWindow::onQueryHelp(sender,sel,ptr)) return 1;
  if((flags&FLAG_HELP) && !help.empty()){
    sender->handle(this,FXSEL(SEL_COMMAND,ID_SETSTRINGVALUE),(void*)&help);
    return 1;
    }
  return 0;
  }


// Lost clipboard, so destroy data
long FXChart::onClipboardLost(FXObject*,FXSelector,void*){
  return 1;
  }


// Request for clipboard data
long FXChart::onClipboardRequest(FXObject *sender,FXSelector sel,void *ptr){
  FXEvent *event=(FXEvent*)ptr;
  FXuchar *pointer;
  FXuval   length;

  // Try handling it in base class first
  if(FXComposite::onClipboardRequest(sender,sel,ptr)) return 1;

  // One of the supported image types?
  if(event->target==bmpType || event->target==gifType || event->target==jpgType || event->target==pngType){
    FXMemoryStream ms;

    // Read back pixels
    chart->restore();

    // Open memory stream
    ms.open(FXStreamSave,nullptr,0);

    // Render image to memory stream
    if(event->target==bmpType)
      fxsaveBMP(ms,chart->getData(),chart->getWidth(),chart->getHeight());
    else if(event->target==gifType)
      fxsaveGIF(ms,chart->getData(),chart->getWidth(),chart->getHeight());
    else if(event->target==jpgType)
      fxsaveJPG(ms,chart->getData(),chart->getWidth(),chart->getHeight(),75);
    else if(event->target==pngType)
      fxsavePNG(ms,chart->getData(),chart->getWidth(),chart->getHeight());
    else if(event->target==tifType)
      fxsaveTIF(ms,chart->getData(),chart->getWidth(),chart->getHeight(),0);

    // Grab buffered image
    ms.takeBuffer(pointer,length);

    // Close memory stream
    ms.close();

    // Release pixels
    chart->release();

    // Set DND data
    setDNDData(FROM_CLIPBOARD,event->target,pointer,length);
    return 1;
    }

  return 0;
  }


// Handle repaint; the chart image and its overlay are composed off-screen and
// copied to the window in one step, so the overlay does not flicker when it
// moves with the pointer
long FXChart::onPaint(FXObject*,FXSelector,void* ptr){
  FXTime p0=FXThread::steadytime();
  if(chartdirty) updateChart();
  FXTime p1=FXThread::steadytime();
  if(0<width && 0<height){
    if(!backbuffer){
      backbuffer=new FXImage(getApp(),nullptr,IMAGE_OPAQUE,width,height);
      backbuffer->create();
      }
    else if(backbuffer->getWidth()!=width || backbuffer->getHeight()!=height){
      backbuffer->resize(width,height);
      }
    FXTime p2=FXThread::steadytime();
    FXTime p3,p4;
    {
      FXDCWindow bdc(backbuffer);
      bdc.drawImage(chart,0,0);
      p3=FXThread::steadytime();
      drawOverlay(bdc);
      p4=FXThread::steadytime();
      }
    FXTime p5=FXThread::steadytime();
    FXDCWindow dc(this,(FXEvent*)ptr);
    getApp()->syncPresent();
    dc.drawImage(backbuffer,0,0);
    FXTime p6=FXThread::steadytime();
    FXTRACE(1022,"%s::onPaint %dx%d update=%.3f bbresize=%.3f bbdraw=%.3f overlay=%.3f bbrelease=%.3f present=%.3f ms\n",getClassName(),width,height,(p1-p0)/1e6,(p2-p1)/1e6,(p3-p2)/1e6,(p4-p3)/1e6,(p5-p4)/1e6,(p6-p5)/1e6);
    return 1;
    }
  FXDCWindow dc(this,(FXEvent*)ptr);
  dc.drawImage(chart,0,0);
  drawOverlay(dc);
  return 1;
  }


// Draw annotations on top of the chart image
void FXChart::drawOverlay(FXDC&) const {
  }



// Change caption
void FXChart::setCaption(const FXString& cap){
  if(caption!=cap){
    caption=cap;
    recalc();
    update();
    }
  }


// Set fill style
void FXChart::setBackStyle(const FillStyle& bs){
  backstyle=bs;
  recalc();
  update();
  }


// Change label text style
void FXChart::setCaptionFont(FXFont* font){
  if(!font){ fxerror("%s::setCaptionFont: NULL font specified.\n",getClassName()); }
  if(captionfont!=font){
    captionfont=font;
    recalc();
    update();
    }
  }


// Change caption color
void FXChart::setCaptionColor(FXColor clr){
  if(captioncolor!=clr){
    captioncolor=clr;
    recalc();
    update();
    }
  }


// Change caption style
void FXChart::setCaptionStyle(FXuint sty){
  FXuint opts=((sty^options)&CAPTION_MASK)^options;
  if(options!=opts){
    options=opts;
    recalc();
    update();
    }
  }


// Get caption style
FXuint FXChart::getCaptionStyle() const {
  return (options&CAPTION_MASK);
  }


// Change top margin
void FXChart::setMarginTop(FXint mt){
  if(margintop!=mt){
    margintop=mt;
    recalc();
    update();
    }
  }


// Change bottom margin
void FXChart::setMarginBottom(FXint mb){
  if(marginbottom!=mb){
    marginbottom=mb;
    recalc();
    update();
    }
  }


// Change left margin
void FXChart::setMarginLeft(FXint ml){
  if(marginleft!=ml){
    marginleft=ml;
    recalc();
    update();
    }
  }


// Change right margin
void FXChart::setMarginRight(FXint mr){
  if(marginright!=mr){
    marginright=mr;
    recalc();
    update();
    }
  }


// Anchor left edge of plot area
void FXChart::setPlotLeftAnchor(FXint x){
  if(plotleftanchor!=x){
    plotleftanchor=x;
    invalidateChart();
    }
  }


// Anchor right edge of plot area
void FXChart::setPlotRightAnchor(FXint x){
  if(plotrightanchor!=x){
    plotrightanchor=x;
    invalidateChart();
    }
  }



// Change caption offset
void FXChart::setCaptionOffset(FXint off){
  if(captionoffset!=off){
    captionoffset=off;
    recalc();
    update();
    }
  }


// Change help text
void FXChart::setHelpText(const FXString& text){
  help=text;
  }


// Change tip text
void FXChart::setTipText(const FXString& text){
  tip=text;
  }


// Save data
void FXChart::save(FXStream& store) const {
  FXComposite::save(store);
  store << caption;
  store << captionfont;
  store << captioncolor;
  store << captionoffset;
  store << chart;
  store << margintop;
  store << marginbottom;
  store << marginleft;
  store << marginright;
  store << tip;
  store << help;
  }


// Load data
void FXChart::load(FXStream& store){
  FXComposite::load(store);
  store >> caption;
  store >> captionfont;
  store >> captioncolor;
  store >> captionoffset;
  store >> chart;
  store >> margintop;
  store >> marginbottom;
  store >> marginleft;
  store >> marginright;
  store >> tip;
  store >> help;
  }


// Destroy
FXChart::~FXChart(){
  getApp()->removeTimeout(this,FXSEL(SEL_TIMEOUT,ID_FADE));
  delete chart;
  delete backbuffer;
  captionfont=(FXFont*)-1L;
  chart=(FXImage*)-1L;
  }

}
