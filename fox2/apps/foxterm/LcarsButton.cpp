/********************************************************************************
*                                                                               *
*                         L C A R S   B u t t o n s                             *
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
#include "LcarsButton.h"
#include "LcarsPalette.h"

using namespace FX;

/*******************************************************************************/

namespace FX {

FXDEFMAP(LcarsPillButton) LcarsPillButtonMap[]={
  FXMAPFUNC(SEL_PAINT,0,LcarsPillButton::onPaint),
  };

FXIMPLEMENT(LcarsPillButton,FXButton,LcarsPillButtonMap,ARRAYNUMBER(LcarsPillButtonMap))


LcarsPillButton::LcarsPillButton(FXComposite* p,const FXString& text,FXIcon* ic,FXObject* tgt,FXSelector sel,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FXButton(p,text,ic,tgt,sel,opts,x,y,w,h,pl,pr,pt,pb){
  lcars=false;
  pillColor=Lcars::blue();
  }


void LcarsPillButton::setLcars(FXbool on){
  if(lcars!=on){ lcars=on; update(); }
  }


void LcarsPillButton::setPillColor(FXColor color){
  if(pillColor!=color){ pillColor=color; if(lcars) update(); }
  }


long LcarsPillButton::onPaint(FXObject* sender,FXSelector sel,void* ptr){
  if(!lcars) return FXButton::onPaint(sender,sel,ptr);
  FXEvent* event=(FXEvent*)ptr;
  FXDCWindow dc(this,event);
  FXFont *f=font ? font : getApp()->getRoleFont(FONT_UI,getWindowDPI());
  FXColor face=pillColor;
  if(!isEnabled()) face=Lcars::dim();
  else if(state==STATE_DOWN || (flags&FLAG_PRESSED)) face=Lcars::gold();
  else if(underCursor()) face=Lcars::peach();
  FXint r=FXMIN(width,height)/2;
  getApp()->getStyle()->drawRoundedRectangle(dc,0,0,width,height,r,face,face,0);
  if(f && !label.empty()){
    FXint tw=f->getTextWidth(label);
    FXint tx=FXMAX(0,(width-tw)/2);
    FXint ty=(height+f->getFontAscent()-f->getFontDescent())/2;
    dc.setFont(f);
    dc.setForeground(Lcars::ink());
    dc.drawText(tx,ty,label);
    }
  return 1;
  }


FXDEFMAP(LcarsPillMenuButton) LcarsPillMenuButtonMap[]={
  FXMAPFUNC(SEL_PAINT,0,LcarsPillMenuButton::onPaint),
  };

FXIMPLEMENT(LcarsPillMenuButton,FXMenuButton,LcarsPillMenuButtonMap,ARRAYNUMBER(LcarsPillMenuButtonMap))


LcarsPillMenuButton::LcarsPillMenuButton(FXComposite* p,const FXString& text,FXIcon* ic,FXPopup* pup,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FXMenuButton(p,text,ic,pup,opts,x,y,w,h,pl,pr,pt,pb){
  lcars=false;
  pillColor=Lcars::blue();
  }


void LcarsPillMenuButton::setLcars(FXbool on){
  if(lcars!=on){ lcars=on; update(); }
  }


void LcarsPillMenuButton::setPillColor(FXColor color){
  if(pillColor!=color){ pillColor=color; if(lcars) update(); }
  }


long LcarsPillMenuButton::onPaint(FXObject* sender,FXSelector sel,void* ptr){
  if(!lcars) return FXMenuButton::onPaint(sender,sel,ptr);
  FXEvent* event=(FXEvent*)ptr;
  FXDCWindow dc(this,event);
  FXFont *f=font ? font : getApp()->getRoleFont(FONT_UI,getWindowDPI());
  FXColor face=pillColor;
  if(!isEnabled()) face=Lcars::dim();
  else if(state) face=Lcars::gold();
  else if(underCursor()) face=Lcars::peach();
  FXint r=FXMIN(width,height)/2;
  getApp()->getStyle()->drawRoundedRectangle(dc,0,0,width,height,r,face,face,0);
  if(f && !label.empty()){
    FXint tw=f->getTextWidth(label);
    FXint aw=FXMAX(5,FXMIN(height/4,9));
    FXint gap=5;
    FXint total=tw+aw+gap;
    FXint start=FXMAX(2,(width-total)/2);
    FXint cy=height/2;
    dc.setForeground(Lcars::ink());
    FXPoint points[3];
    points[0].x=(FXshort)(start);
    points[0].y=(FXshort)(cy-aw/2);
    points[1].x=(FXshort)(start+aw);
    points[1].y=(FXshort)(cy-aw/2);
    points[2].x=(FXshort)(start+aw/2);
    points[2].y=(FXshort)(cy+aw/2);
    dc.fillPolygon(points,3);
    dc.setFont(f);
    dc.drawText(start+aw+gap,(height+f->getFontAscent()-f->getFontDescent())/2,label);
    }
  return 1;
  }

}
