/********************************************************************************
*                                                                               *
*                           L C A R S   F r a m e                               *
*                                                                               *
*********************************************************************************
* Copyright (C) 2026 by Martin Oberzalek.  All Rights Reserved.                 *
*********************************************************************************
* This program is free software: you can redistribute it and/or modify          *
* it under the terms of the GNU General Public License as published by          *
* the Free Software Foundation, either version 3 of the License, or             *
* (at your option) any later version.                                           *
********************************************************************************/
#include "fx.h"
#include <time.h>
#include <map>
#include <vector>
#include "LcarsFrame.h"
#include "TerminalTabBar.h"
#include "LcarsPalette.h"
#include "LcarsButton.h"

using namespace FX;

/*******************************************************************************/

namespace FX {

#define LCARS_HEADER   40
#define LCARS_FOOTER   28
#define LCARS_LEFT     72
#define LCARS_RIGHT    40
#define LCARS_CORNER   40
#define LCARS_GAP      3

FXDEFMAP(LcarsFrame) LcarsFrameMap[]={
  FXMAPFUNC(SEL_PAINT,0,LcarsFrame::onPaint),
  FXMAPFUNC(SEL_LEFTBUTTONPRESS,0,LcarsFrame::onLeftBtnPress),
  FXMAPFUNC(SEL_LEFTBUTTONRELEASE,0,LcarsFrame::onLeftBtnRelease),
  FXMAPFUNC(SEL_MOTION,0,LcarsFrame::onMotion),
  FXMAPFUNC(SEL_LEAVE,0,LcarsFrame::onLeave),
  FXMAPFUNC(SEL_DOUBLECLICKED,0,LcarsFrame::onDoubleClick),
  FXMAPFUNC(SEL_RIGHTBUTTONPRESS,0,LcarsFrame::onRightBtnPress),
  FXMAPFUNC(SEL_TIMEOUT,LcarsFrame::ID_TICK,LcarsFrame::onTick),
  FXMAPFUNC(SEL_TIMEOUT,LcarsFrame::ID_HOVERCHECK,LcarsFrame::onHoverCheck),
  };

FXIMPLEMENT(LcarsFrame,FXComposite,LcarsFrameMap,ARRAYNUMBER(LcarsFrameMap))


// Construct the outer frame
LcarsFrame::LcarsFrame(FXComposite* p,FXuint opts,FXint x,FXint y,FXint w,FXint h):FXComposite(p,opts,x,y,w,h){
  content=nullptr;
  profile=FXString::null;
  headerTitle=FXString::null;
  historyTime=0;
  tabCount=0;
  lcars=false;
  hoverButton=0;
  pressedButton=0;
  dragging=false;
  resizing=false;
  dragx=0;
  dragy=0;
  resizeEdge=0;
  resizeX=0;
  resizeY=0;
  resizeW=0;
  resizeH=0;
  railProfile=nullptr;
  railMenu=nullptr;
  railHome=nullptr;
  tabBar=nullptr;
  railTarget=nullptr;
  railRunSel=0;
  railPopup=nullptr;
  railMenuSlot=-1;
  for(FXint i=0; i<LCARS_RAIL_TOTAL_SLOTS; i++) defaultRailEntry(i,railEntries[i]);
  titleFont=nullptr;
  labelFont=nullptr;
  railFont=nullptr;
  titleFontDpi=0;
  leftcount=LCARS_RAIL_SLOTS;
  bottomcount=LCARS_BOTTOM_DEFAULT;
  leftwidth=0;
  flags|=FLAG_ENABLED|FLAG_SHOWN;
  }


namespace {

// Build one table entry; the fields left out stay empty
LcarsRailEntry makeRailEntry(FXint type,const FXchar* label=nullptr,const FXchar* command=nullptr,const FXchar* format=nullptr){
  LcarsRailEntry entry;
  entry.type=type;
  if(label) entry.label=label;
  if(command) entry.command=command;
  if(format) entry.format=format;
  return entry;
  }


// Default rail entries keyed by slot, built once.  Slots that are missing from
// the table stay blank labels the shell scan can fill
const std::map<FXint,LcarsRailEntry>& getDefaultRailTable(){
  static std::map<FXint,LcarsRailEntry> table;
  if(table.empty()){
    // Mandatory top-left corner of the header; rescans the shells and resets
    // the left rail buttons to them
    table[LCARS_RAIL_HEADER_SLOT]=makeRailEntry(LCARS_RAIL_RESET);
    // Right rail block below the profile and menu buttons
    table[LCARS_RAIL_RIGHT_SLOT]=makeRailEntry(LCARS_RAIL_LABEL,"SUBSYSTEM");
    // Left rail slot 0 launches a system monitor
#if !defined(WIN32)
    table[0]=makeRailEntry(LCARS_RAIL_COMMAND,"SYS STAT","top");
#endif
    // Bottom rail: caption, stardate and plain time, footer widgets
    table[LCARS_RAIL_SLOTS+0]=makeRailEntry(LCARS_RAIL_LABEL,"LCARS // FOXTERM");
    table[LCARS_RAIL_SLOTS+1]=makeRailEntry(LCARS_RAIL_CLOCK,"DATE",nullptr,"STARDATE %Q");
    table[LCARS_RAIL_SLOTS+2]=makeRailEntry(LCARS_RAIL_CLOCK,"DATE");
    table[LCARS_RAIL_SLOTS+3]=makeRailEntry(LCARS_RAIL_FOOTER);
    //table[LCARS_RAIL_SLOTS+4]=makeRailEntry(LCARS_RAIL_FOOTER,"FOOTER");
    }
  return table;
  }

}


// Default rails: decorative captions and clocks on the left, live figures and
// access captions on the bottom
void LcarsFrame::defaultRailEntry(FXint slot,LcarsRailEntry& entry){
  entry=LcarsRailEntry();
  if(slot<0 || slot>=LCARS_RAIL_TOTAL_SLOTS) return;
  const std::map<FXint,LcarsRailEntry>& table=getDefaultRailTable();
  std::map<FXint,LcarsRailEntry>::const_iterator it=table.find(slot);
  if(it!=table.end()) entry=it->second;
  }


// Join two path fragments without duplicating the separator
static FXString joinPath(const FXString& dir,const FXString& name){
  FXString result=dir;
  if(!result.empty() && !ISPATHSEP(result[result.length()-1])) result+=PATHSEPSTRING;
  result+=name;
  return result;
  }


// Locate a file in the bundled font directory
FXString LcarsFrame::findFontFile(const FXString& relative){
  const FXchar* env=getenv("FOXTERM_FONT_DIR");
  FXString exe=FXSystem::getExecFilename();
  FXString dir=exe.empty() ? FXString::null : FXPath::directory(exe);
  FXString candidates[10];
  FXint count=0;
  if(env && env[0]){
    candidates[count++]=joinPath(FXString(env),relative);
    candidates[count++]=joinPath(joinPath(FXString(env),"fonts"),relative);
    }
  if(!dir.empty()){
    candidates[count++]=joinPath(joinPath(dir,"fonts"),relative);
    candidates[count++]=joinPath(joinPath(joinPath(dir,".."),"fonts"),relative);
    candidates[count++]=joinPath(joinPath(joinPath(joinPath(dir,".."),"share"),"foxterm"),joinPath("fonts",relative));
    }
  candidates[count++]=joinPath(joinPath("/usr/local/share/foxterm","fonts"),relative);
  candidates[count++]=joinPath(joinPath("/usr/share/foxterm","fonts"),relative);
  for(FXint i=0; i<count; i++){
    if(FXStat::isFile(candidates[i])) return candidates[i];
    }
  return FXString::null;
  }


// Locate Antonio in the bundled font directory
static FXString findLcarsTitleFontFile(){
  return LcarsFrame::findFontFile(joinPath("Antonio","Antonio[wght].ttf"));
  }


// Register the bundled Antonio font once for this process
static FXbool ensureLcarsTitleFontLoaded(){
  static FXbool tried=false;
  static FXbool loaded=false;
  if(!tried){
    tried=true;
    FXString file=findLcarsTitleFontFile();
    if(!file.empty()) loaded=FXFont::addFontFile(file);
    }
  return loaded;
  }


// Create an Antonio font scaled relative to the UI font, with a 10pt base
// floor so the LCARS chrome keeps the Wayland/X11 size on 9pt Windows fonts;
// null when missing
FXFont* LcarsFrame::makeAntonio(FXint num,FXint den,FXuint weight,FXint angle){
  if(!ensureLcarsTitleFontLoaded()) return nullptr;
  FXFont *base=getApp()->getRoleFont(FONT_UI,getWindowDPI());
  if(!base) return nullptr;
  FXFontDesc desc=base->getFontDesc();
  fxstrlcpy(desc.face,"Antonio",sizeof(desc.face));
  desc.size=(FXushort)(FXMAX((FXint)desc.size,100)*num/den);
  desc.weight=(FXushort)weight;
  desc.flags=(desc.flags&~(FXFont::Mono|FXFont::Cell|FXFont::Fixed))|FXFont::Swiss|FXFont::Scalable;
  FXFont *font=new FXFont(getApp(),desc);
  // Realize the face for the monitor this window is on, not the system DPI
  font->setResolution(base->getResolution());
  if(angle) font->setAngle(angle);
  try{
    font->create();
    }
  catch(const FXException&){
    delete font;
    return nullptr;
    }
  FXString matched=FXString(font->getActualFontDesc().face).before('[').trimEnd();
  if(FXString::comparecase(matched.text(),"Antonio")!=0){
    font->destroy();
    delete font;
    return nullptr;
    }
  return font;
  }


// Drop both Antonio fonts
void LcarsFrame::releaseFonts(){
  if(railProfile) ((LcarsPillMenuButton*)railProfile)->setRailFont(nullptr);
  if(railMenu) ((LcarsPillMenuButton*)railMenu)->setRailFont(nullptr);
  if(tabBar) tabBar->setTitleFont(nullptr);
  if(titleFont){ titleFont->destroy(); delete titleFont; titleFont=nullptr; }
  if(labelFont){ labelFont->destroy(); delete labelFont; labelFont=nullptr; }
  if(railFont){ railFont->destroy(); delete railFont; railFont=nullptr; }
  titleFontDpi=0;
  }


// Large Antonio font for header text, rebuilt when the monitor DPI changes
FXFont* LcarsFrame::getTitleFont(){
  FXint dpivalue=getWindowDPI();
  if(titleFontDpi!=dpivalue) releaseFonts();
  titleFontDpi=dpivalue;
  if(!titleFont){
    titleFont=makeAntonio(17,10,FXFont::Bold);
    if(tabBar) tabBar->setTitleFont(titleFont);
    }
  return titleFont;
  }


// Small Antonio font for rail and footer labels
FXFont* LcarsFrame::getLabelFont(){
  FXint dpivalue=getWindowDPI();
  if(titleFontDpi!=dpivalue) releaseFonts();
  titleFontDpi=dpivalue;
  if(!labelFont) labelFont=makeAntonio(11,10,FXFont::Normal);
  return labelFont;
  }


// Small Antonio font rotated for vertical right rail text
FXFont* LcarsFrame::getRailFont(){
  FXint dpivalue=getWindowDPI();
  if(titleFontDpi!=dpivalue) releaseFonts();
  titleFontDpi=dpivalue;
  if(!railFont){
    railFont=makeAntonio(11,10,FXFont::Normal,-90*64);
    if(railProfile) ((LcarsPillMenuButton*)railProfile)->setRailFont(railFont);
    if(railMenu) ((LcarsPillMenuButton*)railMenu)->setRailFont(railFont);
    }
  return railFont;
  }


// Re-apply theme; the Antonio fonts follow the new UI font size
void LcarsFrame::applyTheme(FXTheme* theme){
  FXComposite::applyTheme(theme);
  releaseFonts();
  }


// Scale a logical length for the frame's monitor
FXint LcarsFrame::sc(FXint value) const {
  return FXMAX(1,(FXint)(value*getDisplayScale()+0.5));
  }


FXint LcarsFrame::headerHeight() const { return sc(LCARS_HEADER); }
FXint LcarsFrame::footerHeight() const { return sc(LCARS_FOOTER); }


// Width of the left rail: never narrower than the default, and wide enough
// that the longest word of a left caption, command, label or clock fits
FXint LcarsFrame::leftRailWidth(){
  if(leftwidth>0) return sc(leftwidth);
  FXint railwidth=sc(LCARS_LEFT);
  FXFont *font=getLabelFont();
  if(!font) font=getApp()->getRoleFont(FONT_UI,getWindowDPI());
  if(!font) return railwidth;
  FXint padding=sc(8)+sc(3);
  FXint count=FXMIN(leftcount,LCARS_RAIL_SLOTS);
  for(FXint i=0; i<=count; i++){
    FXString cap=railCaption(i==count ? LCARS_RAIL_HEADER_SLOT : i);
    FXint n=cap.length();
    FXint pos=0;
    while(pos<n){
      while(pos<n && Ascii::isSpace(cap[pos])) pos++;
      FXint start=pos;
      while(pos<n && !Ascii::isSpace(cap[pos])) pos++;
      if(pos>start){
        FXint wordw=font->getTextWidth(cap.mid(start,pos-start));
        if(wordw+padding>railwidth) railwidth=wordw+padding;
        }
      }
    }
  return railwidth;
  }


FXint LcarsFrame::rightRailWidth() const { return sc(LCARS_RIGHT); }


// The right rail stacks, below the header cap: minimize, maximize, close and
// the slots of the profile and menu buttons (4 and 5)
FXbool LcarsFrame::buttonBounds(FXint which,FXint& x,FXint& y,FXint& w,FXint& h){
  if(which>=101 && which<101+LCARS_RAIL_SLOTS){
    static const FXint slotweights[LCARS_RAIL_SLOTS]={12,8,9,8,9,8,9,10,10};
    FXint total=0;
    FXint span=height-headerHeight()-footerHeight();
    FXint top=headerHeight();
    FXint gap=sc(3);
    if(!lcars || width<=0 || height<=0) return false;
    FXint count=FXMAX(1,FXMIN(leftcount,LCARS_RAIL_SLOTS));
    if(which-101>=count) return false;
    for(FXint k=0; k<count; k++) total+=slotweights[k];
    for(FXint k=0; k<count; k++){
      FXint seg=FXMAX(sc(12),span*slotweights[k]/FXMAX(1,total));
      if(k==count-1) seg=FXMAX(sc(12),height-footerHeight()-top);
      if(k==which-101){
        x=0;
        w=leftRailWidth();
        y=top;
        h=seg-gap;
        return true;
        }
      top+=seg;
      }
    return false;
    }
  if(which==301){
    if(!lcars || width<=0 || height<=0) return false;
    x=0;
    y=0;
    w=leftRailWidth();
    h=headerHeight()-sc(3);
    return w>0 && h>0;
    }
  if(which>=201 && which<201+LCARS_BOTTOM_SLOTS){
    if(!lcars || width<=0 || height<=0) return false;
    FXint count=FXMAX(1,FXMIN(bottomcount,LCARS_BOTTOM_SLOTS));
    if(which-201>=count) return false;
    FXFont *font=getLabelFont();
    if(!font) font=getApp()->getRoleFont(FONT_UI,getWindowDPI());
    FXint fh=footerHeight();
    FXint lw=leftRailWidth();
    FXint corner=sc(LCARS_CORNER);
    FXint gap=sc(3);
    FXint firstw=font ? FXMAX(lw,font->getTextWidth(railCaption(LCARS_RAIL_SLOTS))+corner+sc(16)) : FXMAX(lw,sc(140));
    FXint widths[LCARS_BOTTOM_SLOTS]={firstw,sc(90),sc(150),sc(140),0};
    // Keep the date and time block wide enough for the current clock text
    if(font && railEntries[LCARS_RAIL_SLOTS+1].type==LCARS_RAIL_CLOCK){
      FXint clockw=font->getTextWidth(railCaption(LCARS_RAIL_SLOTS+1))+sc(20);
      if(clockw>widths[1]) widths[1]=clockw;
      }
    FXint left=0;
    for(FXint i=0; i<count; i++){
      FXint ww=(i==count-1) ? width-left : widths[i];
      if(ww<=0 || left>=width) return false;
      if(left+ww>width) ww=width-left;
      if(i==which-201){
        x=left;
        y=height-fh+gap;
        w=ww-((i==count-1)?0:gap);
        h=fh-gap;
        return w>0 && h>0;
        }
      left+=ww;
      }
    return false;
    }
  if(which==401){
    FXint px,py,pw,ph;
    if(!lcars || width<=0 || height<=0) return false;
    if(!buttonBounds(railProfile ? 5 : 4,px,py,pw,ph)) return false;
    FXint decoStart=py+ph+sc(3);
    FXint decoEnd=height-footerHeight();
    FXint decoSpan=decoEnd+sc(3)-decoStart;
    if(decoSpan<sc(20)) return false;
    x=width-rightRailWidth();
    y=decoStart;
    w=rightRailWidth();
    h=decoSpan-sc(3);
    return w>0 && h>0;
    }
  if(!lcars || width<=0 || height<=0 || which<1 || which>5) return false;
  FXint weights[5]={52,52,92,142,100};
  FXint total=0;
  for(FXint k=0; k<5; k++) total+=sc(weights[k]);
  FXint span=height-headerHeight()-footerHeight();
  FXint top=headerHeight();
  FXint scale=FXMIN(100,FXMAX(40,span*100/FXMAX(1,total)));
  for(FXint i=1; i<=5; i++){
    FXint bh=sc(weights[i-1])*scale/100;
    if(i==which){
      x=width-rightRailWidth();
      w=rightRailWidth();
      y=top;
      h=bh-sc(3);
      return true;
      }
    top+=bh;
    }
  return false;
  }


FXint LcarsFrame::buttonAt(FXint x,FXint y){
  FXint bx,by,bw,bh;
  for(FXint which=1; which<=3; which++){
    if(buttonBounds(which,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh) return which;
    }
  if(buttonBounds(301,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh) return 301;
  if(buttonBounds(401,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh) return 401;
  for(FXint which=101; which<101+LCARS_RAIL_SLOTS; which++){
    if(buttonBounds(which,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh) return which;
    }
  for(FXint which=201; which<201+LCARS_BOTTOM_SLOTS; which++){
    if(buttonBounds(which,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh) return which;
    }
  return 0;
  }


// Resize border around the outer frame; returns an FXTopWindow edge mask.
// The corners use a larger hit zone than the straight edges because the
// rounded outer shape clips away the very corner pixels in LCARS mode.
FXint LcarsFrame::edgeAt(FXint x,FXint y) {
  FXint border=sc(5);
  FXint corner=FXMAX(border,sc(LCARS_CORNER)/2);
  FXint edge=0;
  if(!lcars || width<=0 || height<=0) return 0;
  if(y<border && y<headerHeight()/2) edge|=FXTopWindow::RESIZE_EDGE_TOP;
  if(y>=height-border && y>height-footerHeight()/2) edge|=FXTopWindow::RESIZE_EDGE_BOTTOM;
  if(x<border && x<leftRailWidth()/2) edge|=FXTopWindow::RESIZE_EDGE_LEFT;
  if(x>=width-border && x>width-rightRailWidth()/2) edge|=FXTopWindow::RESIZE_EDGE_RIGHT;
  if(x<corner && y<corner) edge|=FXTopWindow::RESIZE_EDGE_TOP|FXTopWindow::RESIZE_EDGE_LEFT;
  if(x>=width-corner && y<corner) edge|=FXTopWindow::RESIZE_EDGE_TOP|FXTopWindow::RESIZE_EDGE_RIGHT;
  if(x<corner && y>=height-corner) edge|=FXTopWindow::RESIZE_EDGE_BOTTOM|FXTopWindow::RESIZE_EDGE_LEFT;
  if(x>=width-corner && y>=height-corner) edge|=FXTopWindow::RESIZE_EDGE_BOTTOM|FXTopWindow::RESIZE_EDGE_RIGHT;
  return edge;
  }


// Pick the resize cursor matching an edge mask
static FXDefaultCursor resizeCursor(FXint edge){
  FXbool left=(edge&FXTopWindow::RESIZE_EDGE_LEFT)!=0;
  FXbool right=(edge&FXTopWindow::RESIZE_EDGE_RIGHT)!=0;
  FXbool top=(edge&FXTopWindow::RESIZE_EDGE_TOP)!=0;
  FXbool bottom=(edge&FXTopWindow::RESIZE_EDGE_BOTTOM)!=0;
  if((left && top) || (right && bottom)) return DEF_DRAGTL_CURSOR;
  if((right && top) || (left && bottom)) return DEF_DRAGTR_CURSOR;
  if(left || right) return DEF_DRAGV_CURSOR;
  if(top || bottom) return DEF_DRAGH_CURSOR;
  return DEF_ARROW_CURSOR;
  }


// Show the resize cursor while the pointer is over a draggable edge or corner
void LcarsFrame::setResizeCursor(FXint edge){
  FXCursor *cursor=getApp()->getDefaultCursor(resizeCursor(edge));
  setDefaultCursor(cursor);
  setDragCursor(cursor);
  }


// Replace one rail entry
void LcarsFrame::setRailEntry(FXint slot,const LcarsRailEntry& entry){
  if(0<=slot && slot<LCARS_RAIL_TOTAL_SLOTS){
    FXint oldwidth=lcars ? leftRailWidth() : 0;
    railEntries[slot]=entry;
    updateClocks();
    if(lcars){
      if(leftRailWidth()!=oldwidth){
        recalc();
        layout();
        }
      update();
      }
    }
  }


// Change the number of visible rail buttons or the left rail width
void LcarsFrame::setLeftCount(FXint count){
  count=FXMAX(1,FXMIN(count,LCARS_RAIL_SLOTS));
  if(leftcount!=count){
    leftcount=count;
    if(lcars){ recalc(); layout(); update(); }
    }
  }


void LcarsFrame::setBottomCount(FXint count){
  count=FXMAX(1,FXMIN(count,LCARS_BOTTOM_SLOTS));
  if(bottomcount!=count){
    bottomcount=count;
    if(lcars){ recalc(); layout(); update(); }
    }
  }


void LcarsFrame::setLeftWidth(FXint width){
  width=FXMAX(0,FXMIN(width,600));
  if(leftwidth!=width){
    leftwidth=width;
    if(lcars){ recalc(); layout(); update(); }
    }
  }


// Set what a click and a right click on a left rail entry do
void LcarsFrame::setRailActions(FXObject* tgt,FXSelector runsel,FXMenuPane* popup){
  railTarget=tgt;
  railRunSel=runsel;
  railPopup=popup;
  }


// Text drawn in a rail entry
FXString LcarsFrame::railCaption(FXint slot) const {
  const LcarsRailEntry& e=railEntries[slot];
  if(e.type==LCARS_RAIL_CLOCK) return railText[slot];
  if(e.type==LCARS_RAIL_FOOTER){
    // The live footer is blank; the history timestamp appears only while
    // the terminal is scrolled back
    return railText[slot];
    }
  if(e.type==LCARS_RAIL_TABS){
    FXString cap;
    cap.format("TAB %d",tabCount);
    return cap;
    }
  if(e.type==LCARS_RAIL_PROFILE){
    FXString cap=profile.empty() ? FXString("DEFAULT") : profile;
    return cap.upper();
    }
  FXString cap=e.label; return cap.upper();
  }


// Star Trek stardate: 1000 units per year, 00000.0 at 1948-01-01 00:00
// local time, rounded to one decimal place so contemporary dates stay positive
static FXString formatStardate(const struct tm& local){
  FXint year=local.tm_year+1900;
  FXbool leap=((year%4)==0 && (year%100)!=0) || (year%400)==0;
  FXint days=leap ? 366 : 365;
  FXint yday=FXCLAMP(0,local.tm_yday,days-1);
  FXlong seconds=(FXlong)yday*86400LL+local.tm_hour*3600LL+local.tm_min*60LL+local.tm_sec;
  FXlong yearseconds=(FXlong)days*86400LL;
  FXlong tenths=(FXlong)(year-1948)*10000LL+(seconds*10000LL+yearseconds/2)/yearseconds;
  const FXchar* sign="";
  if(tenths<0){ sign="-"; tenths=-tenths; }
  FXString result;
  result.format("%s%ld.%ld",sign,(long)(tenths/10),(long)(tenths%10));
  return result;
  }


// Expand the custom %Q stardate token before passing the format to strftime
static FXString expandRailFormat(const FXString& format,const struct tm& local){
  FXString expanded;
  FXint n=format.length();
  for(FXint i=0; i<n; i++){
    if(format[i]=='%' && i+1<n){
      if(format[i+1]=='%'){
        expanded+="%%";
        i++;
        continue;
        }
      if(format[i+1]=='Q'){
        expanded+=formatStardate(local);
        i++;
        continue;
        }
      }
    expanded+=format[i];
    }
  return expanded;
  }


// Format one rail clock entry at the given local time
static FXString formatRailTime(const LcarsRailEntry& entry,const struct tm& local){
  FXString format=entry.format.empty() ? FXString("%c") : entry.format;
  format=expandRailFormat(format,local);
  FXchar buffer[128];
  FXString text;
  if(strftime(buffer,sizeof(buffer),format.text(),&local)>0) text=buffer;
  return text;
  }


// Refresh the cached clock texts; returns true when one changed
FXbool LcarsFrame::updateClocks(){
  FXbool changed=false;
  FXint oldwidth=lcars ? leftRailWidth() : 0;
  time_t now=time(nullptr);
  struct tm nowlocal=*localtime(&now);
  for(FXint i=0; i<LCARS_RAIL_TOTAL_SLOTS; i++){
    if(railEntries[i].type==LCARS_RAIL_CLOCK){
      FXString text=formatRailTime(railEntries[i],nowlocal);
      if(text!=railText[i]){ railText[i]=text; changed=true; }
      }
    else if(railEntries[i].type==LCARS_RAIL_FOOTER){
      FXString text;
      // A transient status message takes precedence over the history time
      if(!footerStatus.empty()){
        text=footerStatus;
        }
      else if(historyTime>0){
        time_t when=(time_t)(historyTime/1000000000LL);
        struct tm local=*localtime(&when);
        text=formatRailTime(railEntries[i],local);
        }
      if(text!=railText[i]){ railText[i]=text; changed=true; }
      }
    else if(!railText[i].empty()){
      railText[i]=FXString::null;
      changed=true;
      }
    }
  if(changed && lcars && leftRailWidth()!=oldwidth){
    recalc();
    layout();
    }
  return changed;
  }


// Show a history row time in the footer clock; 0 shows current time
void LcarsFrame::setHistoryTime(FXTime time){
  if(historyTime!=time){
    historyTime=time;
    if(updateClocks() && lcars) update();
    }
  }


// Show a status message in the FOOTER widget of the bottom rail
void LcarsFrame::setFooterStatus(const FXString& text){
  if(footerStatus!=text){
    footerStatus=text;
    if(updateClocks() && lcars) update();
    }
  }


void LcarsFrame::startClock(){
  updateClocks();
  getApp()->addTimeout(this,ID_TICK,1000000000LL);
  }


void LcarsFrame::stopClock(){
  getApp()->removeTimeout(this,ID_TICK);
  }


// Clock tick: repaint only when a displayed time changed
long LcarsFrame::onTick(FXObject*,FXSelector,void*){
  if(updateClocks() && lcars) update();
  getApp()->addTimeout(this,ID_TICK,1000000000LL);
  return 1;
  }


// Right click on a left or bottom rail entry
long LcarsFrame::onRightBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(!lcars || !railPopup) return 0;
  FXint which=buttonAt(event->win_x,event->win_y);
  FXint slot=-1;
  if(which==301) slot=LCARS_RAIL_HEADER_SLOT;
  else if(which==401) slot=LCARS_RAIL_RIGHT_SLOT;
  else if(which>=101 && which<101+LCARS_RAIL_SLOTS) slot=which-101;
  else if(which>=201 && which<201+LCARS_BOTTOM_SLOTS) slot=LCARS_RAIL_SLOTS+(which-201);
  if(slot>=0){
    railMenuSlot=slot;
    railPopup->popup(nullptr,event->root_x,event->root_y);
    return 1;
    }
  return 0;
  }


// Remember the buttons that live in the rail in LCARS mode
void LcarsFrame::setRailButtons(FXWindow* profilebutton,FXWindow* menubutton,FXComposite* home){
  railProfile=profilebutton;
  railMenu=menubutton;
  railHome=home;
  }


// Remember the tab strip so it can share the LCARS title font
void LcarsFrame::setTabBar(TerminalTabBar* bar){
  tabBar=bar;
  if(tabBar){
    if(lcars) tabBar->setTitleFont(getTitleFont());
    else tabBar->setTitleFont(nullptr);
    }
  }


// Switch the frame skin
void LcarsFrame::setLcars(FXbool on){
  if(lcars!=on){
    lcars=on;
    if(railMenu && railHome){
      LcarsPillMenuButton *pb=(LcarsPillMenuButton*)railProfile;
      LcarsPillMenuButton *mb=(LcarsPillMenuButton*)railMenu;
      if(on){
        if(pb) pb->reparent(this);
        mb->reparent(this);
        }
      else{
        if(pb) pb->reparent(railHome);
        mb->reparent(railHome);
        railHome->recalc();
        }
      if(pb) pb->setRail(on);
      mb->setRail(on);
      if(on){
        FXFont *rf=getRailFont();
        if(pb) pb->setRailFont(rf);
        mb->setRailFont(rf);
        }
      }
    hoverButton=0;
    pressedButton=0;
    dragging=false;
    resizing=false;
    if(on) startClock();
    else stopClock();
    recalc();
    layout();
    update();
    if(getShell()) getShell()->update();
    }
  }


// Build a short title from the last three components of a directory path
static FXString shortDirectoryTitle(const FXString& path){
  FXString parts[3];
  FXint count=0;
  FXint i=path.length();
  while(i>0 && count<3){
    while(i>0 && (path[i-1]=='/' || path[i-1]=='\\')) i--;
    if(i<=0) break;
    FXint end=i;
    while(i>0 && path[i-1]!='/' && path[i-1]!='\\') i--;
    if(end>i){
      if(count<3) parts[count++]=path.mid(i,end-i);
      }
    }
  if(count==0) return path.empty() ? FXString("/") : path;
  FXString result;
  for(FXint n=count; n>0; n--){
    if(!result.empty()) result+=" // ";
    result+=parts[n-1];
    }
  result.upper();
  return result;
  }


// Set the header title directly
void LcarsFrame::setHeaderTitle(const FXString& title){
  if(headerTitle!=title){
    headerTitle=title;
    if(lcars) update();
    }
  }


// Set the header title from the active working directory
void LcarsFrame::setDirectory(const FXString& path){
  setHeaderTitle(shortDirectoryTitle(path));
  }


// Set the profile name drawn in the header
void LcarsFrame::setProfileName(const FXString& name){
  if(profile!=name){
    FXint oldwidth=lcars ? leftRailWidth() : 0;
    profile=name;
    if(lcars){
      if(leftRailWidth()!=oldwidth){
        recalc();
        layout();
        }
      update();
      }
    }
  }


// Set the number of open tabs drawn in the footer
void LcarsFrame::setTabCount(FXint count){
  if(tabCount!=count){
    FXint oldwidth=lcars ? leftRailWidth() : 0;
    tabCount=count;
    if(lcars){
      if(leftRailWidth()!=oldwidth){
        recalc();
        layout();
        }
      update();
      }
    }
  }


// Create the frame and lay out its content
void LcarsFrame::create(){
  FXComposite::create();
  layout();
  }


// Place the content inside the cutout in LCARS mode, or fill the window
void LcarsFrame::layout(){
  FXWindow *shell=getShell();
  if(!lcars){
    if(content && content->shown()){
      content->position(0,0,width,height);
      content->layout();
      }
    if(shell) shell->setCornerRadius(0);
    flags&=~FLAG_DIRTY;
    return;
    }
  FXint left=leftRailWidth();
  FXint right=rightRailWidth();
  FXint top=headerHeight();
  FXint bottom=footerHeight();
  FXint gap=sc(LCARS_GAP);
  FXint cx=left+gap;
  FXint cy=top+gap;
  FXint cw=FXMAX(1,width-cx-right-gap);
  FXint ch=FXMAX(1,height-cy-bottom-gap);
  if(content && content->shown()){
    content->position(cx,cy,cw,ch);
    content->layout();
    }
  FXint bx,by,bw,bh;
  if(railProfile && buttonBounds(4,bx,by,bw,bh)){
    railProfile->position(bx,by,bw,bh);
    railProfile->show();
    }
  if(railMenu && buttonBounds(railProfile ? 5 : 4,bx,by,bw,bh)){
    railMenu->position(bx,by,bw,bh);
    railMenu->show();
    }
  if(shell) shell->setCornerRadius(sc(LCARS_CORNER),0,0,width,height);
  flags&=~FLAG_DIRTY;
  }


// Draw a block whose corners are individually rounded (radius 0 = square).
// The corner squares are cleared to black first so elbows read as cut-outs.
void LcarsFrame::drawBlock(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXColor face,FXint tl,FXint tr,FXint br,FXint bl){
  if(w<=0 || h<=0) return;
  FXint maxr=FXMIN(w,h)/2;
  FXint radii[4]={tl,tr,br,bl};
  FXint big=0;
  for(FXint i=0; i<4; i++){
    radii[i]=FXMIN(radii[i],maxr);
    big=FXMAX(big,radii[i]);
    }
  dc.setForeground(face);
  dc.fillRectangle(x,y,w,h);
  if(big<=0) return;
  FXRectangle old=dc.getClipRectangle();
  for(FXint i=0; i<4; i++){
    FXint r=radii[i];
    if(r<=0) continue;
    FXint cx=(i==0||i==3) ? x : x+w-r;
    FXint cy=(i==0||i==1) ? y : y+h-r;
    dc.setClipRectangle(old*FXRectangle((FXshort)cx,(FXshort)cy,(FXshort)r,(FXshort)r));
    dc.setForeground(Lcars::black());
    dc.fillRectangle(cx,cy,r,r);
    getApp()->getStyle()->drawRoundedRectangle(dc,x,y,w,h,r,face,face,0);
    }
  dc.setClipRectangle(old);
  }


// Draw one rounded pill or bar
void LcarsFrame::drawPill(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXint radius,FXColor face,FXint pad){
  if(w<=0 || h<=0) return;
  FXint r=FXMIN(radius,FXMIN(w,h)/2);
  getApp()->getStyle()->drawRoundedRectangle(dc,x+pad,y+pad,FXMAX(1,w-2*pad),FXMAX(1,h-2*pad),r,face,face,0);
  }


// Vertical text centered in a narrow right rail column, rotated 90 degrees
// clockwise so it reads from top to bottom
void LcarsFrame::drawVerticalText(FXDCWindow& dc,FXint x,FXint y,FXint h,const FXString& text,FXColor color){
  FXFont *font=getRailFont();
  if(!font) return;
  if(text.empty() || h<=0) return;
  FXint rw=rightRailWidth();
  FXint tw=font->getTextWidth(text);
  FXint asc=font->getFontAscent();
  FXint desc=font->getFontDescent();
  FXint penx=x+(rw-asc+desc)/2;
  FXint peny=y+FXMAX(0,(h-tw)/2);
  FXRectangle old=dc.getClipRectangle();
  dc.setClipRectangle(old*FXRectangle((FXshort)x,(FXshort)y,(FXshort)rw,(FXshort)h));
  dc.setFont(font);
  dc.setForeground(color);
  dc.drawText(penx,peny,text);
  dc.setClipRectangle(old);
  }


// Header band: black field with the Antonio title, a long gold bar and the
// window controls.  The left cap and right cap are rail blocks with the outer
// window elbows.
void LcarsFrame::paintHeader(FXDCWindow& dc,FXint w){
  FXFont *font=getApp()->getRoleFont(FONT_UI,getWindowDPI());
  FXFont *titlefont=getTitleFont();
  FXFont *labelfont=getLabelFont();
  FXFont *drawfont=titlefont ? titlefont : font;
  FXFont *capfont=labelfont ? labelfont : font;
  FXint h=headerHeight();
  FXint lw=leftRailWidth();
  FXint rrw=rightRailWidth();
  FXint corner=sc(LCARS_CORNER);
  FXint gap=sc(3);
  FXint tx=lw+sc(14);
  FXint limit=w-rrw-sc(12);
  dc.setForeground(Lcars::black());
  dc.fillRectangle(0,0,w,h);

  // Left cap block with the mandatory corner entry; carries the top-left elbow
  FXbool hdown=(pressedButton==301 && hoverButton==301);
  FXColor capface=hdown ? Lcars::flash() : (hoverButton==301) ? Lcars::text() : Lcars::gold();
  FXColor capink=hdown ? Lcars::black() : Lcars::ink();
  drawBlock(dc,0,0,lw,h-gap,capface,corner,0,0,0);
  if(capfont){
    FXString cap=railCaption(LCARS_RAIL_HEADER_SLOT);
    FXRectangle old=dc.getClipRectangle();
    dc.setClipRectangle(old*FXRectangle(0,0,(FXshort)lw,(FXshort)h));
    dc.setFont(capfont);
    dc.setForeground(capink);
    FXint cw=capfont->getTextWidth(cap);
    dc.drawText(FXMAX(sc(4),lw-cw-sc(8)),h-gap-sc(6),cap);
    dc.setClipRectangle(old);
    }

  // Right cap block with the top-right elbow
  drawBlock(dc,w-rrw,0,rrw,h-gap,Lcars::gold(),0,corner,0,0);

  // Right cap text, when the window has room for it
  FXint capx=limit;
  if(drawfont && w>sc(700)){
    FXString cap="LCARS-FOXTERM";
    FXint cw=drawfont->getTextWidth(cap);
    capx=limit-cw;
    if(capx>tx+sc(160)){
      dc.setFont(drawfont);
      dc.setForeground(Lcars::gold());
      dc.drawText(capx,(h+drawfont->getFontAscent()-drawfont->getFontDescent())/2,cap);
      }
    else{
      capx=limit;
      }
    }

  // Title on the black field; a long LCARS bar fills the space to its right
  if(limit>tx && drawfont){
    FXString title=headerTitle.empty() ? FXString("LCARS FOXTERM // TERMINAL // SUB-SYSTEM 47") : headerTitle;
    FXint tw=drawfont->getTextWidth(title);
    FXint titlety=(h+drawfont->getFontAscent()-drawfont->getFontDescent())/2;
    FXRectangle old=dc.getClipRectangle();
    dc.setClipRectangle(old*FXRectangle((FXshort)tx,0,(FXshort)FXMAX(1,limit-tx),(FXshort)h));
    dc.setFont(drawfont);
    dc.setForeground(Lcars::gold());
    dc.drawText(tx,titlety,title);
    dc.setClipRectangle(old);
    FXint barx=tx+tw+sc(12);
    FXint barend=capx-sc(12);
    if(barx+sc(16)<barend){
      FXint barh=sc(14);
      FXint bary=(h-barh)/2;
      drawBlock(dc,barx,bary,barend-barx,barh,Lcars::gold(),0,0,0,0);
      }
    }
  }

// Window controls: right rail blocks with vertical labels
void LcarsFrame::paintButtons(FXDCWindow& dc,FXint){
  static const FXchar* names[3]={ "MIN","MAX","CLOSE" };
  FXint x,y,w,h;
  for(FXint which=1; which<=3; which++){
    if(!buttonBounds(which,x,y,w,h)) continue;
    FXColor face=(which==1) ? Lcars::blue() : (which==2) ? Lcars::purple() : Lcars::red();
    FXbool down=(pressedButton==which && hoverButton==which);
    if(down) face=Lcars::flash();
    else if(hoverButton==which) face=(which==3) ? FXRGB(236,130,112) : Lcars::paleYellow();
    drawBlock(dc,x,y,w,h,face,0,0,0,0);
    drawVerticalText(dc,x,y+sc(2),h-sc(4),names[which-1],down ? Lcars::black() : Lcars::ink());
    }
  }


// Break a rail caption into lines no wider than maxw, splitting on spaces and
// falling back to character breaks for words longer than a whole line
static void wrapRailCaption(FXFont *font,const FXString& text,FXint maxw,std::vector<FXString>& lines){
  lines.clear();
  if(text.empty()) return;
  if(font->getTextWidth(text)<=maxw){
    lines.push_back(text);
    return;
    }
  FXint i=0;
  FXint n=text.length();
  FXString line;
  while(i<n){
    while(i<n && Ascii::isSpace(text[i])) i++;
    if(i>=n) break;
    FXint start=i;
    while(i<n && !Ascii::isSpace(text[i])) i++;
    FXString word=text.mid(start,i-start);
    FXString candidate=line.empty() ? word : line+" "+word;
    if(font->getTextWidth(candidate)<=maxw){
      line=candidate;
      continue;
      }
    if(!line.empty()){
      lines.push_back(line);
      line.clear();
      }
    if(font->getTextWidth(word)<=maxw){
      line=word;
      continue;
      }
    FXString chunk;
    for(FXint k=0; k<word.length(); k++){
      FXString next=chunk;
      next.append(word[k]);
      if(font->getTextWidth(next)>maxw && !chunk.empty()){
        lines.push_back(chunk);
        chunk=word.mid(k,1);
        }
      else{
        chunk=next;
        }
      }
    line=chunk;
    }
  if(!line.empty()) lines.push_back(line);
  }


// Left and right rails: contiguous LCARS blocks separated by thin gaps
void LcarsFrame::paintRails(FXDCWindow& dc,FXint w,FXint h){
  FXint lw=leftRailWidth();
  FXint rw=rightRailWidth();
  FXint top=headerHeight();
  FXint bottom=footerHeight();
  FXint gap=sc(3);
  FXint span=FXMAX(1,h-top-bottom);
  FXFont *font=getLabelFont();
  if(!font) font=getApp()->getRoleFont(FONT_UI,getWindowDPI());
  FXColor colors[]={
    Lcars::orange(),Lcars::gold(),Lcars::peach(),Lcars::paleYellow(),
    Lcars::blue(),Lcars::purple(),Lcars::pink(),Lcars::orange(),Lcars::gold()
    };
  FXint lcount=FXMAX(1,FXMIN(leftcount,LCARS_RAIL_SLOTS));
  for(FXint i=0; i<lcount; i++){
    FXint sx,sy,sw,sh;
    if(!buttonBounds(101+i,sx,sy,sw,sh)) continue;
    FXbool active=(railEntries[i].type==LCARS_RAIL_RESET || (railEntries[i].type==LCARS_RAIL_COMMAND && !railEntries[i].command.empty()));
    FXbool down=(pressedButton==101+i && hoverButton==101+i);
    FXColor face=colors[i%ARRAYNUMBER(colors)];
    FXColor ink=Lcars::ink();
    if(down){ face=Lcars::flash(); ink=Lcars::black(); }
    else if(active && hoverButton==101+i) face=Lcars::text();
    drawBlock(dc,sx,sy,sw,sh,face,0,0,0,0);
    FXString cap=railCaption(i);
    if(font && !cap.empty() && sh>font->getFontHeight()){
      FXRectangle old=dc.getClipRectangle();
      dc.setClipRectangle(old*FXRectangle((FXshort)sx,(FXshort)sy,(FXshort)sw,(FXshort)sh));
      dc.setFont(font);
      dc.setForeground(ink);
      FXint maxw=FXMAX(1,sw-sc(8)-sc(3));
      std::vector<FXString> lines;
      wrapRailCaption(font,cap,maxw,lines);
      FXint lineh=font->getFontHeight();
      FXint baseline=sy+sh-sc(5)-((FXint)lines.size()-1)*lineh;
      for(size_t k=0; k<lines.size(); k++){
        FXint tw=font->getTextWidth(lines[k]);
        dc.drawText(FXMAX(sc(3),sw-tw-sc(8)),baseline+(FXint)k*lineh,lines[k]);
        }
      dc.setClipRectangle(old);
      }
    }

  // Right rail: window controls, the profile and menu buttons (real widgets
  // placed by layout), then the configurable block below them
  FXint sx,sy,sw,sh;
  if(buttonBounds(401,sx,sy,sw,sh)){
    const LcarsRailEntry& e=railEntries[LCARS_RAIL_RIGHT_SLOT];
    FXbool active=(e.type==LCARS_RAIL_RESET || (e.type==LCARS_RAIL_COMMAND && !e.command.empty()));
    FXbool down=(pressedButton==401 && hoverButton==401);
    FXColor face=down ? Lcars::flash() : (active && hoverButton==401) ? Lcars::text() : Lcars::orange();
    drawBlock(dc,sx,sy,sw,sh,face,0,0,0,0);
    FXString cap=railCaption(LCARS_RAIL_RIGHT_SLOT);
    if(!cap.empty()){
      drawVerticalText(dc,sx,sy+sc(2),sh-sc(4),cap,down ? Lcars::black() : Lcars::ink());
      }
    }
  paintButtons(dc,w);
  }


// Footer rail: configurable blocks with live tab/profile figures; the outer
// blocks carry the bottom elbows
void LcarsFrame::paintFooter(FXDCWindow& dc,FXint w,FXint h){
  FXFont *font=getLabelFont();
  if(!font) font=getApp()->getRoleFont(FONT_UI,getWindowDPI());
  FXint fh=footerHeight();
  FXint y=h-fh;
  FXint corner=sc(LCARS_CORNER);
  FXint gap=sc(3);
  dc.setForeground(Lcars::black());
  dc.fillRectangle(0,y,w,fh);
  FXColor colors[LCARS_BOTTOM_SLOTS]={ Lcars::gold(),Lcars::peach(),Lcars::blue(),Lcars::purple(),Lcars::pink() };
  FXint bcount=FXMAX(1,FXMIN(bottomcount,LCARS_BOTTOM_SLOTS));
  for(FXint i=0; i<bcount; i++){
    FXint sx,sy,sw,sh;
    if(!buttonBounds(201+i,sx,sy,sw,sh)) continue;
    FXint slot=LCARS_RAIL_SLOTS+i;
    const LcarsRailEntry& e=railEntries[slot];
    FXbool active=(e.type==LCARS_RAIL_RESET || (e.type==LCARS_RAIL_COMMAND && !e.command.empty()));
    FXbool down=(pressedButton==201+i && hoverButton==201+i);
    FXColor face=colors[i];
    FXColor ink=Lcars::ink();
    if(down){ face=Lcars::flash(); ink=Lcars::black(); }
    else if(active && hoverButton==201+i) face=Lcars::text();
    FXbool last=(i==bcount-1);
    drawBlock(dc,sx,sy,sw,sh,face,0,0,last?corner:0,(i==0)?corner:0);
    FXString cap=railCaption(slot);
    if(font && !cap.empty()){
      FXRectangle old=dc.getClipRectangle();
      dc.setClipRectangle(old*FXRectangle((FXshort)sx,(FXshort)sy,(FXshort)sw,(FXshort)sh));
      dc.setFont(font);
      dc.setForeground(ink);
      FXint tw=font->getTextWidth(cap);
      FXint tx=last ? sx+sw-corner-tw :
               (i==0) ? sx+corner*2/3 :
               sx+FXMAX(sc(4),(sw-tw)/2);
      dc.drawText(tx,sy+(sh+font->getFontAscent()-font->getFontDescent())/2,cap);
      dc.setClipRectangle(old);
      }
    }
  }


// Paint the frame
long LcarsFrame::onPaint(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(!lcars) return 1;
  FXDCWindow dc(this,event);
  FXint w=width;
  FXint h=height;
  dc.setForeground(Lcars::black());
  dc.fillRectangle(event->rect.x,event->rect.y,event->rect.w,event->rect.h);

  // Black base; rails, header, footer and the central cutout paint their own
  // LCARS bars and pills over it.
  dc.setForeground(Lcars::black());
  dc.fillRectangle(0,0,w,h);

  // Central dark cutout; content sits inside it, with a margin that absorbs
  // the square corners of the child widgets
  FXint cutx=leftRailWidth();
  FXint cuty=headerHeight();
  FXint cutw=FXMAX(1,w-cutx-rightRailWidth());
  FXint cuth=FXMAX(1,h-cuty-footerHeight());
  FXint radius=sc(8);
  getApp()->getStyle()->drawRoundedRectangle(dc,cutx,cuty,cutw,cuth,FXMIN(radius,FXMIN(cutw,cuth)/2),Lcars::black(),Lcars::black(),0);

  paintHeader(dc,w);
  paintRails(dc,w,h);
  paintFooter(dc,w,h);
  return 1;
  }


// Press: resize border, title bar controls, or start window drag
long LcarsFrame::onLeftBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXTopWindow *top=nullptr;
  if(!lcars) return 0;
  if(getShell() && getShell()->isMemberOf(FXMETACLASS(FXTopWindow))) top=(FXTopWindow*)getShell();
  FXint edge=edgeAt(event->win_x,event->win_y);
  if(edge){
    setResizeCursor(edge);
    if(top){
      if(top->startResize(edge)) return 1;
      resizing=true;
      resizeEdge=edge;
      resizeX=top->getX();
      resizeY=top->getY();
      resizeW=top->getWidth();
      resizeH=top->getHeight();
      // Grab so motion and the release still arrive once the pointer leaves
      // the thin resize border of the window
      grab();
      }
    return 1;
    }
  FXint which=buttonAt(event->win_x,event->win_y);
  if(which){
    pressedButton=which;
    hoverButton=which;
    grab();
    update();
    return 1;
    }
  if(event->win_y<headerHeight()){
    if(top){
      if(!top->startDrag()){
        dragging=true;
        dragx=event->root_x-top->getX();
        dragy=event->root_y-top->getY();
        grab();
        }
      }
    return 1;
    }
  return 0;
  }


// Release: trigger the control under the pointer
long LcarsFrame::onLeftBtnRelease(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXTopWindow *top=(getShell() && getShell()->isMemberOf(FXMETACLASS(FXTopWindow))) ? (FXTopWindow*)getShell() : nullptr;
  if(!lcars) return 0;
  if(dragging || resizing){
    dragging=false;
    resizing=false;
    if(grabbed()) ungrab();
    return 1;
    }
  FXint which=pressedButton;
  pressedButton=0;
  if(grabbed()) ungrab();
  FXint slot=-1;
  if(which==301) slot=LCARS_RAIL_HEADER_SLOT;
  else if(which==401) slot=LCARS_RAIL_RIGHT_SLOT;
  else if(which>=101 && which<101+LCARS_RAIL_SLOTS) slot=which-101;
  else if(which>=201 && which<201+LCARS_BOTTOM_SLOTS) slot=LCARS_RAIL_SLOTS+(which-201);
  if(slot>=0 && which==buttonAt(event->win_x,event->win_y)){
    const LcarsRailEntry& e=railEntries[slot];
    if((e.type==LCARS_RAIL_RESET || (e.type==LCARS_RAIL_COMMAND && !e.command.empty())) && railTarget){
      railTarget->handle(this,FXSEL(SEL_COMMAND,railRunSel),(void*)(FXival)slot);
      }
    update();
    return 1;
    }
  if(which && which==buttonAt(event->win_x,event->win_y) && top){
    if(which==1) top->minimize();
    else if(which==2){
      if(top->isMaximized()) top->restore();
      else top->maximize();
      }
    else if(which==3){
      // Deliver the close request through the window handler, like a
      // compositor close; FXTopWindow::close() without a target would skip
      // the application's quit path and its session save
      if(!top->handle(this,FXSEL(SEL_CLOSE,0),nullptr)) top->close(true);
      }
    }
  update();
  return which?1:0;
  }


// Fallback manual drag/resize where the platform does not take over
long LcarsFrame::onMotion(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXTopWindow *top=(getShell() && getShell()->isMemberOf(FXMETACLASS(FXTopWindow))) ? (FXTopWindow*)getShell() : nullptr;
  if(!lcars) return 0;
  setResizeCursor(resizing ? resizeEdge : edgeAt(event->win_x,event->win_y));
  if(dragging && top){
    top->move(event->root_x-dragx,event->root_y-dragy);
    return 1;
    }
  if(resizing && top){
    // Measure the pointer from the edge being dragged, not always the
    // bottom-right one
    FXint basex=(resizeEdge&FXTopWindow::RESIZE_EDGE_LEFT) ? resizeX : resizeX+resizeW;
    FXint basey=(resizeEdge&FXTopWindow::RESIZE_EDGE_TOP) ? resizeY : resizeY+resizeH;
    FXint dx=event->root_x-basex;
    FXint dy=event->root_y-basey;
    FXint nx=resizeX,ny=resizeY,nw=resizeW,nh=resizeH;
    if(resizeEdge&FXTopWindow::RESIZE_EDGE_LEFT){ nx+=dx; nw-=dx; }
    if(resizeEdge&FXTopWindow::RESIZE_EDGE_RIGHT){ nw+=dx; }
    if(resizeEdge&FXTopWindow::RESIZE_EDGE_TOP){ ny+=dy; nh-=dy; }
    if(resizeEdge&FXTopWindow::RESIZE_EDGE_BOTTOM){ nh+=dy; }
    if(nw<sc(260)) nw=sc(260);
    if(nh<sc(180)) nh=sc(180);
    top->position(nx,ny,nw,nh);
    return 1;
    }
  FXint which=buttonAt(event->win_x,event->win_y);
  if(hoverButton!=which){
    hoverButton=which;
    if(hoverButton) getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_HOVERCHECK),FXTime(60000000LL));
    update();
    }
  return 0;
  }


// Moving from a rail button into the terminal child does not send SEL_LEAVE
// to this ancestor frame; poll underCursor() briefly so the hover clears
long LcarsFrame::onHoverCheck(FXObject*,FXSelector,void*){
  if(hoverButton){
    if(!grabbed() && !underCursor()){
      hoverButton=0;
      update();
      }
    else{
      getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_HOVERCHECK),FXTime(60000000LL));
      }
    }
  return 1;
  }


long LcarsFrame::onLeave(FXObject*,FXSelector,void*){
  setResizeCursor(0);
  getApp()->removeTimeout(this,FXSEL(SEL_TIMEOUT,ID_HOVERCHECK));
  if(hoverButton){
    hoverButton=0;
    update();
    }
  return 1;
  }


long LcarsFrame::onDoubleClick(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXTopWindow *top=(getShell() && getShell()->isMemberOf(FXMETACLASS(FXTopWindow))) ? (FXTopWindow*)getShell() : nullptr;
  if(lcars && top && event->win_y<headerHeight() && !buttonAt(event->win_x,event->win_y)){
    if(top->isMaximized()) top->restore();
    else top->maximize();
    return 1;
    }
  return 0;
  }


LcarsFrame::~LcarsFrame(){
  stopClock();
  releaseFonts();
  content=nullptr;
  }

}
