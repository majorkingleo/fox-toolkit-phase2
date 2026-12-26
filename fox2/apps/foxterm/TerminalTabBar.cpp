/********************************************************************************
*                                                                               *
*                         T e r m i n a l   T a b   B a r                       *
*                                                                               *
*********************************************************************************
* Copyright (C) 2026 by Jeroen van der Zijp.   All Rights Reserved.             *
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
#include "TerminalTabBar.h"
#include "LcarsPalette.h"

using namespace FX;

/*******************************************************************************/

namespace FX {

#define TAB_MIN_WIDTH 96

// Logical pixels to device pixels of the monitor the window is on
static FXint px(const FXWindow* window,FXint value){
  return FXint(FXdouble(value)*window->getDisplayScale()+0.5);
  }


static FXString elideTitle(const FXString& text,FXFont* font,FXint width){
  if(text.empty() || width<=0 || !font) return FXString::null;
  if(font->getTextWidth(text)<=width) return text;
  FXString tail="\xe2\x80\xa6";
  FXint tailw=font->getTextWidth(tail);
  FXint maxw=width-tailw;
  FXint best=0;
  if(maxw<0){
    tail=FXString::null;
    maxw=width;
    }
  for(FXint p=0; p<text.length(); ){
    FXint next=text.inc(p);
    if(font->getTextWidth(text.text(),next)>maxw) break;
    best=next;
    p=next;
    }
  return text.left(best)+tail;
  }


FXDEFMAP(TerminalTabBar) TerminalTabBarMap[]={
  FXMAPFUNC(SEL_PAINT,0,TerminalTabBar::onPaint),
  FXMAPFUNC(SEL_LEFTBUTTONPRESS,0,TerminalTabBar::onLeftBtnPress),
  FXMAPFUNC(SEL_RIGHTBUTTONPRESS,0,TerminalTabBar::onRightBtnPress),
  FXMAPFUNC(SEL_MOTION,0,TerminalTabBar::onMotion),
  FXMAPFUNC(SEL_LEAVE,0,TerminalTabBar::onLeave),
  FXMAPFUNC(SEL_MOUSEWHEEL,0,TerminalTabBar::onMouseWheel),
  FXMAPFUNC(SEL_TIMEOUT,TerminalTabBar::ID_ACTIVITY_TIMER,TerminalTabBar::onActivityTimer),
  FXMAPFUNCS(SEL_COMMAND,TerminalTabBar::ID_MENU_FIRST,TerminalTabBar::ID_MENU_LAST,TerminalTabBar::onCmdMenuTab),
  };

FXIMPLEMENT(TerminalTabBar,FXPacker,TerminalTabBarMap,ARRAYNUMBER(TerminalTabBarMap))


// Construct
TerminalTabBar::TerminalTabBar(FXComposite* p,FXObject* tgt,FXSelector sel,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FXPacker(p,opts,x,y,w,h,pl,pr,pt,pb){
  font=getApp()->getRoleFont(FONT_UI);
  titleFont=nullptr;
  current=0;
  hover=-1;
  hotButton=0;
  shift=0;
  scrollStep=0;
  buttonSize=0;
  viewX=0;
  viewW=0;
  lastWidth=0;
  lcars=false;
  overflow=false;
  scrollBack=false;
  scrollForward=false;
  reveal=true;
  activityAnimating=false;
  activityHighlight=-1;
  overflowMenu=nullptr;
  flags|=FLAG_ENABLED;
  target=tgt;
  message=sel;
  }


// Create
void TerminalTabBar::create(){
  FXPacker::create();
  if(font) font->create();
  layout();
  }


// Detach
void TerminalTabBar::detach(){
  if(font) font->detach();
  FXPacker::detach();
  }


// Re-apply theme
void TerminalTabBar::applyTheme(FXTheme* theme){
  FXPacker::applyTheme(theme);
  font=getApp()->retargetRoleFont(font,FONT_UI,getWindowDPI());
  setPadLeft(px(this,2));
  setPadRight(px(this,2));
  setPadTop(px(this,lcars ? 3 : 2));
  setPadBottom(px(this,lcars ? 3 : 2));
  recalc();
  layout();
  update();
  }


// Default height
FXint TerminalTabBar::getDefaultHeight(){
  FXFont *f=getBarFont();
  FXint h=f ? f->getFontHeight()+getPadTop()+getPadBottom() : 24;
  return lcars ? FXMAX(h,px(this,26)) : h;
  }


// Switch the LCARS strip skin
void TerminalTabBar::setLcars(FXbool on){
  if(lcars!=on){
    lcars=on;
    setPadLeft(px(this,2));
    setPadRight(px(this,2));
    setPadTop(px(this,lcars ? 3 : 2));
    setPadBottom(px(this,lcars ? 3 : 2));
    recalc();
    layout();
    update();
    }
  }


// Natural width of one tab
FXint TerminalTabBar::tabWidth(FXint index) const {
  FXFont *f=getBarFont();
  FXint w;
  if(index<0 || index>=(FXint)titles.size() || !f) return 80;
  w=f->getTextWidth(titles[index])+px(this,38);
  return FXCLAMP(px(this,70),w,px(this,220));
  }


// Use a borrowed font for LCARS tab captions
void TerminalTabBar::setTitleFont(FXFont* f){
  if(titleFont!=f){
    titleFont=f;
    if(lcars){
      recalc();
      layout();
      update();
      }
    }
  }


// Compute effective tab widths, overflow and scroll offset
void TerminalTabBar::layout(){
  FXint i,n=(FXint)titles.size();
  FXint total=0,floorTotal=0,excess=0,curfirst,viewstart,viewlen;
  FXint lasttab=n-1;
  widths.resize(n);
  if(lastWidth!=width) reveal=true;
  lastWidth=width;
  if(current>=n) current=FXMAX(0,n-1);
  if(current<0) current=0;
  if(hover>=n) hover=-1;
  if(n<=0 || width<=0){
    widths.clear();
    overflow=false;
    buttonSize=0;
    shift=0;
    scrollStep=0;
    viewX=0;
    viewW=0;
    scrollBack=false;
    scrollForward=false;
    hotButton=0;
    flags&=~FLAG_DIRTY;
    return;
    }
  std::vector<FXint> nat(n),mins(n),len(n),cum(n+1);
  for(i=0; i<n; i++){
    nat[i]=tabWidth(i);
    mins[i]=FXMIN(nat[i],px(this,TAB_MIN_WIDTH));
    total+=nat[i];
    floorTotal+=mins[i];
    excess+=nat[i]-mins[i];
    }
  overflow=false;
  buttonSize=0;
  if(total<=width){
    len=nat;
    viewX=0;
    viewW=width;
    shift=0;
    scrollStep=0;
    reveal=false;
    }
  else if(floorTotal<=width){
    FXint span=width-floorTotal;
    FXint sum=0,left;
    for(i=0; i<n; i++){
      FXint extra=0<excess ? FXint((FXlong)(nat[i]-mins[i])*span/excess) : 0;
      len[i]=mins[i]+extra;
      sum+=len[i];
      }
    left=width-sum;
    for(i=0; i<n && 0<left; i++){
      FXint add=FXMIN(left,nat[i]-len[i]);
      if(0<add){ len[i]+=add; left-=add; }
      }
    viewX=0;
    viewW=width;
    shift=0;
    scrollStep=0;
    reveal=false;
    }
  else{
    FXint bs=FXMAX(px(this,20),getDefaultHeight());
    overflow=true;
    buttonSize=(width>3*bs+px(this,TAB_MIN_WIDTH)) ? bs : 0;
    viewX=buttonSize;
    viewW=FXMAX(0,width-3*buttonSize);
    len=mins;
    for(i=0; i<n; i++){
      if(len[i]>viewW) len[i]=FXMAX(1,viewW);
      }
    }
  cum[0]=0;
  for(i=0; i<n; i++) cum[i+1]=cum[i]+len[i];
  total=cum[n];
  curfirst=0;
  if(overflow){
    if(total<=viewW){
      overflow=false;
      buttonSize=0;
      viewX=0;
      viewW=width;
      shift=0;
      scrollStep=0;
      reveal=false;
      scrollBack=false;
      scrollForward=false;
      }
    else{
      FXint startpos=-shift;
      if(startpos<0) startpos=0;
      if(startpos>total) startpos=total;
      curfirst=-1;
      for(i=0; i<n; i++){
        if(cum[i]+len[i]>startpos){ curfirst=i; break; }
        }
      if(curfirst<0) curfirst=lasttab;
      if(scrollStep!=0){
        FXint steps=scrollStep;
        scrollStep=0;
        while(0<steps){
          FXint t=curfirst;
          if(t+1<n) curfirst=t+1;
          else break;
          steps--;
          }
        while(steps<0){
          FXint t=curfirst;
          if(t>0) curfirst=t-1;
          else break;
          steps++;
          }
        }
      shift=-cum[curfirst];
      if(reveal){
        FXint cstart=cum[current];
        FXint cend=cstart+len[current];
        if(cstart+shift<0 || cend+shift>viewW){
          if(cstart+shift<0 || cend-cstart>=viewW){
            curfirst=current;
            }
          else{
            FXint f=current;
            while(f>0 && cend-cum[f-1]<=viewW) f--;
            curfirst=f;
            }
          shift=-cum[curfirst];
          }
        reveal=false;
        }
      scrollBack=(0<curfirst);
      scrollForward=(cum[lasttab]+len[lasttab]>cum[curfirst]+viewW);
      }
    }
  else{
    shift=0;
    scrollStep=0;
    reveal=false;
    scrollBack=false;
    scrollForward=false;
    }
  for(i=0; i<n; i++) widths[i]=len[i];
  flags&=~FLAG_DIRTY;
  }


// Tab under a point
FXint TerminalTabBar::tabAt(FXint x) const {
  FXint left=0;
  FXint content;
  if(widths.size()!=titles.size()) return -1;
  if(x<viewX || x>=viewX+viewW) return -1;
  content=x-viewX-shift;
  for(FXint i=0; i<(FXint)widths.size(); i++){
    if(left<=content && content<left+widths[i]) return i;
    left+=widths[i];
    }
  return -1;
  }


// Close box under a point
FXbool TerminalTabBar::closeAt(FXint index,FXint x) const {
  if(index<0 || index>=(FXint)widths.size() || widths.size()!=titles.size()) return false;
  if(x<viewX || x>=viewX+viewW) return false;
  FXint left=viewX+shift;
  for(FXint i=0; i<index; i++) left+=widths[i];
  FXint right=left+widths[index];
  return right-px(this,18)<=x && x<right-px(this,4);
  }


// Bounds of one of the overflow buttons: 1 previous, 2 next, 3 menu
FXbool TerminalTabBar::buttonBounds(FXint which,FXint& x,FXint& y,FXint& w,FXint& h) const {
  if(!overflow || buttonSize<=0) return false;
  if(which==1) x=0;
  else if(which==2) x=width-2*buttonSize;
  else if(which==3) x=width-buttonSize;
  else return false;
  y=0;
  w=buttonSize;
  h=height;
  return 0<w && 0<h;
  }


// Overflow button at point
FXint TerminalTabBar::buttonAt(FXint x,FXint y) const {
  FXint bx,by,bw,bh;
  if(buttonBounds(1,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh) return scrollBack ? 1 : 0;
  if(buttonBounds(2,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh) return scrollForward ? 2 : 0;
  if(buttonBounds(3,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh) return 3;
  return 0;
  }


// Show a popup list of all tabs
void TerminalTabBar::showOverflowMenu(){
  FXint n=(FXint)titles.size();
  FXint i,bx,by,bw,bh,rx,ry,mw,mh;
  FXString label;
  if(!overflow || !buttonBounds(3,bx,by,bw,bh)) return;
  if(!overflowMenu){
    overflowMenu=new FXMenuPane(this,POPUP_SHRINKWRAP);
    }
  while(overflowMenu->getFirst()){
    delete overflowMenu->getFirst();
    }
  for(i=0; i<n && i<=ID_MENU_LAST-ID_MENU_FIRST; i++){
    label=titles[i].empty() ? FXString::value("Tab %d",i+1) : titles[i];
    if(isActivity(i)) label="* "+label;
    new FXMenuCommand(overflowMenu,label,nullptr,this,FXSEL(SEL_COMMAND,ID_MENU_FIRST+i));
    }
  overflowMenu->create();
  translateCoordinatesTo(rx,ry,getRoot(),bx,by);
  mw=overflowMenu->getDefaultWidth();
  mh=overflowMenu->getDefaultHeight();
  overflowMenu->popup(nullptr,rx,ry+bh,mw,mh);
  }


// Select a tab from the overflow menu
long TerminalTabBar::onCmdMenuTab(FXObject*,FXSelector sel,void*){
  FXint index=FXSELID(sel)-ID_MENU_FIRST;
  if(0<=index && index<(FXint)titles.size()){
    setCurrent(index);
    if(target) target->tryHandle(this,FXSEL(SEL_COMMAND,ID_TAB),(void*)(FXival)index);
    }
  return 1;
  }


// Scroll the strip by whole tabs
void TerminalTabBar::scrollTabs(FXint steps){
  if(steps!=0 && overflow && buttonSize>0){
    scrollStep+=steps;
    reveal=false;
    layout();
    update();
    }
  }


// Paint the overflow buttons
void TerminalTabBar::paintButtons(FXDCWindow& dc){
  FXTheme* theme=getApp()->getTheme();
  FXPoint points[3];
  FXint x,y,w,h,cx,cy,a;
  if(hotButton && !underCursor()) hotButton=0;
  if(lcars){
    FXColor colors[3]={ Lcars::blue(),Lcars::purple(),Lcars::gold() };
    for(FXint which=1; which<=3; which++){
      FXbool enabled;
      FXColor face;
      if(!buttonBounds(which,x,y,w,h)) continue;
      enabled=(which==1) ? scrollBack : (which==2) ? scrollForward : true;
      face=colors[(which-1)%3];
      if(!enabled) face=Lcars::dim();
      else if(hotButton==which) face=Lcars::peach();
      FXint inset=px(this,2);
      getApp()->getStyle()->drawRoundedRectangle(dc,x+inset,inset,w-2*inset,FXMAX(1,height-2*inset),FXMIN(height/2,w/2),face,face,0);
      dc.setForeground(Lcars::ink());
      cx=x+w/2;
      cy=height/2;
      a=FXMAX(px(this,3),buttonSize/5);
      if(a>(height-4)/2) a=FXMAX(2,(height-4)/2);
      if(which==1){
        points[0].x=(FXshort)(cx+a); points[0].y=(FXshort)(cy-a);
        points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy+a);
        points[2].x=(FXshort)(cx-a); points[2].y=(FXshort)(cy);
        }
      else if(which==2){
        points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy-a);
        points[1].x=(FXshort)(cx-a); points[1].y=(FXshort)(cy+a);
        points[2].x=(FXshort)(cx+a); points[2].y=(FXshort)(cy);
        }
      else{
        points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy-a/2);
        points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy-a/2);
        points[2].x=(FXshort)(cx);   points[2].y=(FXshort)(cy+a/2);
        }
      dc.fillPolygon(points,3);
      }
    return;
    }
  for(FXint which=1; which<=3; which++){
    FXbool enabled;
    FXColor color;
    if(!buttonBounds(which,x,y,w,h)) continue;
    enabled=(which==1) ? scrollBack : (which==2) ? scrollForward : true;
    if(hotButton==which && enabled){
      dc.setForeground(theme->color(ROLE_SURFACE,THEME_STATE_HOVER));
      dc.fillRectangle(x+1,1,w-2,height-2);
      }
    color=enabled ? theme->color(ROLE_TEXT) : theme->color(ROLE_TEXT_DISABLED);
    dc.setForeground(color);
    cx=x+w/2;
    cy=height/2;
    a=FXMAX(px(this,3),buttonSize/5);
    if(a>(height-4)/2) a=FXMAX(2,(height-4)/2);
    if(which==1){
      points[0].x=(FXshort)(cx+a); points[0].y=(FXshort)(cy-a);
      points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy+a);
      points[2].x=(FXshort)(cx-a); points[2].y=(FXshort)(cy);
      }
    else if(which==2){
      points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy-a);
      points[1].x=(FXshort)(cx-a); points[1].y=(FXshort)(cy+a);
      points[2].x=(FXshort)(cx+a); points[2].y=(FXshort)(cy);
      }
    else{
      points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy-a/2);
      points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy-a/2);
      points[2].x=(FXshort)(cx);   points[2].y=(FXshort)(cy+a/2);
      }
    dc.fillPolygon(points,3);
    }
  }


// Vertical dots in the font colour for unseen output in a hidden tab: as
// thick as the font stroke, with the bottom dot resting on the text baseline.
// One dot at a time, from top to bottom, is drawn lighter during the sweep.
void TerminalTabBar::drawActivity(FXDCWindow& dc,FXint cx,FXint baseline,FXColor color) const {
  FXFont *f=getBarFont();
  FXint dot=FXMAX(2,px(this,2));
  FXint caph=f ? f->getFontAscent() : px(this,14);
  FXint step;
  FXint top;
  FXint i;
  FXColor light=FXRGB(FXREDVAL(color)+(255-FXREDVAL(color))*3/4,
                      FXGREENVAL(color)+(245-FXGREENVAL(color))*3/4,
                      FXBLUEVAL(color)+(230-FXBLUEVAL(color))*3/4);
  caph=FXMAX(caph,3*dot+2);
  step=FXMAX(dot+1,(caph-dot)/5);
  top=baseline-dot-4*step;
  for(i=0; i<5; i++){
    dc.setForeground(i==activityHighlight ? light : color);
    dc.fillEllipse(cx-dot/2,top+i*step,dot,dot);
    }
  }


// Close cross with the same stroke width as the activity dots, antialiased
void TerminalTabBar::drawCloseCross(FXDCWindow& dc,FXint cx,FXint cy,FXint radius,FXColor color) const {
  FXint width=FXMAX(2,px(this,2));
  FXbool oldaa=dc.getAntialias();
  FXuint oldwidth=dc.getLineWidth();
  dc.setAntialias(true);
  dc.setLineWidth(width);
  dc.setForeground(color);
  dc.drawLine(cx-radius,cy-radius,cx+radius,cy+radius);
  dc.drawLine(cx-radius,cy+radius,cx+radius,cy-radius);
  dc.setLineWidth(oldwidth);
  dc.setAntialias(oldaa);
  }


// True when any tab carries the activity indicator
FXbool TerminalTabBar::hasActivity() const {
  for(size_t i=0; i<activity.size(); i++){
    if(activity[i]) return true;
    }
  return false;
  }


// Wait a second, run the top-to-bottom sweep once every 300 ms, then pause
// for one second
void TerminalTabBar::startActivityAnimation(){
  if(activityAnimating){
    update();
    return;
    }
  activityAnimating=true;
  activityHighlight=-1;
  getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_ACTIVITY_TIMER),FXTime(1000000000LL));
  update();
  }


// Stop the activity animation and drop the highlight
void TerminalTabBar::stopActivityAnimation(){
  activityAnimating=false;
  activityHighlight=-1;
  getApp()->removeTimeout(this,FXSEL(SEL_TIMEOUT,ID_ACTIVITY_TIMER));
  update();
  }


// Timer of the activity dots animation
long TerminalTabBar::onActivityTimer(FXObject*,FXSelector,void*){
  if(!hasActivity()){
    stopActivityAnimation();
    return 1;
    }
  if(activityHighlight<0){
    activityHighlight=0;
    getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_ACTIVITY_TIMER),FXTime(60000000LL));
    }
  else if(activityHighlight<4){
    activityHighlight++;
    getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_ACTIVITY_TIMER),FXTime(60000000LL));
    }
  else{
    activityHighlight=-1;
    getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_ACTIVITY_TIMER),FXTime(1000000000LL));
    }
  update();
  return 1;
  }


// Paint the LCARS strip: dark background, black active tab with an amber
// outline, colored inactive pills and matching overflow buttons.
void TerminalTabBar::paintLcars(FXDCWindow& dc,FXEvent* event){
  FXColor colors[]={ Lcars::orange(),Lcars::peach(),Lcars::blue(),Lcars::purple(),Lcars::pink(),Lcars::gold(),Lcars::red() };
  FXint tabheight=this->height;
  FXFont *f=getBarFont();
  dc.setForeground(Lcars::black());
  dc.fillRectangle(event->rect.x,event->rect.y,event->rect.w,event->rect.h);
  if(!f) return;
  if(widths.size()!=titles.size()) layout();
  FXint inset=px(this,3);
  FXint pillh=FXMAX(1,tabheight-2*inset);
  if(0<viewW && !widths.empty()){
    FXRectangle oldclip=dc.getClipRectangle();
    FXRectangle viewrect((FXshort)viewX,0,(FXshort)viewW,(FXshort)height);
    dc.setClipRectangle(oldclip*viewrect);
    dc.setFont(f);
    FXint left=viewX+shift;
    for(FXint i=0; i<(FXint)titles.size(); i++){
      FXint w=widths[i];
      FXint right=left+w;
      if(right>viewX && left<viewX+viewW && right>event->rect.x && left<event->rect.x+event->rect.w){
        FXbool active=(i==current);
        FXColor face=colors[i%ARRAYNUMBER(colors)];
        if(!active && i==hover) face=Lcars::paleYellow();
        FXint pillx=left+px(this,2);
        FXint pillw=FXMAX(1,w-px(this,4));
        FXint radius=FXMIN(pillh/2,px(this,4));
        if(!active){
          getApp()->getStyle()->drawRoundedRectangle(dc,pillx,inset,pillw,pillh,radius,face,face,0);
          }
        FXColor titlecolor=active ? Lcars::text() : Lcars::ink();
        FXString caption=elideTitle(titles[i],f,FXMAX(0,pillw-px(this,34)));
        FXint baseline=inset+(pillh+f->getFontAscent()-f->getFontDescent())/2;
        dc.setForeground(titlecolor);
        if(!caption.empty()){
          dc.drawText(pillx+px(this,8),baseline,caption);
          }
        if(isActivity(i)) drawActivity(dc,right-px(this,21),baseline,titlecolor);
        if(active){
          // The active tab is plain title text with a vertical close pill
          FXint closew=FXMAX(px(this,6),px(this,8));
          FXint closex=right-px(this,15);
          FXColor closeface=(i==hover) ? Lcars::paleYellow() : Lcars::peach();
          FXint closeradius=FXMIN(px(this,3),FXMIN(closew,pillh)/2);
          getApp()->getStyle()->drawRoundedRectangle(dc,closex,inset,closew,pillh,closeradius,closeface,closeface,0);
          }
        else{
          drawCloseCross(dc,right-px(this,12),inset+pillh/2,px(this,3),Lcars::ink());
          }
        }
      left=right;
      }
    // Decorative LCARS bars fill the free strip after the last tab
    FXint barx=viewX+shift;
    for(FXint i=0; i<(FXint)widths.size(); i++) barx+=widths[i];
    barx+=px(this,6);
    FXint barend=viewX+viewW-px(this,4);
    if(barend-barx>px(this,24)){
      FXint bargap=FXMAX(px(this,2),px(this,3));
      FXint goldh=FXMAX(px(this,4),(pillh-bargap)*2/3);
      FXint orangeh=FXMAX(px(this,2),pillh-bargap-goldh);
      dc.setForeground(Lcars::gold());
      dc.fillRectangle(barx,inset,barend-barx,goldh);
      dc.setForeground(Lcars::orange());
      dc.fillRectangle(barx,inset+goldh+bargap,barend-barx,orangeh);
      }
    dc.setClipRectangle(oldclip);
    }
  paintButtons(dc);
  }


// Paint the strip
long TerminalTabBar::onPaint(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(lcars){
    FXDCWindow dc(this,event);
    paintLcars(dc,event);
    return 1;
    }
  FXDCWindow dc(this,event);
  FXTheme* theme=getApp()->getTheme();
  FXint tabheight=this->height;
  dc.setForeground(theme->color(ROLE_WINDOW_BG));
  dc.fillRectangle(event->rect.x,event->rect.y,event->rect.w,event->rect.h);
  if(!font) return 1;
  if(widths.size()!=titles.size()) layout();
  if(0<viewW && !widths.empty()){
    FXRectangle oldclip=dc.getClipRectangle();
    FXRectangle viewrect((FXshort)viewX,0,(FXshort)viewW,(FXshort)height);
    FXRectangle clip=oldclip*viewrect;
    dc.setClipRectangle(clip);
    dc.setFont(font);
    FXint left=viewX+shift;
    for(FXint i=0; i<(FXint)titles.size(); i++){
      FXint w=widths[i];
      FXint right=left+w;
      if(right>viewX && left<viewX+viewW && right>event->rect.x && left<event->rect.x+event->rect.w){
        dc.setForeground(theme->color(ROLE_SURFACE,i==current ? THEME_STATE_FOCUSED : (i==hover ? THEME_STATE_HOVER : THEME_STATE_NORMAL)));
        dc.fillRectangle(left,1,w,tabheight-2);
        if(i==current){
          dc.setForeground(theme->color(ROLE_ACCENT));
          dc.fillRectangle(left,0,w,2);
          }
        FXint cross=px(this,3);
        FXColor titlecolor=theme->color(i==current ? ROLE_TEXT : ROLE_TEXT_DISABLED);
        FXString caption=elideTitle(titles[i],font,FXMAX(0,w-px(this,34)));
        FXint baseline=(tabheight+font->getFontAscent())/2;
        dc.setForeground(titlecolor);
        if(!caption.empty()){
          dc.drawText(left+px(this,8),baseline,caption);
          }
        if(isActivity(i)) drawActivity(dc,right-px(this,20),baseline,titlecolor);
        drawCloseCross(dc,right-px(this,11),tabheight/2,cross,titlecolor);
        }
      left=right;
      }
    dc.setClipRectangle(oldclip);
    }
  paintButtons(dc);
  return 1;
  }


// Select a tab or close it
long TerminalTabBar::onLeftBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint which=buttonAt(event->win_x,event->win_y);
  if(which!=0){
    if(which==3) showOverflowMenu();
    else scrollTabs(which==1 ? -1 : 1);
    return 1;
    }
  FXint index=tabAt(event->win_x);
  if(index>=0){
    if(closeAt(index,event->win_x)){
      if(target) target->tryHandle(this,FXSEL(SEL_COMMAND,ID_CLOSE_TAB),(void*)(FXival)index);
      }
    else{
      setCurrent(index);
      if(target) target->tryHandle(this,FXSEL(SEL_COMMAND,ID_TAB),(void*)(FXival)index);
      }
    }
  return 1;
  }


// Post the tab menu; a press on the empty part of the strip posts the same
// menu with an index of -1, so its entries are shown disabled, not hidden
long TerminalTabBar::onRightBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(buttonAt(event->win_x,event->win_y)!=0) return 1;
  FXint index=tabAt(event->win_x);
  if(target) target->tryHandle(this,FXSEL(SEL_COMMAND,ID_CONTEXT_TAB),(void*)(FXival)index);
  return 1;
  }


// Track hover
long TerminalTabBar::onMotion(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint newhot=buttonAt(event->win_x,event->win_y);
  FXint index=newhot ? -1 : tabAt(event->win_x);
  if(hotButton!=newhot || hover!=index){
    hotButton=newhot;
    hover=index;
    update();
    }
  return 1;
  }


// Leave
long TerminalTabBar::onLeave(FXObject*,FXSelector,void*){
  if(hover!=-1 || hotButton!=0){
    hover=-1;
    hotButton=0;
    update();
    }
  return 1;
  }


// Mouse wheel scrolls the strip when it overflows
long TerminalTabBar::onMouseWheel(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(isEnabled() && overflow && buttonSize>0 && event->code!=0){
    FXint steps=FXABS(event->code)/120;
    if(steps<1) steps=1;
    scrollTabs(event->code>0 ? -steps : steps);
    return 1;
    }
  return 0;
  }


// Replace all titles
void TerminalTabBar::setTitles(const std::vector<FXString>& text){
  titles=text;
  activity.assign(titles.size(),0);
  if(activityAnimating) stopActivityAnimation();
  if(current>=(FXint)titles.size()) current=FXMAX(0,(FXint)titles.size()-1);
  if(hover>=(FXint)titles.size()) hover=-1;
  reveal=true;
  layout();
  update();
  }


// Append a title
void TerminalTabBar::addTitle(const FXString& text){
  titles.push_back(text);
  activity.push_back(0);
  reveal=true;
  layout();
  update();
  }


// Remove a title
void TerminalTabBar::removeTitle(FXint index){
  if(index<0 || index>=(FXint)titles.size()) return;
  titles.erase(titles.begin()+index);
  if(index<(FXint)activity.size()) activity.erase(activity.begin()+index);
  if(activity.size()>titles.size()) activity.resize(titles.size());
  if(activityAnimating && !hasActivity()) stopActivityAnimation();
  if(current>=(FXint)titles.size()) current=FXMAX(0,(FXint)titles.size()-1);
  if(hover>=0 && hover>=(FXint)titles.size()) hover=-1;
  if(hover==index) hover=-1;
  else if(hover>index) hover--;
  reveal=true;
  layout();
  update();
  }


// Change a title
void TerminalTabBar::setTitle(FXint index,const FXString& text){
  if(index<0 || index>=(FXint)titles.size()) return;
  titles[index]=text;
  reveal=true;
  layout();
  update();
  }


// Return a title
const FXString& TerminalTabBar::getTitle(FXint index) const {
  static const FXString empty;
  if(index<0 || index>=(FXint)titles.size()) return empty;
  return titles[index];
  }


// Mark a tab as having unseen output
void TerminalTabBar::setActivity(FXint index,FXbool on){
  FXuchar value=on ? 1 : 0;
  if(index<0) return;
  if(activity.size()<titles.size()) activity.resize(titles.size(),0);
  if(index>=(FXint)activity.size()) return;
  if(activity[index]!=value){
    activity[index]=value;
    if(value){
      startActivityAnimation();
      }
    else if(!hasActivity()){
      stopActivityAnimation();
      }
    else{
      update();
      }
    }
  }


// Return true when a tab carries the activity indicator
FXbool TerminalTabBar::isActivity(FXint index) const {
  return 0<=index && index<(FXint)activity.size() && activity[index]!=0;
  }


// Set active tab
void TerminalTabBar::setCurrent(FXint index){
  if(!titles.empty()){
    index=FXCLAMP(0,index,(FXint)titles.size()-1);
    if(current!=index){
      current=index;
      reveal=true;
      layout();
      update();
      }
    }
  }


// Destructor
TerminalTabBar::~TerminalTabBar(){
  if(getApp()) getApp()->removeTimeout(this);
  delete overflowMenu;
  overflowMenu=nullptr;
  font=(FXFont*)-1L;
  titleFont=nullptr;
  }

}

/*******************************************************************************/
