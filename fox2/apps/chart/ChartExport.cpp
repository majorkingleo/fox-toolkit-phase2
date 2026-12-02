#include "ChartExport.h"
#include "FXPNGImage.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>

using namespace FXCHART;

namespace FXCHARTDEMO {

namespace {

const FXint TICK_SPACE_X=110;   // Pixels per X axis tick
const FXdouble COORD_LIMIT=30000.0;

enum {
  EXPORT_FILL,
  EXPORT_LINES,
  EXPORT_TEXT
  };

enum {
  EXPORT_START,
  EXPORT_MIDDLE,
  EXPORT_END
  };

struct Pt {
  FXdouble x,y;
  };

struct Cand {
  FXint index;
  Pt    pt;
  };

// One drawing primitive in image coordinates
struct Item {
  FXint           kind;
  FXColor         color;
  FXint           clip;         // Index into Scene::clips or -1
  FXint           weight;
  FXint           anchor;
  FXdouble        x,y,w,h;      // Fill rectangle or text position
  FXString        text;
  std::vector<Pt> points;
  };

struct Scene {
  FXint                   width;
  FXint                   height;
  FXFont*                 font;
  std::vector<FXRectangle> clips;
  std::vector<Item>       items;
  };


FXColor blend(FXColor fg,FXColor bg,FXint percent){
  const FXint r=(FXREDVAL(fg)*percent+FXREDVAL(bg)*(100-percent))/100;
  const FXint g=(FXGREENVAL(fg)*percent+FXGREENVAL(bg)*(100-percent))/100;
  const FXint b=(FXBLUEVAL(fg)*percent+FXBLUEVAL(bg)*(100-percent))/100;
  return FXRGB(r,g,b);
  }


// Tick step of 1, 2 or 5 times a power of ten giving about count divisions
FXdouble niceStep(FXdouble range,FXint count){
  const FXdouble raw=range/FXMAX(1,count);
  if(!(raw>0.0) || !std::isfinite(raw)) return 1.0;
  const FXdouble mag=std::pow(10.0,std::floor(std::log10(raw)));
  const FXdouble norm=raw/mag;
  return mag*((norm<1.5) ? 1.0 : (norm<3.5) ? 2.0 : (norm<7.5) ? 5.0 : 10.0);
  }


// Tick label, using the formatter of the axis if it has one
FXString tickText(const FXAxis* axis,FXdouble value,FXdouble step){
  if(axis->getNumberFormat()) return axis->getNumberFormat()(value,step,axis->getNumberFormatContext());
  const FXint decimals=FXMIN(12,FXMAX(0,(FXint)std::ceil(-std::log10(step)-1e-9)));
  if(std::fabs(value)<step*1e-9) value=0.0;
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out<<std::fixed<<std::setprecision(decimals)<<value;
  return FXString(out.str().c_str());
  }


// Indices of the first and last tick inside the range
void tickRange(FXdouble lo,FXdouble hi,FXdouble step,FXlong& first,FXlong& last){
  first=(FXlong)std::ceil(lo/step-1e-9);
  last=(FXlong)std::floor(hi/step+1e-9);
  }


Item& addItem(Scene& scene,FXint kind,FXColor color,FXint clip){
  scene.items.push_back(Item());
  Item& item=scene.items.back();
  item.kind=kind;
  item.color=color;
  item.clip=clip;
  item.weight=1;
  item.anchor=EXPORT_START;
  item.x=item.y=item.w=item.h=0.0;
  return item;
  }


void addFill(Scene& scene,FXdouble x,FXdouble y,FXdouble w,FXdouble h,FXColor color){
  Item& item=addItem(scene,EXPORT_FILL,color,-1);
  item.x=x; item.y=y; item.w=w; item.h=h;
  }


void addText(Scene& scene,FXdouble x,FXdouble y,FXint anchor,const FXString& text,FXColor color){
  Item& item=addItem(scene,EXPORT_TEXT,color,-1);
  item.x=x; item.y=y;
  item.anchor=anchor;
  item.text=text;
  }


void addLine(Scene& scene,FXdouble x1,FXdouble y1,FXdouble x2,FXdouble y2,FXColor color,FXint weight,FXint clip){
  Item& item=addItem(scene,EXPORT_LINES,color,clip);
  Pt a={x1,y1};
  Pt b={x2,y2};
  item.weight=weight;
  item.points.push_back(a);
  item.points.push_back(b);
  }


// Polyline of one curve reduced to first, minimum, maximum and last sample of every pixel column
void addCurve(Scene& scene,const FXCurve* curve,FXint clip,const FXRectangle& area,FXint yoff,FXdouble xlo,FXdouble xhi,FXdouble ylo,FXdouble yhi){
  const FXData* xd=curve->getXData();
  const FXData* yd=curve->getYData();
  if(!xd || !yd || xhi<=xlo || yhi<=ylo) return;
  const FXint n=FXMIN(xd->no(),yd->no());
  const FXdouble scale=curve->getScale();
  const FXdouble offset=curve->getOffset();
  const FXdouble pad=(xhi-xlo)*0.02;
  const FXdouble sx=area.w/(xhi-xlo);
  const FXdouble sy=area.h/(yhi-ylo);
  const FXdouble bottom=yoff+area.y+area.h;
  const FXColor color=curve->getLineStyle().color;
  const FXint weight=FXMAX(1,(FXint)curve->getLineStyle().weight);
  std::vector<Pt> poly;
  Cand first,last,mn,mx;
  FXint count=0;
  FXint column=0;
  first.index=last.index=mn.index=mx.index=0;
  first.pt=last.pt=mn.pt=mx.pt=Pt();

  auto flushColumn=[&](){
    if(count==0) return;
    Cand c[4]={first,mn,mx,last};
    std::sort(c,c+4,[](const Cand& a,const Cand& b){ return a.index<b.index; });
    FXint prev=-1;
    for(FXint k=0; k<4; k++){
      if(c[k].index!=prev){
        poly.push_back(c[k].pt);
        prev=c[k].index;
        }
      }
    count=0;
    };

  auto flushSegment=[&](){
    flushColumn();
    if(poly.size()>1){
      Item& item=addItem(scene,EXPORT_LINES,color,clip);
      item.weight=weight;
      item.points=poly;
      }
    poly.clear();
    };

  for(FXint i=0; i<n; i++){
    const FXdouble x=xd->get(i);
    const FXdouble y=yd->get(i)*scale+offset;
    if(!std::isfinite(x) || !std::isfinite(y)){
      flushSegment();
      continue;
      }
    if(x<xlo-pad || x>xhi+pad) continue;
    Cand cur;
    cur.index=i;
    cur.pt.x=area.x+(x-xlo)*sx;
    cur.pt.y=bottom-(y-ylo)*sy;
    cur.pt.y=FXMAX(-COORD_LIMIT,FXMIN(COORD_LIMIT,cur.pt.y));
    const FXint col=(FXint)std::floor(cur.pt.x);
    if(count>0 && col!=column) flushColumn();
    if(count==0){
      column=col;
      first=last=mn=mx=cur;
      count=1;
      }
    else{
      last=cur;
      if(cur.pt.y<mn.pt.y) mn=cur;
      if(cur.pt.y>mx.pt.y) mx=cur;
      count++;
      }
    }
  flushSegment();
  }


void addPlot(Scene& scene,FX2DPlot* plot,FXint yoff){
  FXAxis* xaxis=plot->getAxis(FX2DChart::XLO);
  FXAxis* laxis=plot->getAxis(FX2DChart::YLO);
  FXAxis* raxis=plot->getAxis(FX2DChart::YHI);
  const FXRectangle area=plot->getPlotArea();
  const FXint ph=plot->getHeight();
  const FXint fh=scene.font->getFontHeight();
  const FXint asc=scene.font->getFontAscent();
  const FXColor back=plot->getBackStyle().forecolor;
  const FXColor panel=plot->getChartStyle().forecolor;
  const FXColor ink=xaxis->getNumberColor();
  const FXColor grid=blend(ink,panel,18);
  const FXdouble left=area.x;
  const FXdouble top=yoff+area.y;
  const FXdouble right=left+area.w;
  const FXdouble bottom=top+area.h;
  const FXdouble xlo=xaxis->getAxisRangeMin();
  const FXdouble xhi=xaxis->getAxisRangeMax();
  const FXdouble llo=laxis->getAxisRangeMin();
  const FXdouble lhi=laxis->getAxisRangeMax();
  const FXdouble rlo=raxis->getAxisRangeMin();
  const FXdouble rhi=raxis->getAxisRangeMax();
  FXbool hasleft=false;
  FXbool hasright=false;
  FXint k;

  for(k=0; k<plot->numCurves(); k++){
    const FXCurve* curve=plot->getCurve(k);
    if(!curve->isVisible()) continue;
    if(curve->getYAxis()==FX2DChart::YHI) hasright=true; else hasleft=true;
    }

  addFill(scene,0,yoff,scene.width,ph,back);
  addFill(scene,left,top,area.w,area.h,panel);

  // Grid on the ticks of the lower X axis and of the left Y axis
  const FXdouble xstep=niceStep(xhi-xlo,FXMAX(2,area.w/TICK_SPACE_X));
  const FXdouble lstep=niceStep(lhi-llo,FXMAX(2,area.h/(fh*3)));
  const FXdouble rstep=niceStep(rhi-rlo,FXMAX(2,area.h/(fh*3)));
  FXlong first,last,t;
  tickRange(xlo,xhi,xstep,first,last);
  for(t=first; t<=last; t++){
    const FXdouble x=left+((FXdouble)t*xstep-xlo)/(xhi-xlo)*area.w;
    addLine(scene,x,top,x,bottom,grid,1,-1);
    }
  tickRange(llo,lhi,lstep,first,last);
  for(t=first; t<=last; t++){
    const FXdouble y=bottom-((FXdouble)t*lstep-llo)/(lhi-llo)*area.h;
    addLine(scene,left,y,right,y,grid,1,-1);
    }

  // Curves, clipped to the plot area
  FXRectangle clip;
  clip.x=(FXshort)area.x;
  clip.y=(FXshort)(yoff+area.y);
  clip.w=area.w;
  clip.h=area.h;
  const FXint clipindex=(FXint)scene.clips.size();
  scene.clips.push_back(clip);
  for(k=0; k<plot->numCurves(); k++){
    const FXCurve* curve=plot->getCurve(k);
    if(!curve->isVisible()) continue;
    if(curve->getYAxis()==FX2DChart::YHI) addCurve(scene,curve,clipindex,area,yoff,xlo,xhi,rlo,rhi);
    else addCurve(scene,curve,clipindex,area,yoff,xlo,xhi,llo,lhi);
    }

  // Frame
  {
    Item& frame=addItem(scene,EXPORT_LINES,ink,-1);
    Pt p1={left,top};
    Pt p2={right,top};
    Pt p3={right,bottom};
    Pt p4={left,bottom};
    frame.points.push_back(p1);
    frame.points.push_back(p2);
    frame.points.push_back(p3);
    frame.points.push_back(p4);
    frame.points.push_back(p1);
    }

  // Numbers
  tickRange(xlo,xhi,xstep,first,last);
  for(t=first; t<=last; t++){
    const FXdouble x=left+((FXdouble)t*xstep-xlo)/(xhi-xlo)*area.w;
    addText(scene,x,bottom+asc+3,EXPORT_MIDDLE,tickText(xaxis,(FXdouble)t*xstep,xstep),xaxis->getNumberColor());
    }
  if(hasleft || !hasright){
    tickRange(llo,lhi,lstep,first,last);
    for(t=first; t<=last; t++){
      const FXdouble y=bottom-((FXdouble)t*lstep-llo)/(lhi-llo)*area.h;
      addText(scene,left-4,y+asc/2,EXPORT_END,tickText(laxis,(FXdouble)t*lstep,lstep),laxis->getNumberColor());
      }
    }
  if(hasright){
    tickRange(rlo,rhi,rstep,first,last);
    for(t=first; t<=last; t++){
      const FXdouble y=bottom-((FXdouble)t*rstep-rlo)/(rhi-rlo)*area.h;
      addText(scene,right+4,y+asc/2,EXPORT_START,tickText(raxis,(FXdouble)t*rstep,rstep),raxis->getNumberColor());
      }
    }

  // Axis titles
  const FXdouble titley=(area.y>=fh) ? top-3 : top+asc+2;
  if(!laxis->getLabel().empty() && (hasleft || !hasright)) addText(scene,left,titley,EXPORT_START,laxis->getLabel(),laxis->getLabelColor());
  if(!raxis->getLabel().empty() && hasright) addText(scene,right,titley,EXPORT_END,raxis->getLabel(),raxis->getLabelColor());
  if(!xaxis->getLabel().empty() && bottom+asc+3+fh+3<=yoff+ph) addText(scene,(left+right)/2,bottom+asc+3+fh,EXPORT_MIDDLE,xaxis->getLabel(),xaxis->getLabelColor());
  }


// Series names with their colors in a band below the plots, wrapped to the image width
void addLegend(Scene& scene,const std::vector<FX2DPlot*>& plots,FXint yoff){
  struct Entry {
    FXString label;
    FXColor  color;
    FXint    width;
    };
  const FXint pad=8;
  const FXint sample=24;
  const FXint gap=6;
  const FXint spacing=20;
  const FXint fh=scene.font->getFontHeight();
  const FXint asc=scene.font->getFontAscent();
  const FXint rowh=fh+4;
  std::vector<Entry> entries;
  for(FXuval i=0; i<plots.size(); i++){
    for(FXint k=0; k<plots[i]->numCurves(); k++){
      const FXCurve* curve=plots[i]->getCurve(k);
      if(!curve->isVisible()) continue;
      Entry entry;
      entry.label=curve->getLabel();
      entry.color=curve->getLineStyle().color;
      entry.width=sample+gap+scene.font->getTextWidth(entry.label);
      entries.push_back(entry);
      }
    }
  if(entries.empty()) return;
  const FXColor back=plots[0]->getBackStyle().forecolor;
  const FXColor ink=plots[0]->getAxis(FX2DChart::XLO)->getNumberColor();
  FXint rows=0;
  FXint x=pad;
  for(FXuval i=0; i<entries.size(); i++){
    if(x>pad && x+entries[i].width>scene.width-pad){
      rows++;
      x=pad;
      }
    x+=entries[i].width+spacing;
    }
  const FXint band=2*pad+(rows+1)*rowh;
  addFill(scene,0,yoff,scene.width,band,back);
  rows=0;
  x=pad;
  for(FXuval i=0; i<entries.size(); i++){
    if(x>pad && x+entries[i].width>scene.width-pad){
      rows++;
      x=pad;
      }
    const FXdouble y=yoff+pad+rows*rowh;
    addLine(scene,x,y+fh/2,x+sample,y+fh/2,entries[i].color,2,-1);
    addText(scene,x+sample+gap,y+asc,EXPORT_START,entries[i].label,ink);
    x+=entries[i].width+spacing;
    }
  scene.height+=band;
  }


FXbool buildScene(const std::vector<FX2DPlot*>& plots,Scene& scene){
  scene.width=0;
  scene.height=0;
  scene.font=nullptr;
  if(plots.empty()) return false;
  for(FXuval i=0; i<plots.size(); i++){
    scene.width=FXMAX(scene.width,plots[i]->getWidth());
    scene.height+=plots[i]->getHeight();
    }
  if(scene.width<=0 || scene.height<=0) return false;
  scene.font=plots[0]->getAxis(FX2DChart::XLO)->getNumberFont();
  if(!scene.font) scene.font=plots[0]->getApp()->getNormalFont();
  FXint yoff=0;
  for(FXuval i=0; i<plots.size(); i++){
    const FXRectangle area=plots[i]->getPlotArea();
    if(area.w>2 && area.h>2) addPlot(scene,plots[i],yoff);
    yoff+=plots[i]->getHeight();
    }
  addLegend(scene,plots,yoff);
  return !scene.items.empty();
  }


FXbool writeText(const FXString& filename,const std::string& data){
  FXFile file(filename,FXIO::Writing);
  if(!file.isOpen()) return false;
  const FXival n=(FXival)data.size();
  const FXbool ok=(file.writeBlock(data.data(),n)==n);
  file.close();
  return ok;
  }


std::string hexColor(FXColor color){
  char buf[16];
  snprintf(buf,sizeof(buf),"#%02x%02x%02x",FXREDVAL(color),FXGREENVAL(color),FXBLUEVAL(color));
  return std::string(buf);
  }


std::string xmlEscape(const FXString& text){
  std::string out;
  for(FXint i=0; i<text.length(); i++){
    const FXchar c=text[i];
    if(c=='&') out+="&amp;";
    else if(c=='<') out+="&lt;";
    else if(c=='>') out+="&gt;";
    else if(c=='"') out+="&quot;";
    else out+=c;
    }
  return out;
  }


std::string svgDocument(const Scene& scene){
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out<<std::fixed<<std::setprecision(2);
  out<<"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  out<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<scene.width<<"\" height=\""<<scene.height<<"\" viewBox=\"0 0 "<<scene.width<<" "<<scene.height<<"\">\n";
  out<<"<defs>\n";
  for(FXuval i=0; i<scene.clips.size(); i++){
    const FXRectangle& c=scene.clips[i];
    out<<"<clipPath id=\"clip"<<i<<"\"><rect x=\""<<c.x<<"\" y=\""<<c.y<<"\" width=\""<<c.w<<"\" height=\""<<c.h<<"\"/></clipPath>\n";
    }
  out<<"</defs>\n";
  const FXint fontsize=(FXint)(scene.font->getFontHeight()*0.8);
  for(FXuval i=0; i<scene.items.size(); i++){
    const Item& item=scene.items[i];
    if(item.kind==EXPORT_FILL){
      out<<"<rect x=\""<<item.x<<"\" y=\""<<item.y<<"\" width=\""<<item.w<<"\" height=\""<<item.h<<"\" fill=\""<<hexColor(item.color)<<"\"/>\n";
      }
    else if(item.kind==EXPORT_LINES){
      out<<"<polyline fill=\"none\" stroke=\""<<hexColor(item.color)<<"\" stroke-width=\""<<item.weight<<"\" stroke-linejoin=\"round\"";
      if(item.clip>=0) out<<" clip-path=\"url(#clip"<<item.clip<<")\"";
      out<<" points=\"";
      for(FXuval k=0; k<item.points.size(); k++){
        if(k) out<<' ';
        out<<item.points[k].x<<','<<item.points[k].y;
        }
      out<<"\"/>\n";
      }
    else{
      const char* anchor=(item.anchor==EXPORT_END) ? "end" : (item.anchor==EXPORT_MIDDLE) ? "middle" : "start";
      out<<"<text x=\""<<item.x<<"\" y=\""<<item.y<<"\" fill=\""<<hexColor(item.color)<<"\" font-family=\"sans-serif\" font-size=\""<<fontsize<<"\" text-anchor=\""<<anchor<<"\">"<<xmlEscape(item.text)<<"</text>\n";
      }
    }
  out<<"</svg>\n";
  return out.str();
  }


std::string csvField(const FXString& text){
  std::string out;
  FXbool quote=false;
  for(FXint i=0; i<text.length(); i++){
    const FXchar c=text[i];
    if(c==',' || c=='"' || c=='\n' || c=='\r') quote=true;
    }
  if(!quote) return std::string(text.text());
  out+='"';
  for(FXint i=0; i<text.length(); i++){
    if(text[i]=='"') out+='"';
    out+=text[i];
    }
  out+='"';
  return out;
  }

}


static FXbool renderSvg(const std::vector<FX2DPlot*>& plots,std::string& data){
  Scene scene;
  if(!buildScene(plots,scene)) return false;
  data=svgDocument(scene);
  return true;
  }


static FXbool renderPng(const std::vector<FX2DPlot*>& plots,FXbool dib,std::string& data){
  Scene scene;
  if(!buildScene(plots,scene)) return false;
  FXPNGImage image(plots[0]->getApp(),nullptr,IMAGE_KEEP|IMAGE_OWNED,scene.width,scene.height);
  image.create();
  {
    FXDCWindow dc(&image);
    dc.setFont(scene.font);
    for(FXuval i=0; i<scene.items.size(); i++){
      const Item& item=scene.items[i];
      if(item.clip>=0) dc.setClipRectangle(scene.clips[item.clip]);
      else dc.clearClipRectangle();
      dc.setForeground(item.color);
      if(item.kind==EXPORT_FILL){
        dc.fillRectangle((FXint)item.x,(FXint)item.y,(FXint)item.w,(FXint)item.h);
        }
      else if(item.kind==EXPORT_LINES){
        std::vector<FXPoint> points(item.points.size());
        for(FXuval k=0; k<item.points.size(); k++){
          points[k].x=(FXshort)std::lround(item.points[k].x);
          points[k].y=(FXshort)std::lround(item.points[k].y);
          }
        dc.setLineWidth(item.weight>1 ? item.weight : 0);
        dc.drawLines(points.data(),(FXuint)points.size());
        }
      else{
        FXint x=(FXint)std::lround(item.x);
        if(item.anchor==EXPORT_MIDDLE) x-=scene.font->getTextWidth(item.text)/2;
        else if(item.anchor==EXPORT_END) x-=scene.font->getTextWidth(item.text);
        dc.drawText(x,(FXint)std::lround(item.y),item.text);
        }
      }
    }
  image.restore();
  FXColor* pixels=image.getData();
  if(!pixels) return false;
  for(FXint i=0; i<scene.width*scene.height; i++) pixels[i]|=0xff000000;
  if(dib){                                      // Bottom-up 24 bit BITMAPINFOHEADER + pixels (CF_DIB)
    const size_t stride=((size_t)scene.width*3+3)&~(size_t)3;
    const size_t imageSize=stride*(size_t)scene.height;
    data.assign(40+imageSize,'\0');
    auto put32=[&data](size_t at,unsigned long value){
      for(int b=0; b<4; b++) data[at+b]=(char)((value>>(8*b))&0xff);
      };
    put32(0,40);
    put32(4,(unsigned long)scene.width);
    put32(8,(unsigned long)scene.height);
    data[12]=1;                                 // planes
    data[14]=24;                                // bits per pixel
    put32(20,(unsigned long)imageSize);
    for(FXint y=0; y<scene.height; y++){
      const FXColor* source=pixels+(size_t)(scene.height-1-y)*(size_t)scene.width;
      char* row=&data[40+(size_t)y*stride];
      for(FXint x=0; x<scene.width; x++){
        row[3*x+0]=(char)FXBLUEVAL(source[x]);
        row[3*x+1]=(char)FXGREENVAL(source[x]);
        row[3*x+2]=(char)FXREDVAL(source[x]);
        }
      }
    return true;
    }
  FXMemoryStream store;
  store.open(FXStreamSave,nullptr,0);
  const FXbool ok=fxsavePNG(store,pixels,scene.width,scene.height);
  FXuchar* buffer=nullptr;
  FXuval length=0;
  store.takeBuffer(buffer,length);
  store.close();
  if(ok && buffer) data.assign((const char*)buffer,(size_t)length);
  freeElms(buffer);
  return ok && !data.empty();
  }


static FXbool renderCsv(const std::vector<FX2DPlot*>& plots,std::string& data){
  std::vector<const FXCurve*> curves;
  const FX2DPlot* base=nullptr;
  for(FXuval i=0; i<plots.size(); i++){
    for(FXint k=0; k<plots[i]->numCurves(); k++){
      const FXCurve* curve=plots[i]->getCurve(k);
      if(!curve->isVisible() || !curve->getXData() || !curve->getYData()) continue;
      if(!base) base=plots[i];
      curves.push_back(curve);
      }
    }
  if(curves.empty()) return false;

  // All series of a document share one X column, rows are aligned by index
  const FXData* xd=curves[0]->getXData();
  FXint n=xd->no();
  for(FXuval k=0; k<curves.size(); k++) n=FXMIN(n,curves[k]->getYData()->no());
  const FXAxis* xaxis=base->getAxis(FX2DChart::XLO);
  const FXdouble xlo=xaxis->getAxisRangeMin();
  const FXdouble xhi=xaxis->getAxisRangeMax();

  std::ostringstream out;
  out.imbue(std::locale::classic());
  out<<std::setprecision(12);
  out<<csvField(xaxis->getLabel().empty() ? FXString("x") : xaxis->getLabel());
  for(FXuval k=0; k<curves.size(); k++) out<<','<<csvField(curves[k]->getLabel());
  out<<'\n';
  for(FXint i=0; i<n; i++){
    const FXdouble x=xd->get(i);
    if(x<xlo || x>xhi) continue;
    out<<x;
    for(FXuval k=0; k<curves.size(); k++){
      const FXdouble y=curves[k]->getYData()->get(i)*curves[k]->getScale()+curves[k]->getOffset();
      out<<',';
      if(std::isfinite(y)) out<<y;
      }
    out<<'\n';
    }
  data=out.str();
  return true;
  }


FXbool renderChart(const std::vector<FX2DPlot*>& plots,ChartExportFormat format,std::string& data){
  data.clear();
  switch(format){
    case CHART_EXPORT_SVG: return renderSvg(plots,data);
    case CHART_EXPORT_PNG: return renderPng(plots,false,data);
    case CHART_EXPORT_DIB: return renderPng(plots,true,data);
    case CHART_EXPORT_CSV: return renderCsv(plots,data);
    }
  return false;
  }


FXbool exportChart(const std::vector<FX2DPlot*>& plots,ChartExportFormat format,const FXString& filename){
  std::string data;
  if(!renderChart(plots,format,data)) return false;
  return writeText(filename,data);
  }

}
