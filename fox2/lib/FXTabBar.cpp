/********************************************************************************
*                                                                               *
*                          T a b   B a r   W i d g e t                          *
*                                                                               *
*********************************************************************************
* Copyright (C) 1997,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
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
#include "xincs.h"
#include "fxver.h"
#include "fxdefs.h"
#include "fxmath.h"
#include "fxkeys.h"
#include "FXElement.h"
#include "FXArray.h"
#include "FXMetaClass.h"
#include "FXHash.h"
#include "FXMutex.h"
#include "FXStream.h"
#include "FXString.h"
#include "FXSize.h"
#include "FXPoint.h"
#include "FXRectangle.h"
#include "FXStringDictionary.h"
#include "FXSettings.h"
#include "FXRegistry.h"
#include "FXAccelTable.h"
#include "FXEvent.h"
#include "FXFont.h"
#include "FXWindow.h"
#include "FXDCWindow.h"
#include "FXApp.h"
#include "FXIcon.h"
#include "FXMenuPane.h"
#include "FXMenuCommand.h"
#include "FXTabItem.h"
#include "FXTabBar.h"

/*
  Notes:
  - Should focus go to tab items?
  - Tab items should observe various border styles.
  - TAB/TABTAB should go into content, arrow keys navigate between tabs.
*/


#define TAB_ORIENT_MASK    (TAB_TOP|TAB_LEFT|TAB_RIGHT|TAB_BOTTOM)
#define TABBOOK_MASK       (TABBOOK_SIDEWAYS|TABBOOK_BOTTOMTABS)
#define REVEAL_PIXELS      20

using namespace FX;

/*******************************************************************************/

namespace FX {

// Map
FXDEFMAP(FXTabBar) FXTabBarMap[]={
  FXMAPFUNC(SEL_PAINT,0,FXTabBar::onPaint),
  FXMAPFUNC(SEL_FOCUS_NEXT,0,FXTabBar::onFocusNext),
  FXMAPFUNC(SEL_FOCUS_PREV,0,FXTabBar::onFocusPrev),
  FXMAPFUNC(SEL_FOCUS_UP,0,FXTabBar::onFocusUp),
  FXMAPFUNC(SEL_FOCUS_DOWN,0,FXTabBar::onFocusDown),
  FXMAPFUNC(SEL_FOCUS_LEFT,0,FXTabBar::onFocusLeft),
  FXMAPFUNC(SEL_FOCUS_RIGHT,0,FXTabBar::onFocusRight),
  FXMAPFUNC(SEL_COMMAND,FXTabBar::ID_OPEN_ITEM,FXTabBar::onCmdOpenItem),
  FXMAPFUNC(SEL_LEFTBUTTONPRESS,0,FXTabBar::onLeftBtnPress),
  FXMAPFUNC(SEL_LEFTBUTTONRELEASE,0,FXTabBar::onLeftBtnRelease),
  FXMAPFUNC(SEL_MOTION,0,FXTabBar::onMotion),
  FXMAPFUNC(SEL_LEAVE,0,FXTabBar::onLeave),
  FXMAPFUNC(SEL_MOUSEWHEEL,0,FXTabBar::onMouseWheel),
  FXMAPFUNC(SEL_COMMAND,FXTabBar::ID_SETVALUE,FXTabBar::onCmdSetValue),
  FXMAPFUNC(SEL_COMMAND,FXTabBar::ID_SETINTVALUE,FXTabBar::onCmdSetIntValue),
  FXMAPFUNC(SEL_COMMAND,FXTabBar::ID_GETINTVALUE,FXTabBar::onCmdGetIntValue),
  FXMAPFUNCS(SEL_UPDATE,FXTabBar::ID_OPEN_FIRST,FXTabBar::ID_OPEN_LAST,FXTabBar::onUpdOpen),
  FXMAPFUNCS(SEL_COMMAND,FXTabBar::ID_OPEN_FIRST,FXTabBar::ID_OPEN_LAST,FXTabBar::onCmdOpen),
  };


// Object implementation
FXIMPLEMENT(FXTabBar,FXPacker,FXTabBarMap,ARRAYNUMBER(FXTabBarMap))


// Make a tab bar
FXTabBar::FXTabBar(FXComposite* p,FXObject* tgt,FXSelector sel,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FXPacker(p,opts,x,y,w,h,pl,pr,pt,pb,0,0){
  flags|=FLAG_ENABLED;
  target=tgt;
  message=sel;
  current=0;
  shift=0;
  buttonSize=0;
  stripX=0;
  stripY=0;
  stripW=0;
  stripH=0;
  hotButton=0;
  scrollStep=0;
  lastStripLen=0;
  overflow=false;
  reveal=true;
  scrollBack=false;
  scrollForward=false;
  overflowMenu=nullptr;
  }


// Number of tabs
FXint FXTabBar::getNumTabs() const {
  return numChildren();
  }


// Return tab item at the given tab index
FXWindow* FXTabBar::getTabItem(FXint index) const {
  FXWindow *tab;
  if(index<0) return nullptr;
  for(tab=getFirst(); tab; tab=tab->getNext()){
    if(index--==0) return tab;
    }
  return nullptr;
  }


// Fit tab lengths into available space, compressing horizontal tabs
FXbool FXTabBar::fitTabs(FXint* len,const FXint* nat,const FXint* mins,FXint ntabs,FXint avail,FXbool sideways) const {
  FXint i,total=0,floorTotal=0,excess=0;
  for(i=0; i<ntabs; i++){
    FXint m=FXMIN(nat[i],mins[i]);
    len[i]=nat[i];
    total+=nat[i];
    floorTotal+=m;
    excess+=nat[i]-m;
    }
  if(total<=avail) return false;
  if(sideways) return true;
  if(floorTotal<=avail){
    FXint span=avail-floorTotal;
    FXint sum=0;
    FXint left;
    for(i=0; i<ntabs; i++){
      FXint m=FXMIN(nat[i],mins[i]);
      FXint extra=0<excess ? FXint((FXlong)(nat[i]-m)*span/excess) : 0;
      len[i]=m+extra;
      sum+=len[i];
      }
    left=avail-sum;
    for(i=0; i<ntabs && 0<left; i++){
      FXint add=FXMIN(left,nat[i]-len[i]);
      if(0<add){ len[i]+=add; left-=add; }
      }
    return false;
    }
  for(i=0; i<ntabs; i++){
    len[i]=FXMIN(nat[i],mins[i]);
    }
  return true;
  }


// Return the bounds of one of the overflow buttons: 1 prev, 2 next, 3 menu
FXbool FXTabBar::getButtonBounds(FXint which,FXint& x,FXint& y,FXint& w,FXint& h) const {
  if(!overflow || buttonSize<=0) return false;
  if(options&TABBOOK_SIDEWAYS){
    x=stripX;
    w=stripW;
    h=buttonSize;
    switch(which){
      case 1: y=stripY; break;
      case 2: y=stripY+stripH-2*buttonSize; break;
      case 3: y=stripY+stripH-buttonSize; break;
      default: return false;
      }
    }
  else{
    y=stripY;
    h=stripH;
    w=buttonSize;
    switch(which){
      case 1: x=stripX; break;
      case 2: x=stripX+stripW-2*buttonSize; break;
      case 3: x=stripX+stripW-buttonSize; break;
      default: return false;
      }
    }
  return 0<w && 0<h;
  }


// Find overflow button at the given point
FXint FXTabBar::getButtonAt(FXint x,FXint y) const {
  FXint i,bx,by,bw,bh;
  for(i=1; i<=3; i++){
    if(getButtonBounds(i,bx,by,bw,bh) && bx<=x && x<bx+bw && by<=y && y<by+bh){
      if(i==1 && !scrollBack) return 0;
      if(i==2 && !scrollForward) return 0;
      return i;
      }
    }
  return 0;
  }


// Scroll the tab strip by whole visible tabs
void FXTabBar::scrollTabs(FXint steps){
  if(steps!=0 && overflow && buttonSize>0){
    scrollStep+=steps;
    reveal=false;
    recalc();
    update();
    }
  }


// Show a popup menu with all visible tabs
void FXTabBar::showOverflowMenu(){
  FXint i,n,bx,by,bw,bh,rx,ry,mw,mh;
  FXWindow *tab;
  FXString label;
  n=getNumTabs();
  if(!overflowMenu){
    overflowMenu=new FXMenuPane(this,POPUP_SHRINKWRAP);
    }
  while(overflowMenu->getFirst()){
    delete overflowMenu->getFirst();
    }
  for(i=0; i<n && i<=100; i++){
    tab=getTabItem(i);
    if(tab && tab->shown()){
      if(tab->isMemberOf(FXMETACLASS(FXTabItem))){
        label=static_cast<FXTabItem*>(tab)->getText();
        }
      else{
        label=FXString::null;
        }
      if(label.empty()) label=FXString::value("Tab %d",i+1);
      new FXMenuCommand(overflowMenu,label,nullptr,this,FXSEL(SEL_COMMAND,ID_OPEN_FIRST+i));
      }
    }
  overflowMenu->create();
  if(!getButtonBounds(3,bx,by,bw,bh)) return;
  translateCoordinatesTo(rx,ry,getRoot(),bx,by);
  mw=overflowMenu->getDefaultWidth();
  mh=overflowMenu->getDefaultHeight();
  if(options&TABBOOK_SIDEWAYS){
    if(options&TABBOOK_BOTTOMTABS) rx-=mw;
    else rx+=bw;
    }
  else{
    if(options&TABBOOK_BOTTOMTABS) ry-=mh;
    else ry+=bh;
    }
  overflowMenu->popup(nullptr,rx,ry,mw,mh);
  }


// Paint the overflow scroll and menu buttons
void FXTabBar::paintOverflowButtons(FXDCWindow& dc){
  FXint i,x,y,w,h;
  FXTheme *theme;
  FXColor face,arrow;
  FXPoint points[3];
  FXbool enabled;
  FXint cx,cy,a;
  if(!overflow || buttonSize<=0) return;
  if(hotButton && !underCursor()) hotButton=0;
  theme=getApp()->getTheme();
  for(i=1; i<=3; i++){
    if(!getButtonBounds(i,x,y,w,h)) continue;
    enabled=(i==1)?scrollBack:(i==2)?scrollForward:true;
    face=theme->color(ROLE_BUTTON);
    if(hotButton==i && enabled){
      face=theme->color(ROLE_BUTTON,THEME_STATE_HOVER);
      dc.setForeground(face);
      dc.fillRectangle(x+1,y+1,w-2,h-2);
      }
    arrow=enabled ? theme->color(ROLE_TEXT) : theme->color(ROLE_TEXT_DISABLED);
    dc.setForeground(arrow);
    cx=x+w/2;
    cy=y+h/2;
    a=FXMAX(3,buttonSize/5);
    if(options&TABBOOK_SIDEWAYS){
      if(i==1){
        points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy+a);
        points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy+a);
        points[2].x=(FXshort)(cx);   points[2].y=(FXshort)(cy-a);
        }
      else if(i==2){
        points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy-a);
        points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy-a);
        points[2].x=(FXshort)(cx);   points[2].y=(FXshort)(cy+a);
        }
      else if(options&TABBOOK_BOTTOMTABS){
        points[0].x=(FXshort)(cx+a); points[0].y=(FXshort)(cy-a);
        points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy+a);
        points[2].x=(FXshort)(cx-a); points[2].y=(FXshort)(cy);
        }
      else{
        points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy-a);
        points[1].x=(FXshort)(cx-a); points[1].y=(FXshort)(cy+a);
        points[2].x=(FXshort)(cx+a); points[2].y=(FXshort)(cy);
        }
      }
    else{
      if(i==1){
        points[0].x=(FXshort)(cx+a); points[0].y=(FXshort)(cy-a);
        points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy+a);
        points[2].x=(FXshort)(cx-a); points[2].y=(FXshort)(cy);
        }
      else if(i==2){
        points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy-a);
        points[1].x=(FXshort)(cx-a); points[1].y=(FXshort)(cy+a);
        points[2].x=(FXshort)(cx+a); points[2].y=(FXshort)(cy);
        }
      else{
        points[0].x=(FXshort)(cx-a); points[0].y=(FXshort)(cy-a/2);
        points[1].x=(FXshort)(cx+a); points[1].y=(FXshort)(cy-a/2);
        points[2].x=(FXshort)(cx);   points[2].y=(FXshort)(cy+a/2);
        }
      }
    dc.fillPolygon(points,3);
    }
  }


// Get width
FXint FXTabBar::getDefaultWidth(){
  FXint w,wtabs,maxtabw,t,ntabs;
  FXuint hints;
  FXWindow *child;

  // Left or right tabs
  if(options&TABBOOK_SIDEWAYS){
    wtabs=0;
    for(child=getFirst(); child; child=child->getNext()){
      if(child->shown()){
        hints=child->getLayoutHints();
        if(hints&LAYOUT_FIX_WIDTH) t=child->getWidth()-2; else t=child->getDefaultWidth()-2;
        if(t>wtabs) wtabs=t;
        }
      }
    w=wtabs;
    }

  // Top or bottom tabs
  else{
    wtabs=maxtabw=ntabs=0;
    for(child=getFirst(); child; child=child->getNext()){
      if(child->shown()){
        hints=child->getLayoutHints();
        if(hints&LAYOUT_FIX_WIDTH) t=child->getWidth(); else t=child->getDefaultWidth();
        if(t>maxtabw) maxtabw=t;
        wtabs+=t;
        ntabs++;
        }
      }
    if(options&PACK_UNIFORM_WIDTH) wtabs=ntabs*maxtabw;
    w=wtabs+5;
    }
  return w+padleft+padright+(border<<1);
  }


// Get height
FXint FXTabBar::getDefaultHeight(){
  FXint h,htabs,maxtabh,t,ntabs;
  FXuint hints;
  FXWindow *child;

  // Left or right tabs
  if(options&TABBOOK_SIDEWAYS){
    htabs=maxtabh=ntabs=0;
    for(child=getFirst(); child; child=child->getNext()){
      if(child->shown()){
        hints=child->getLayoutHints();
        if(hints&LAYOUT_FIX_HEIGHT) t=child->getHeight(); else t=child->getDefaultHeight();
        if(t>maxtabh) maxtabh=t;
        htabs+=t;
        ntabs++;
        }
      }
    if(options&PACK_UNIFORM_HEIGHT) htabs=ntabs*maxtabh;
    h=htabs+5;
    }

  // Top or bottom tabs
  else{
    htabs=0;
    for(child=getFirst(); child; child=child->getNext()){
      if(child->shown()){
        hints=child->getLayoutHints();
        if(hints&LAYOUT_FIX_HEIGHT) t=child->getHeight()-2; else t=child->getDefaultHeight()-2;
        if(t>htabs) htabs=t;
        }
      }
    h=htabs;
    }
  return h+padtop+padbottom+(border<<1);
  }


// Recalculate layout
void FXTabBar::layout(){
  FXint i,n,firsttab,lasttab,curfirst,w,h,maxtabw,maxtabh,total,avail,viewstart,viewlen,pos;
  FXWindow *raisetab=nullptr;
  FXWindow *tab;
  FXuint hints;
  FXbool sideways=(options&TABBOOK_SIDEWAYS)!=0;
  FXint newcurrent=-1;
  FXint innerx=border+padleft;
  FXint innery=border+padtop;
  FXint innerw=width-padleft-padright-(border<<1);
  FXint innerh=height-padtop-padbottom-(border<<1);

  if(innerw<0) innerw=0;
  if(innerh<0) innerh=0;

  n=numChildren();
  FXArray<FXint> nat(n),mins(n),len(n),cum(n+1);
  FXArray<FXbool> vis(n);
  for(i=0; i<n; i++){ nat[i]=mins[i]=len[i]=0; vis[i]=false; }

  // Measure tabs again
  maxtabw=maxtabh=0;
  for(tab=getFirst(),i=0; tab; tab=tab->getNext(),i++){
    if(tab->shown()){
      hints=tab->getLayoutHints();
      if(newcurrent<0 || i<=current) newcurrent=i;
      if(hints&LAYOUT_FIX_WIDTH) w=tab->getWidth(); else w=tab->getDefaultWidth();
      if(hints&LAYOUT_FIX_HEIGHT) h=tab->getHeight(); else h=tab->getDefaultHeight();
      if(w>maxtabw) maxtabw=w;
      if(h>maxtabh) maxtabh=h;
      if(0<=i && i<n) vis[i]=true;
      }
    }

  // Changes current only if old current no longer visible
  if(newcurrent!=current) reveal=true;
  current=newcurrent;
  if(current<0){
    overflow=false;
    buttonSize=0;
    shift=0;
    stripX=innerx; stripY=innery; stripW=innerw; stripH=innerh;
    flags&=~FLAG_DIRTY;
    return;
    }

  // Natural and minimum tab lengths along the strip axis
  for(tab=getFirst(),i=0; tab; tab=tab->getNext(),i++){
    if(vis[i]){
      hints=tab->getLayoutHints();
      if(sideways){
        if(hints&LAYOUT_FIX_HEIGHT) nat[i]=tab->getHeight();
        else if(options&PACK_UNIFORM_HEIGHT) nat[i]=maxtabh;
        else nat[i]=tab->getDefaultHeight();
        mins[i]=nat[i];
        }
      else{
        if(hints&LAYOUT_FIX_WIDTH) nat[i]=tab->getWidth();
        else if(options&PACK_UNIFORM_WIDTH) nat[i]=maxtabw;
        else nat[i]=tab->getDefaultWidth();
        if(hints&LAYOUT_FIX_WIDTH) mins[i]=nat[i];
        else if(tab->isMemberOf(FXMETACLASS(FXTabItem))) mins[i]=FXMIN(nat[i],static_cast<FXTabItem*>(tab)->getMinWidth());
        else mins[i]=FXMIN(nat[i],scale(48));
        }
      }
    }

  // Strip band and viewport geometry
  FXint stripstart=sideways?innery:innerx;
  FXint striplen=sideways?innerh:innerw;
  if(lastStripLen!=striplen) reveal=true;
  lastStripLen=striplen;

  avail=FXMAX(0,striplen-6);
  overflow=fitTabs(len.data(),nat.data(),mins.data(),n,avail,sideways);
  buttonSize=0;
  if(overflow){
    FXint bs=FXMAX(metric(METRIC_ROW_HEIGHT),scale(20));
    if(striplen>3*bs+6){
      buttonSize=bs;
      FXint u2=FXMAX(0,striplen-3*buttonSize-6);
      fitTabs(len.data(),nat.data(),mins.data(),n,u2,sideways);
      viewstart=stripstart+buttonSize+2;
      viewlen=FXMAX(0,striplen-3*buttonSize-4);
      if(!sideways){
        for(i=0; i<n; i++) if(vis[i] && len[i]>u2) len[i]=FXMAX(1,u2);
        }
      }
    else{
      FXint u2=FXMAX(0,striplen-6);
      fitTabs(len.data(),nat.data(),mins.data(),n,u2,sideways);
      viewstart=stripstart+2;
      viewlen=FXMAX(0,striplen-4);
      if(!sideways){
        for(i=0; i<n; i++) if(vis[i] && len[i]>u2) len[i]=FXMAX(1,u2);
        }
      }
    }
  else{
    viewstart=stripstart+2;
    viewlen=FXMAX(0,striplen-4);
    }

  // Strip band used by the overflow buttons
  if(sideways){
    stripX=(options&TABBOOK_BOTTOMTABS) ? width-padright-border-maxtabw : innerx;
    stripY=innery;
    stripW=maxtabw;
    stripH=innerh;
    }
  else{
    stripX=innerx;
    stripY=border+padtop;
    stripW=innerw;
    stripH=maxtabh;
    }

  // Cumulative offsets of all visible tabs
  cum[0]=0;
  for(i=0; i<n; i++) cum[i+1]=cum[i]+(vis[i]?len[i]:0);
  total=cum[n];

  firsttab=lasttab=-1;
  for(i=0; i<n; i++){
    if(vis[i]){
      if(firsttab<0) firsttab=i;
      lasttab=i;
      }
    }

  curfirst=firsttab;
  if(total<=viewlen){
    if(overflow){
      overflow=false;
      buttonSize=0;
      viewstart=stripstart+2;
      viewlen=FXMAX(0,striplen-4);
      }
    shift=0;
    scrollStep=0;
    reveal=false;
    }
  else{
    // Find the first tab at the current viewport start
    FXint startpos=-shift;
    if(startpos<0) startpos=0;
    if(startpos>total) startpos=total;
    curfirst=-1;
    for(i=0; i<n; i++){
      if(vis[i] && cum[i]+len[i]>startpos){ curfirst=i; break; }
      }
    if(curfirst<0) curfirst=lasttab;

    // Apply pending arrow/wheel scroll steps to whole tabs
    if(scrollStep!=0){
      FXint steps=scrollStep;
      scrollStep=0;
      while(0<steps){
        FXint t=curfirst;
        do{ t++; }while(t<n && !vis[t]);
        if(t>=n) break;
        curfirst=t;
        steps--;
        }
      while(steps<0){
        FXint t=curfirst;
        do{ t--; }while(0<=t && !vis[t]);
        if(t<0) break;
        curfirst=t;
        steps++;
        }
      }

    // Snap the viewport to a tab boundary
    shift=-cum[curfirst];

    // Bring the current tab fully into view when needed
    if(reveal){
      FXint cstart=cum[current];
      FXint cend=cstart+len[current];
      if(cstart+shift<0 || cend+shift>viewlen){
        if(cstart+shift<0 || cend-cstart>=viewlen){
          curfirst=current;
          }
        else{
          FXint f=current;
          for(;;){
            FXint t=f;
            do{ t--; }while(0<=t && !vis[t]);
            if(t<0) break;
            if(cend-cum[t]<=viewlen) f=t; else break;
            }
          curfirst=f;
          }
        shift=-cum[curfirst];
        }
      reveal=false;
      }
    }

  // Scroll availability for button state
  scrollBack=(firsttab<curfirst);
  scrollForward=(cum[lasttab]+len[lasttab]>cum[curfirst]+viewlen);

  // Place all of the children
  for(tab=getFirst(),i=0; tab; tab=tab->getNext(),i++){
    if(vis[i]){
      hints=tab->getLayoutHints();
      pos=cum[i]-cum[curfirst];
      FXbool onscreen=(0<=pos && pos+len[i]<=viewlen);
      if(sideways){
        if(hints&LAYOUT_FIX_WIDTH) w=tab->getWidth();
        else if(options&PACK_UNIFORM_WIDTH) w=maxtabw;
        else w=tab->getDefaultWidth();
        h=len[i];
        if(onscreen){
          FXint y=viewstart+pos+(i==current?0:2);
          if(options&TABBOOK_BOTTOMTABS)
            tab->position(i==current ? -2 : -4,y,w,h);
          else
            tab->position(i==current ? width-w+2 : width-w+4,y,w,h);
          }
        else{
          tab->position((options&TABBOOK_BOTTOMTABS) ? width+8 : -w-8,viewstart,w,h);
          }
        }
      else{
        if(hints&LAYOUT_FIX_HEIGHT) h=tab->getHeight();
        else if(options&PACK_UNIFORM_HEIGHT) h=maxtabh;
        else h=tab->getDefaultHeight();
        w=len[i];
        if(onscreen){
          FXint x=viewstart+pos+(i==current?0:2);
          if(options&TABBOOK_BOTTOMTABS)
            tab->position(x,i==current ? -2 : -4,w,h);
          else
            tab->position(x,i==current ? height-h+2 : height-h+4,w,h);
          }
        else{
          tab->position(viewstart,(options&TABBOOK_BOTTOMTABS) ? height+8 : -h-8,w,h);
          }
        }
      if(i<current) tab->raise();
      else if(i>current) tab->lower();
      else raisetab=tab;
      }
    }

  // Raise active tab
  if(raisetab) raisetab->raise();

  flags&=~FLAG_DIRTY;
  }


// Set current subwindow
void FXTabBar::setCurrent(FXint index,FXbool notify){
  if(index!=current && 0<=index && index<numChildren()){
    current=index;
    reveal=true;
    recalc();
    update();
    if(notify && target){ target->tryHandle(this,FXSEL(SEL_COMMAND,message),(void*)(FXival)current); }
    }
  }


// Handle repaint
long FXTabBar::onPaint(FXObject*,FXSelector,void* ptr){
  FXEvent *ev=(FXEvent*)ptr;
  FXDCWindow dc(this,ev);
  FXTheme *theme=getApp()->getTheme();
  if(0<theme->metric(METRIC_CORNER_RADIUS,getDisplayScale())){
    // The strip behind the tabs is chrome, lighter than the page: the tabs
    // and the empty strip share the button face, as in GTK
    dc.setForeground(theme->color(ROLE_BUTTON));
    dc.fillRectangle(ev->rect.x,ev->rect.y,ev->rect.w,ev->rect.h);
    dc.setForeground(theme->color(ROLE_BORDER));
    if(options&TABBOOK_SIDEWAYS){
      if(options&TABBOOK_BOTTOMTABS) dc.fillRectangle(0,0,1,height);
      else dc.fillRectangle(width-1,0,1,height);
      }
    else{
      if(options&TABBOOK_BOTTOMTABS) dc.fillRectangle(0,0,width,1);
      else dc.fillRectangle(0,height-1,width,1);
      }
    }
  else{
    dc.setForeground(backColor);
    dc.fillRectangle(ev->rect.x,ev->rect.y,ev->rect.w,ev->rect.h);
    drawFrame(dc,0,0,width,height);
    }
  paintOverflowButtons(dc);
  return 1;
  }


// Focus moved to next visible tab
long FXTabBar::onFocusNext(FXObject*,FXSelector,void* ptr){
  FXWindow *child=getFocus();
  if(child) child=child->getNext(); else child=getFirst();
  while(child && !child->shown()) child=child->getNext();
  if(child){
    setCurrent(indexOfChild(child),true);
    child->handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr);
    return 1;
    }
  return 0;
  }


// Focus moved to previous visible tab
long FXTabBar::onFocusPrev(FXObject*,FXSelector,void* ptr){
  FXWindow *child=getFocus();
  if(child) child=child->getPrev(); else child=getLast();
  while(child && !child->shown()) child=child->getPrev();
  if(child){
    setCurrent(indexOfChild(child),true);
    child->handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr);
    return 1;
    }
  return 0;
  }


// Focus moved up
long FXTabBar::onFocusUp(FXObject*,FXSelector,void* ptr){
  if(options&TABBOOK_SIDEWAYS){
    return handle(this,FXSEL(SEL_FOCUS_PREV,0),ptr);
    }
  return 0;
  }


// Focus moved down
long FXTabBar::onFocusDown(FXObject*,FXSelector,void* ptr){
  if(options&TABBOOK_SIDEWAYS){
    return handle(this,FXSEL(SEL_FOCUS_NEXT,0),ptr);
    }
  return 0;
  }


// Focus moved left
long FXTabBar::onFocusLeft(FXObject*,FXSelector,void* ptr){
  if(!(options&TABBOOK_SIDEWAYS)){
    return handle(this,FXSEL(SEL_FOCUS_PREV,0),ptr);
    }
  return 0;
  }


// Focus moved right
long FXTabBar::onFocusRight(FXObject*,FXSelector,void* ptr){
  if(!(options&TABBOOK_SIDEWAYS)){
    return handle(this,FXSEL(SEL_FOCUS_NEXT,0),ptr);
    }
  return 0;
  }


// Button pressed
long FXTabBar::onLeftBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent *event=(FXEvent*)ptr;
  if(isEnabled()){
    FXint which=getButtonAt(event->win_x,event->win_y);
    if(0<which){
      if(which==1) scrollTabs(-1);
      else if(which==2) scrollTabs(1);
      else showOverflowMenu();
      return 1;
      }
    }
  return 0;
  }


// Button released
long FXTabBar::onLeftBtnRelease(FXObject*,FXSelector,void* ptr){
  FXEvent *event=(FXEvent*)ptr;
  if(isEnabled() && 0<getButtonAt(event->win_x,event->win_y)) return 1;
  return 0;
  }


// Mouse moved
long FXTabBar::onMotion(FXObject*,FXSelector,void* ptr){
  FXEvent *event=(FXEvent*)ptr;
  FXint which=getButtonAt(event->win_x,event->win_y);
  if(which!=hotButton){
    hotButton=which;
    update();
    }
  return 0<which;
  }


// Mouse left window
long FXTabBar::onLeave(FXObject* sender,FXSelector sel,void* ptr){
  if(hotButton){
    hotButton=0;
    update();
    }
  return FXWindow::onLeave(sender,sel,ptr);
  }


// Mouse wheel scrolls tabs when the pointer is over the strip
long FXTabBar::onMouseWheel(FXObject*,FXSelector,void* ptr){
  FXEvent *event=(FXEvent*)ptr;
  if(isEnabled() && overflow && buttonSize>0){
    FXint x,y,steps;
    getRoot()->translateCoordinatesTo(x,y,this,event->root_x,event->root_y);
    if(stripX<=x && x<stripX+stripW && stripY<=y && y<stripY+stripH){
      if(event->code!=0){
        steps=FXABS(event->code)/120;
        if(steps<1) steps=1;
        scrollTabs(event->code>0 ? -steps : steps);
        return 1;
        }
      }
    }
  return 0;
  }


// Update value from a message
long FXTabBar::onCmdSetValue(FXObject*,FXSelector,void* ptr){
  setCurrent((FXint)(FXival)ptr);
  return 1;
  }


// Update value from a message
long FXTabBar::onCmdSetIntValue(FXObject*,FXSelector,void* ptr){
  setCurrent(*((FXint*)ptr));
  return 1;
  }


// Obtain value from text field
long FXTabBar::onCmdGetIntValue(FXObject*,FXSelector,void* ptr){
  *((FXint*)ptr)=getCurrent();
  return 1;
  }


// Open item
long FXTabBar::onCmdOpen(FXObject*,FXSelector sel,void*){
  setCurrent(FXSELID(sel)-ID_OPEN_FIRST,true);
  return 1;
  }


// Update the nth button
long FXTabBar::onUpdOpen(FXObject* sender,FXSelector sel,void*){
  sender->handle(this,((FXSELID(sel)-ID_OPEN_FIRST)==current)?FXSEL(SEL_COMMAND,ID_CHECK):FXSEL(SEL_COMMAND,ID_UNCHECK),nullptr);
  return 1;
  }


// The sender of the message is the item to open up
long FXTabBar::onCmdOpenItem(FXObject* sender,FXSelector,void*){
  setCurrent(indexOfChild((FXWindow*)sender),true);
  return 1;
  }


// Get tab style
FXuint FXTabBar::getTabStyle() const {
  return (options&TABBOOK_MASK);
  }


// Set tab style
void FXTabBar::setTabStyle(FXuint style){
  FXuint opts=(options&~TABBOOK_MASK) | (style&TABBOOK_MASK);
  if(options!=opts){
    options=opts;
    shift=0;
    scrollStep=0;
    hotButton=0;
    reveal=true;
    recalc();
    update();
    }
  }


// Save object to stream
void FXTabBar::save(FXStream& store) const {
  FXPacker::save(store);
  store << current;
  }


// Load object from stream
void FXTabBar::load(FXStream& store){
  FXPacker::load(store);
  store >> current;
  shift=0;
  scrollStep=0;
  reveal=true;
  }


// Destructor
FXTabBar::~FXTabBar(){
  delete overflowMenu;
  overflowMenu=nullptr;
  }

}
