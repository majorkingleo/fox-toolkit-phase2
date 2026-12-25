/********************************************************************************
*                                                                               *
*                         T o o l   T i p   W i d g e t                         *
*                                                                               *
*********************************************************************************
* Copyright (C) 1998,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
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
#include "FXMutex.h"
#include "FXSize.h"
#include "FXPoint.h"
#include "FXRectangle.h"
#include "FXElement.h"
#include "FXArray.h"
#include "FXMetaClass.h"
#include "FXHash.h"
#include "FXStream.h"
#include "FXString.h"
#include "FXStringDictionary.h"
#include "FXSettings.h"
#include "FXRegistry.h"
#include "FXAccelTable.h"
#include "FXFont.h"
#include "FXCursor.h"
#include "FXEvent.h"
#include "FXWindow.h"
#include "FXDCWindow.h"
#include "FXApp.h"
#include "FXToolTip.h"
#include "fxpriv.h"
#include "fxplatformwindow.h"

/*
  Notes:
  - Initial colors are now obtained from FXApp and therefore
    from the system registry.
  - Do not assume root window is at (0,0); multi-monitor machines may
    have secondary monitor anywhere relative to primary display.
  - Text length dependent tooltip display by leonard@hipgraphics.com.
*/

#define TOPIC_CONSTRUCT 1000
#define TOPIC_DETAIL    1001
#define TOPIC_DEBUG     1002

#define HSPACE  4
#define VSPACE  2

using namespace FX;

/*******************************************************************************/

namespace FX {



// Padding for a themed tip; the classic tip keeps its fixed padding
static FXint tipHSPACE(FXWindow* win){
  FXTheme *theme=win->getApp()->getTheme();
  return 0<theme->metric(METRIC_CORNER_RADIUS,win->getDisplayScale()) ? FXMAX(theme->metric(METRIC_PADDING,win->getDisplayScale())/2,2) : HSPACE;
  }


static FXint tipVSPACE(FXWindow* win){
  FXTheme *theme=win->getApp()->getTheme();
  return 0<theme->metric(METRIC_CORNER_RADIUS,win->getDisplayScale()) ? FXMAX(theme->metric(METRIC_PADDING,win->getDisplayScale())/2,2) : VSPACE;
  }


// Map
FXDEFMAP(FXToolTip) FXToolTipMap[]={
  FXMAPFUNC(SEL_UPDATE,0,FXToolTip::onUpdate),
  FXMAPFUNC(SEL_PAINT,0,FXToolTip::onPaint),
  FXMAPFUNC(SEL_TIMEOUT,FXToolTip::ID_TIP_SHOW,FXToolTip::onTipShow),
  FXMAPFUNC(SEL_TIMEOUT,FXToolTip::ID_TIP_HIDE,FXToolTip::onTipHide),
  FXMAPFUNC(SEL_COMMAND,FXToolTip::ID_SETSTRINGVALUE,FXToolTip::onCmdSetStringValue),
  FXMAPFUNC(SEL_COMMAND,FXToolTip::ID_GETSTRINGVALUE,FXToolTip::onCmdGetStringValue),
  };


// Object implementation
FXIMPLEMENT(FXToolTip,FXShell,FXToolTipMap,ARRAYNUMBER(FXToolTipMap))


// Deserialization
FXToolTip::FXToolTip(){
  font=nullptr;
  textColor=0;
  popped=false;
  shapeRadius=0;
  shapeWidth=0;
  shapeHeight=0;
  }


// Create a toplevel window
FXToolTip::FXToolTip(FXApp* a,FXuint opts,FXint x,FXint y,FXint w,FXint h):FXShell(a,opts,x,y,w,h),label("Tooltip"){
  font=getApp()->getRoleFont(FONT_SMALL);
  textColor=getApp()->getTipforeColor();
  backColor=getApp()->getTipbackColor();
  popped=false;
  shapeRadius=0;
  shapeWidth=0;
  shapeHeight=0;
  }


// Shape the tip to the theme's rounded corners, so what lies under the corners
// shows through instead of the tool tip background; the shape is rebuilt only
// when the radius or the size changed.
void FXToolTip::shapeTip(){
  FXTheme *theme=getApp()->getTheme();
  FXint radius=theme->metric(METRIC_CORNER_RADIUS,getDisplayScale());
  FXint margin=shadowMargin();
  if(radius<=0){
    if(0<shapeRadius){
      shapeRadius=0;
      shapeWidth=0;
      shapeHeight=0;
      clearShape();
      }
    fxplatformSetWindowBackgroundAlpha(this,false);
    return;
    }
  if(shapeRadius!=radius || shapeWidth!=width-(margin<<1) || shapeHeight!=height-(margin<<1)){
    shapeRadius=radius;
    shapeWidth=width-(margin<<1);
    shapeHeight=height-(margin<<1);
    setCornerRadius(radius,margin,margin,shapeWidth,shapeHeight);
    // Present the tip through per-pixel alpha so its rounded corners keep
    // their antialiased outline instead of a hard window region cut
    fxplatformSetWindowBackgroundAlpha(this,true);
    }
  }


// Margin the tip carries for its drop shadow; zero where no shadow is drawn
FXint FXToolTip::shadowMargin() const {
  return getApp()->getStyle()->shadowMargin(getDisplayScale());
  }


// Tooltips do override-redirect
FXbool FXToolTip::doesOverrideRedirect() const {
  return true;
  }


// Tooltips do save-unders
FXbool FXToolTip::doesSaveUnder() const {
  return true;
  }


// Create window
void FXToolTip::create(){
  FXShell::create();
  font->create();
  }


// Detach window
void FXToolTip::detach(){
  FXShell::detach();
  font->detach();
  }


// Show window
void FXToolTip::show(){
  FXShell::show();
  // Shape after the shell is shown: on Wayland the surface of a popup comes
  // into being there, and every show creates a new one, so the remembered
  // radius and size must not skip the call and leave the corners uncut
  shapeRadius=0;
  shapeWidth=0;
  shapeHeight=0;
  shapeTip();
  raise();
  }


// Get default width
FXint FXToolTip::getDefaultWidth(){
  const FXchar *beg,*end;
  FXint w,tw=0;
  beg=label.text();
  if(beg){
    do{
      end=beg;
      while(*end!='\0' && *end!='\n') end++;
      if((w=font->getTextWidth(beg,end-beg))>tw) tw=w;
      beg=end+1;
      }
    while(*end!='\0');
    }
  return tw+tipHSPACE(this)*2+2+(shadowMargin()<<1);
  }


// Get default height
FXint FXToolTip::getDefaultHeight(){
  const FXchar *beg,*end;
  FXint th=0;
  beg=label.text();
  if(beg){
    do{
      end=beg;
      while(*end!='\0' && *end!='\n') end++;
      th+=font->getFontHeight();
      beg=end+1;
      }
    while(*end!='\0');
    }
  return th+tipVSPACE(this)*2+2+(shadowMargin()<<1);
  }


// Handle repaint
long FXToolTip::onPaint(FXObject*,FXSelector,void* ptr){
  FXEvent *ev=(FXEvent*)ptr;
  FXDCWindow dc(this,ev);
  const FXchar *beg,*end;
  FXint tx,ty;
  FXTheme *theme=getApp()->getTheme();
  FXStyle *style=getApp()->getStyle();
  FXint radius=theme->metric(METRIC_CORNER_RADIUS,getDisplayScale());
  FXint margin=shadowMargin();
  FXint x=margin;
  FXint y=margin;
  FXint w=width-(margin<<1);
  FXint h=height-(margin<<1);
  // Seed the surface with the border color where the corner is rounded: the
  // style blends the outline with what it finds, and the corner cut has to
  // keep the border color on the pixels it only partly covers
  dc.setForeground(0<radius?theme->color(ROLE_BORDER):backColor);
  dc.fillRectangle(ev->rect.x,ev->rect.y,ev->rect.w,ev->rect.h);
  dc.setFont(font);
  if(0<radius){
    shapeTip();
    style->drawShadow(dc,x,y,w,h,radius);
    style->drawRoundedRectangle(dc,x,y,w,h,radius,backColor,theme->color(ROLE_BORDER),1);
    }
  else{
    shapeTip();
    style->drawShadow(dc,x,y,w,h,0);
    dc.setForeground(textColor);
    dc.drawRectangle(x,y,w-1,h-1);
    }
  dc.setForeground(textColor);
  beg=label.text();
  if(beg){
    tx=x+1+tipHSPACE(this);
    ty=y+1+tipVSPACE(this)+font->getFontAscent();
    do{
      end=beg;
      while(*end!='\0' && *end!='\n') end++;
      dc.drawText(tx,ty,beg,end-beg);
      ty+=font->getFontHeight();
      beg=end+1;
      }
    while(*end!='\0');
    }
  return 1;
  }


// Automatically place tooltip
void FXToolTip::autoplace(){
  FXint x,y; FXuint state;
  getRoot()->getCursorPosition(x,y,state);
  place(x,y);
  }


// Update tooltip based on widget under cursor
long FXToolTip::onUpdate(FXObject* sender,FXSelector sel,void* ptr){

  // Regular GUI update
  FXWindow::onUpdate(sender,sel,ptr);

  // Ask the help source for a new status text first
  FXWindow *helpsource=getApp()->getCursorWindow();
  if(helpsource && helpsource->handle(this,FXSEL(SEL_QUERY_TIP,0),nullptr)){
    if(!popped){
      popped=true;
      if(!shown()){
        getApp()->addTimeout(this,ID_TIP_SHOW,getApp()->getToolTipPause());
        return 1;
        }
      autoplace();
      }
    return 1;
    }
  getApp()->removeTimeout(this,ID_TIP_SHOW);
  popped=false;
  hide();
  return 1;
  }


// Pop the tool tip now
long FXToolTip::onTipShow(FXObject*,FXSelector,void*){
  FXTRACE(TOPIC_DEBUG,"%s::onTipShow %p\n",getClassName(),this);
  if(!label.empty()){
    autoplace();
    show();
    if(!(options&TOOLTIP_PERMANENT)){
      FXTime timeoutns=getApp()->getToolTipTime();
      if(options&TOOLTIP_VARIABLE){
        timeoutns=timeoutns/4+(timeoutns*label.length())/64;
        }
      getApp()->addTimeout(this,ID_TIP_HIDE,timeoutns);
      }
    }
  return 1;
  }


// Tip should hide now
long FXToolTip::onTipHide(FXObject*,FXSelector,void*){
  FXTRACE(TOPIC_DEBUG,"%s::onTipHide %p\n",getClassName(),this);
  hide();
  return 1;
  }


// Change value
long FXToolTip::onCmdSetStringValue(FXObject*,FXSelector,void* ptr){
  setText(*((FXString*)ptr));
  return 1;
  }


// Obtain value
long FXToolTip::onCmdGetStringValue(FXObject*,FXSelector,void* ptr){
  *((FXString*)ptr)=getText();
  return 1;
  }


// Change text
void FXToolTip::setText(const FXString& text){
  if(label!=text){
    FXbool wasshown=shown();
    if(wasshown) hide();
    label=text;
    recalc();
    resize(getDefaultWidth(),getDefaultHeight());
    popped=false;       // If text changes, pop it up again
    if(wasshown){
      autoplace();
      show();
      popped=true;
      }
    update();
    }
  }


// Re-resolve the normal font for the window's monitor
void FXToolTip::applyTheme(FXTheme* theme){
  FXShell::applyTheme(theme);
  textColor=theme->color(ROLE_TOOLTIP_TEXT);
  backColor=theme->color(ROLE_TOOLTIP_BG);
  setFont(getApp()->retargetRoleFont(font,FONT_SMALL,getWindowDPI()));
  }


// Change the font
void FXToolTip::setFont(FXFont *fnt){
  if(!fnt){ fxerror("%s::setFont: NULL font specified.\n",getClassName()); }
  if(font!=fnt){
    font=fnt;
    recalc();
    update();
    }
  }


// Set text color
void FXToolTip::setTextColor(FXColor clr){
  if(clr!=textColor){
    textColor=clr;
    update();
    }
  }


// Save data
void FXToolTip::save(FXStream& store) const {
  FXShell::save(store);
  store << label;
  store << font;
  store << textColor;
  }


// Load data
void FXToolTip::load(FXStream& store){
  FXShell::load(store);
  store >> label;
  store >> font;
  store >> textColor;
  }


// Destroy label
FXToolTip::~FXToolTip(){
  getApp()->removeTimeout(this,ID_TIP_SHOW);
  getApp()->removeTimeout(this,ID_TIP_HIDE);
  font=(FXFont*)-1L;
  }

}
