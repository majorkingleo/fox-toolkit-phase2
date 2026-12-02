#include "ChartDemoUtils.h"
#include <algorithm>
#include <cstring>

namespace FXCHARTDEMO {

using namespace FX;
using namespace FXCHART;


FXString chartHash(const FXString& text){
  FXulong hash=14695981039346656037ULL;
  for(FXint i=0; i<text.length(); i++){
    hash^=(FXuchar)text[i];
    hash*=1099511628211ULL;
    }
  return FXString::value(hash,16);
  }


FXString chartColumnKey(const FXCHART::CSVTable& table,FXint column){
  FXint occurrence=0;
  for(FXint i=0; i<column; i++){
    if(table.columns[i].numeric && table.columns[i].name==table.columns[column].name && table.columns[i].timestamp==table.columns[column].timestamp) occurrence++;
    }
  return table.columns[column].name+"|"+(table.columns[column].timestamp?"T":"N")+"|"+FXString::value(occurrence);
  }


FXString chartSchemaKey(const std::vector<FXString>& keys){
  std::vector<FXString> sorted=keys;
  FXString signature;
  std::sort(sorted.begin(),sorted.end());
  for(FXuval i=0; i<sorted.size(); i++) signature+=FXString::value(sorted[i].length())+":"+sorted[i]+";";
  return "Schema-"+chartHash(signature);
  }


FXulong chartDataBufferBytes(const FXCHART::CSVTable& table){
  FXulong bytes=0;
  for(FXuval i=0; i<table.columns.size(); i++){
    bytes+=(FXulong)table.columns[i].values.capacity()*sizeof(FXdouble);
    }
  return bytes;
  }


FXString chartMemorySize(FXulong bytes){
  if(bytes>=1024ULL*1024ULL*1024ULL) return FXString::value("%.1f GB",FXdouble(bytes)/(1024.0*1024.0*1024.0));
  if(bytes>=1024ULL*1024ULL) return FXString::value("%.1f MB",FXdouble(bytes)/(1024.0*1024.0));
  if(bytes>=1024ULL) return FXString::value("%.1f KB",FXdouble(bytes)/1024.0);
  return FXString::value("%llu B",(unsigned long long)bytes);
  }


// Fonts made so far; they are shared and live until clearChartFonts()
struct ChartFontEntry {
  FXFontDesc desc;
  FXint      angle;
  FXint      dpi;
  FXFont*    font;
  };

static std::vector<ChartFontEntry> chartfonts;


FXFont* makeChartFont(FXApp* app,const FXFontDesc& desc,FXint angle,FXint dpi,FXdouble scale){
  FXFontDesc scaled=desc;
  scaled.size=FXint(FXdouble(desc.size)*(scale/(FXdouble(dpi)/96.0))+0.5);
  for(FXuval i=0; i<chartfonts.size(); i++){
    const ChartFontEntry& e=chartfonts[i];
    if(e.angle==angle && e.dpi==dpi && e.desc.size==scaled.size && e.desc.weight==scaled.weight && e.desc.slant==scaled.slant && e.desc.setwidth==scaled.setwidth && e.desc.encoding==scaled.encoding && e.desc.flags==scaled.flags && strcmp(e.desc.face,scaled.face)==0) return e.font;
    }
  FXFont* font=new FXFont(app,scaled);
  if(angle) font->setAngle(angle);
  font->setResolution(dpi);
  font->create();
  ChartFontEntry entry;
  entry.desc=scaled;
  entry.angle=angle;
  entry.dpi=dpi;
  entry.font=font;
  chartfonts.push_back(entry);
  return font;
  }


void releaseChartFont(FXFont* font){
  if(!font) return;
  for(FXuval i=0; i<chartfonts.size(); i++){
    if(chartfonts[i].font==font) return;
    }
  delete font;
  }


void clearChartFonts(){
  for(FXuval i=0; i<chartfonts.size(); i++) delete chartfonts[i].font;
  chartfonts.clear();
  }


FXString displayFileName(const FXString& filename){
  FXint start=0;
  for(FXint i=0; i<filename.length(); i++){
    if(filename[i]=='/' || filename[i]=='\\') start=i+1;
    }
  return filename.mid(start,filename.length()-start);
  }


void scaleChartLayout(FXWindow* window,FXdouble factor){
  FXPacker* packer=dynamic_cast<FXPacker*>(window);
  if(packer){
    packer->setPadLeft((FXint)(packer->getPadLeft()*factor+0.5));
    packer->setPadRight((FXint)(packer->getPadRight()*factor+0.5));
    packer->setPadTop((FXint)(packer->getPadTop()*factor+0.5));
    packer->setPadBottom((FXint)(packer->getPadBottom()*factor+0.5));
    packer->setHSpacing((FXint)(packer->getHSpacing()*factor+0.5));
    packer->setVSpacing((FXint)(packer->getVSpacing()*factor+0.5));
    }
  FXTopWindow* top=dynamic_cast<FXTopWindow*>(window);
  if(top){
    top->setPadLeft((FXint)(top->getPadLeft()*factor+0.5));
    top->setPadRight((FXint)(top->getPadRight()*factor+0.5));
    top->setPadTop((FXint)(top->getPadTop()*factor+0.5));
    top->setPadBottom((FXint)(top->getPadBottom()*factor+0.5));
    top->setHSpacing((FXint)(top->getHSpacing()*factor+0.5));
    top->setVSpacing((FXint)(top->getVSpacing()*factor+0.5));
    }
  for(FXWindow* child=window->getFirst(); child; child=child->getNext()) scaleChartLayout(child,factor);
  }

}
