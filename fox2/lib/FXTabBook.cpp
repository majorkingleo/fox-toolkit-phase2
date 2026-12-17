/********************************************************************************
*                                                                               *
*                         T a b   B o o k   W i d g e t                         *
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
#include "FXFont.h"
#include "FXEvent.h"
#include "FXWindow.h"
#include "FXDCWindow.h"
#include "FXApp.h"
#include "FXIcon.h"
#include "FXTabItem.h"
#include "FXTabBook.h"

/*
  Notes:
  - Should focus go to tab items?
  - Should callbacks come from tab items?
  - Should redesign this stuff a little.
  - Tab items should observe various border styles.
  - TAB/TABTAB should go into content, arrow keys navigate between tabs.
  - FXTabBook: pane's hints make no sense to observe
  - We hide the panes in FXTabBook.  This way, we don't have to change
    the position of each pane when the FXTabBook itself changes.
    Only the active pane needs to be resized, leading to much faster
    layouts.
*/

#define TABBOOK_MASK       (TABBOOK_SIDEWAYS|TABBOOK_BOTTOMTABS)
#define REVEAL_PIXELS      20

using namespace FX;

/*******************************************************************************/

namespace FX {

FXDEFMAP(FXTabBook) FXTabBookMap[]={
  FXMAPFUNC(SEL_PAINT,0,FXTabBook::onPaint),
  FXMAPFUNC(SEL_FOCUS_NEXT,0,FXTabBook::onFocusNext),
  FXMAPFUNC(SEL_FOCUS_PREV,0,FXTabBook::onFocusPrev),
  FXMAPFUNC(SEL_FOCUS_UP,0,FXTabBook::onFocusUp),
  FXMAPFUNC(SEL_FOCUS_DOWN,0,FXTabBook::onFocusDown),
  FXMAPFUNC(SEL_FOCUS_LEFT,0,FXTabBook::onFocusLeft),
  FXMAPFUNC(SEL_FOCUS_RIGHT,0,FXTabBook::onFocusRight),
  FXMAPFUNC(SEL_COMMAND,FXTabBar::ID_OPEN_ITEM,FXTabBook::onCmdOpenItem),
  };


// Object implementation
FXIMPLEMENT(FXTabBook,FXTabBar,FXTabBookMap,ARRAYNUMBER(FXTabBookMap))


// Make a tab book
FXTabBook::FXTabBook(FXComposite* p,FXObject* tgt,FXSelector sel,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FXTabBar(p,tgt,sel,opts,x,y,w,h,pl,pr,pt,pb){
  }


// Number of tab/page pairs
FXint FXTabBook::getNumTabs() const {
  return numChildren()>>1;
  }


// Return tab item at the given tab index
FXWindow* FXTabBook::getTabItem(FXint index) const {
  FXWindow *tab;
  if(index<0) return nullptr;
  for(tab=getFirst(); tab && tab->getNext(); tab=tab->getNext()->getNext()){
    if(index--==0) return tab;
    }
  return nullptr;
  }


// Get width
FXint FXTabBook::getDefaultWidth(){
  FXint w,wtabs,maxtabw,wpnls,t,ntabs;
  FXWindow *tab,*pane;
  FXuint hints;

  // Left or right tabs
  if(options&TABBOOK_SIDEWAYS){
    wtabs=wpnls=0;
    for(tab=getFirst(); tab && tab->getNext(); tab=tab->getNext()->getNext()){
      pane=tab->getNext();
      if(tab->shown()){
        hints=tab->getLayoutHints();
        if(hints&LAYOUT_FIX_WIDTH) t=tab->getWidth()-2; else t=tab->getDefaultWidth()-2;
        if(t>wtabs) wtabs=t;
        t=pane->getDefaultWidth();
        if(t>wpnls) wpnls=t;
        }
      }
    w=wtabs+wpnls;
    }

  // Top or bottom tabs
  else{
    wtabs=wpnls=maxtabw=ntabs=0;
    for(tab=getFirst(); tab && tab->getNext(); tab=tab->getNext()->getNext()){
      pane=tab->getNext();
      if(tab->shown()){
        hints=tab->getLayoutHints();
        if(hints&LAYOUT_FIX_WIDTH) t=tab->getWidth(); else t=tab->getDefaultWidth();
        if(t>maxtabw) maxtabw=t;
        wtabs+=t;
        t=pane->getDefaultWidth();
        if(t>wpnls) wpnls=t;
        ntabs++;
        }
      }
    if(options&PACK_UNIFORM_WIDTH) wtabs=ntabs*maxtabw;
    wtabs+=5;
    w=FXMAX(wtabs,wpnls);
    }
  return w+padleft+padright+(border<<1);
  }


// Get height
FXint FXTabBook::getDefaultHeight(){
  FXint h,htabs,maxtabh,hpnls,t,ntabs;
  FXWindow *tab,*pane;
  FXuint hints;

  // Left or right tabs
  if(options&TABBOOK_SIDEWAYS){
    htabs=hpnls=maxtabh=ntabs=0;
    for(tab=getFirst(); tab && tab->getNext(); tab=tab->getNext()->getNext()){
      pane=tab->getNext();
      if(tab->shown()){
        hints=tab->getLayoutHints();
        if(hints&LAYOUT_FIX_HEIGHT) t=tab->getHeight(); else t=tab->getDefaultHeight();
        if(t>maxtabh) maxtabh=t;
        htabs+=t;
        t=pane->getDefaultHeight();
        if(t>hpnls) hpnls=t;
        ntabs++;
        }
      }
    if(options&PACK_UNIFORM_HEIGHT) htabs=ntabs*maxtabh;
    htabs+=5;
    h=FXMAX(htabs,hpnls);
    }

  // Top or bottom tabs
  else{
    htabs=hpnls=0;
    for(tab=getFirst(); tab && tab->getNext(); tab=tab->getNext()->getNext()){
      pane=tab->getNext();
      if(tab->shown()){
        hints=tab->getLayoutHints();
        if(hints&LAYOUT_FIX_HEIGHT) t=tab->getHeight()-2; else t=tab->getDefaultHeight()-2;
        if(t>htabs) htabs=t;
        t=pane->getDefaultHeight();
        if(t>hpnls) hpnls=t;
        }
      }
    h=htabs+hpnls;
    }
  return h+padtop+padbottom+(border<<1);
  }


// Recalculate layout
void FXTabBook::layout(){
  FXint i,n,firsttab,lasttab,curfirst,w,h,maxtabw,maxtabh,total,avail,viewstart,viewlen,pos;
  FXint px,py,pw,ph,innerx,innery,innerw,innerh,stripstart,striplen;
  FXWindow *raisepane=nullptr;
  FXWindow *raisetab=nullptr;
  FXWindow *pane,*tab;
  FXuint hints;
  FXbool sideways=(options&TABBOOK_SIDEWAYS)!=0;
  FXint newcurrent=-1;

  innerx=border+padleft;
  innery=border+padtop;
  innerw=width-padleft-padright-(border<<1);
  innerh=height-padtop-padbottom-(border<<1);
  if(innerw<0) innerw=0;
  if(innerh<0) innerh=0;

  n=numChildren()>>1;
  FXArray<FXint> nat(n),mins(n),len(n),cum(n+1);
  FXArray<FXbool> vis(n);
  for(i=0; i<n; i++){ nat[i]=mins[i]=len[i]=0; vis[i]=false; }

  // Measure tabs again
  maxtabw=maxtabh=0;
  for(tab=getFirst(),i=0; tab && tab->getNext(); tab=tab->getNext()->getNext(),i++){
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
  for(tab=getFirst(),i=0; tab && tab->getNext(); tab=tab->getNext()->getNext(),i++){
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

  // Panel and strip band geometry
  if(sideways){
    px=(options&TABBOOK_BOTTOMTABS) ? border+padleft : border+padleft+maxtabw-2;
    py=border+padtop;
    pw=innerw-maxtabw+2;
    ph=innerh;
    stripstart=py;
    striplen=ph;
    stripX=(options&TABBOOK_BOTTOMTABS) ? width-padright-border-maxtabw : innerx;
    stripY=innery;
    stripW=maxtabw;
    stripH=innerh;
    }
  else{
    px=border+padleft;
    py=(options&TABBOOK_BOTTOMTABS) ? border+padtop : border+padtop+maxtabh-2;
    pw=innerw;
    ph=innerh-maxtabh+2;
    stripstart=px;
    striplen=pw;
    stripX=innerx;
    stripY=(options&TABBOOK_BOTTOMTABS) ? height-padbottom-border-maxtabh : border+padtop;
    stripW=innerw;
    stripH=maxtabh;
    }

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
  for(tab=getFirst(),i=0; tab && tab->getNext(); tab=tab->getNext()->getNext(),i++){
    pane=tab->getNext();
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
            tab->position(i==current ? px+pw-2 : px+pw-4,y,w,h);
          else
            tab->position(i==current ? px-w+2 : px-w+4,y,w,h);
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
            tab->position(x,i==current ? py+ph-2 : py+ph-4,w,h);
          else
            tab->position(x,i==current ? py-h+2 : py-h+4,w,h);
          }
        else{
          tab->position(viewstart,(options&TABBOOK_BOTTOMTABS) ? height+8 : -h-8,w,h);
          }
        }
      if(i==current){
        pane->position(px,py,pw,ph);
        pane->show();
        raisepane=pane;
        raisetab=tab;
        }
      else{
        pane->hide();
        }
      if(i<current) tab->raise();
      else if(i>current) tab->lower();
      }
    else{
      pane->hide();
      }
    }

  // Hide spurious last tab
  if(tab) tab->resize(0,0);

  // Raise tab over panel and panel over all other tabs
  if(raisepane) raisepane->raise();
  if(raisetab) raisetab->raise();

  flags&=~FLAG_DIRTY;
  }


// The sender of the message is the item to open up
long FXTabBook::onCmdOpenItem(FXObject* sender,FXSelector,void*){
  setCurrent(indexOfChild((FXWindow*)sender)>>1,true);
  return 1;
  }


// Set current subwindow
void FXTabBook::setCurrent(FXint index,FXbool notify){
  if(index!=current && 0<=index && index<(numChildren()>>1)){
    current=index;
    reveal=true;
    recalc();
    update();
    if(notify && target){ target->tryHandle(this,FXSEL(SEL_COMMAND,message),(void*)(FXival)current); }
    }
  }


// Handle repaint
long FXTabBook::onPaint(FXObject*,FXSelector,void* ptr){
  FXEvent *ev=(FXEvent*)ptr;
  FXDCWindow dc(this,ev);
  FXTheme *theme=getApp()->getTheme();
  if(0<theme->metric(METRIC_CORNER_RADIUS,getDisplayScale())){
    // The band that carries the tabs is chrome and lighter than the page, so
    // the strip keeps running behind the empty space right of the last tab
    dc.setForeground(theme->color(ROLE_SURFACE));
    dc.fillRectangle(ev->rect.x,ev->rect.y,ev->rect.w,ev->rect.h);
    FXWindow *firstchild=getFirst();
    FXWindow *pane=firstchild?firstchild->getNext():nullptr;
    if(pane){
      FXint bx,by,bw,bh;
      if(options&TABBOOK_SIDEWAYS){
        if(options&TABBOOK_BOTTOMTABS){ bx=pane->getX()+pane->getWidth(); by=0; bw=width-bx; bh=height; }
        else{ bx=0; by=0; bw=pane->getX(); bh=height; }
        }
      else{
        if(options&TABBOOK_BOTTOMTABS){ bx=0; by=pane->getY()+pane->getHeight(); bw=width; bh=height-by; }
        else{ bx=0; by=0; bw=width; bh=pane->getY(); }
        }
      dc.setForeground(theme->color(ROLE_BUTTON));
      dc.fillRectangle(bx,by,bw,bh);
      }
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


// Focus moved to next tab
long FXTabBook::onFocusNext(FXObject*,FXSelector,void* ptr){
  FXWindow *child=getFocus();
  FXint which;
  if(child){
    child=child->getNext();
    if(!child) return 0;
    which=indexOfChild(child);
    if(which&1){
      child=child->getNext();
      which++;
      }
    }
  else{
    child=getFirst();
    which=0;
    }
  while(child && child->getNext() && !(child->shown() && child->isEnabled())){
    child=child->getNext()->getNext();
    which+=2;
    }
  if(child){
    setCurrent(which>>1,true);
    child->handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr);
    return 1;
    }
  return 0;
  }


// Focus moved to previous
long FXTabBook::onFocusPrev(FXObject*,FXSelector,void* ptr){
  FXWindow *child=getFocus();
  FXint which;
  if(child){
    child=child->getPrev();
    if(!child) return 0;
    which=indexOfChild(child);
    }
  else{
    child=getLast();
    if(!child) return 0;
    which=indexOfChild(child);
    }
  if(which&1){
    child=child->getPrev();
    }
  while(child && child->getPrev() && !(child->shown() && child->isEnabled())){
    child=child->getPrev()->getPrev();
    which-=2;
    }
  if(child){
    setCurrent(which>>1,true);
    child->handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr);
    return 1;
    }
  return 0;
  }


// Focus moved up
long FXTabBook::onFocusUp(FXObject*,FXSelector,void* ptr){
  if(options&TABBOOK_SIDEWAYS){
    return handle(this,FXSEL(SEL_FOCUS_PREV,0),ptr);
    }
  if(getFocus()){
    FXWindow *child=nullptr;
    if(indexOfChild(getFocus())&1){     // We're on a panel
      if(!(options&TABBOOK_BOTTOMTABS)) child=getFocus()->getPrev();
      }
    else{                               // We're on a tab
      if(options&TABBOOK_BOTTOMTABS) child=getFocus()->getNext();
      }
    if(child){
      if(child->handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr)) return 1;
      if(child->handle(this,FXSEL(SEL_FOCUS_UP,0),ptr)) return 1;
      }
    }
  return 0;
  }


// Focus moved down
long FXTabBook::onFocusDown(FXObject*,FXSelector,void* ptr){
  if(options&TABBOOK_SIDEWAYS){
    return handle(this,FXSEL(SEL_FOCUS_NEXT,0),ptr);
    }
  if(getFocus()){
    FXWindow *child=nullptr;
    if(indexOfChild(getFocus())&1){     // We're on a panel
      if(options&TABBOOK_BOTTOMTABS) child=getFocus()->getPrev();
      }
    else{                               // We're on a tab
      if(!(options&TABBOOK_BOTTOMTABS)) child=getFocus()->getNext();
      }
    if(child){
      if(child->handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr)) return 1;
      if(child->handle(this,FXSEL(SEL_FOCUS_DOWN,0),ptr)) return 1;
      }
    }
  return 0;
  }


// Focus moved left
long FXTabBook::onFocusLeft(FXObject*,FXSelector,void* ptr){
  if(!(options&TABBOOK_SIDEWAYS)){
    return handle(this,FXSEL(SEL_FOCUS_PREV,0),ptr);
    }
  if(getFocus()){
    FXWindow *child=nullptr;
    if(indexOfChild(getFocus())&1){     // We're on a panel
      if(!(options&TABBOOK_BOTTOMTABS)) child=getFocus()->getPrev();
      }
    else{                               // We're on a tab
      if(options&TABBOOK_BOTTOMTABS) child=getFocus()->getNext();
      }
    if(child){
      if(child->handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr)) return 1;
      if(child->handle(this,FXSEL(SEL_FOCUS_LEFT,0),ptr)) return 1;
      }
    }
  return 0;
  }


// Focus moved right
long FXTabBook::onFocusRight(FXObject*,FXSelector,void* ptr){
  if(!(options&TABBOOK_SIDEWAYS)){
    return handle(this,FXSEL(SEL_FOCUS_NEXT,0),ptr);
    }
  if(getFocus()){
    FXWindow *child=nullptr;
    if(indexOfChild(getFocus())&1){     // We're on a panel
      if(options&TABBOOK_BOTTOMTABS) child=getFocus()->getPrev();
      }
    else{                               // We're on a tab
      if(!(options&TABBOOK_BOTTOMTABS)) child=getFocus()->getNext();
      }
    if(child){
      if(child->handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr)) return 1;
      if(child->handle(this,FXSEL(SEL_FOCUS_RIGHT,0),ptr)) return 1;
      }
    }
  return 0;
  }

}
