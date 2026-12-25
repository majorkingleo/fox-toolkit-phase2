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
  if(lcars!=on){
    lcars=on;
    // Fill the row in LCARS so the pill can take the height of the tab bars
    if(on) setLayoutHints((getLayoutHints()&~FXuint(LAYOUT_CENTER_Y))|FXuint(LAYOUT_FILL_Y));
    else setLayoutHints((getLayoutHints()&~FXuint(LAYOUT_FILL_Y))|FXuint(LAYOUT_CENTER_Y));
    recalc();
    update();
    }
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
  FXbool down=(state==STATE_DOWN || (flags&FLAG_PRESSED));
  if(!isEnabled()) face=Lcars::dim();
  else if(down) face=Lcars::flash();
  else if(underCursor()) face=Lcars::peach();
  // Same vertical inset as the LCARS tab bars, so the pill matches their height
  FXint inset=(FXint)(3*getDisplayScale()+0.5);
  FXint pillh=FXMAX(1,height-2*inset);
  FXint r=FXMIN(width,pillh)/4;
  // Clear the rounded corners with the parent's background; nothing else paints them
  dc.setForeground(getParent() ? getParent()->getBackColor() : backColor);
  dc.fillRectangle(0,0,width,height);
  getApp()->getStyle()->drawRoundedRectangle(dc,0,inset,width,pillh,r,face,face,0);
  if(f && !label.empty()){
    FXint tw=f->getTextWidth(label);
    FXint tx=FXMAX(0,(width-tw)/2);
    FXint ty=inset+(pillh+f->getFontAscent()-f->getFontDescent())/2;
    dc.setFont(f);
    dc.setForeground(down ? Lcars::black() : Lcars::ink());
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
  rail=false;
  railFont=nullptr;
  pillColor=Lcars::blue();
  railArrow=nullptr;
  railArrowW=0;
  railArrowH=0;
  }


LcarsPillMenuButton::~LcarsPillMenuButton(){
  delete railArrow;
  railArrow=nullptr;
  }


// Build the left-pointing rail arrow with supersampled alpha coverage
FXIcon* LcarsPillMenuButton::getRailArrow(FXint w,FXint h){
  if(railArrow && railArrowW==w && railArrowH==h) return railArrow;
  if(railArrow){
    delete railArrow;
    railArrow=nullptr;
    }
  railArrowW=w;
  railArrowH=h;
  if(w<=0 || h<=0) return nullptr;
  railArrow=new FXIcon(getApp(),nullptr,0,IMAGE_OWNED,w,h);
  FXColor ink=Lcars::ink();
  FXint r=FXREDVAL(ink),g=FXGREENVAL(ink),b=FXBLUEVAL(ink);
  const FXint samples=8;
  for(FXint y=0; y<h; y++){
    for(FXint x=0; x<w; x++){
      FXint hits=0;
      for(FXint sy=0; sy<samples; sy++){
        FXdouble py=y+(sy+0.5)/samples;
        FXdouble dy=py-h*0.5;
        for(FXint sx=0; sx<samples; sx++){
          FXdouble px=x+(sx+0.5)/samples;
          FXdouble half=(h*0.5)*px/w;
          if(FXABS(dy)<=half) hits++;
          }
        }
      FXuint alpha=(FXuint)((hits*255+samples*samples/2)/(samples*samples));
      railArrow->setPixel(x,y,FXRGBA(r,g,b,alpha));
      }
    }
  railArrow->create();
  railArrow->render();
  return railArrow;
  }


void LcarsPillMenuButton::setRail(FXbool on){
  if(rail!=on){
    rail=on;
    setPopupStyle(on ? MENUBUTTON_LEFT : MENUBUTTON_DOWN);
    recalc();
    update();
    }
  }


void LcarsPillMenuButton::setRailFont(FXFont* f){
  railFont=f;
  if(rail) update();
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
  FXbool down=(state==STATE_DOWN || (flags&FLAG_PRESSED));
  if(!isEnabled()) face=Lcars::dim();
  else if(down) face=Lcars::flash();
  else if(state) face=Lcars::gold();
  else if(underCursor()) face=Lcars::peach();
  FXColor textcolor=down ? Lcars::black() : Lcars::ink();
  if(rail){
    // Flat block with a small arrow on top and the label as stacked capitals
    FXFont *rf=railFont ? railFont : f;
    dc.setForeground(Lcars::black());
    dc.fillRectangle(0,0,width,height);
    dc.setForeground(face);
    dc.fillRectangle(0,0,width,height);
    dc.setForeground(textcolor);
    FXint aw=FXMAX(5,width/4);
    FXint ah=FXMAX(5,aw);
    FXint ay=FXMAX(3,width/6);
    // The rail popups open to the left, so the arrow points left
    FXIcon *arrow=getRailArrow(aw,ah);
    if(arrow){
      dc.drawIcon(arrow,width/2-aw/2,ay);
      }
    else{
      FXPoint pts[3];
      pts[0].x=(FXshort)(width/2+aw/2); pts[0].y=(FXshort)ay;
      pts[1].x=(FXshort)(width/2+aw/2); pts[1].y=(FXshort)(ay+ah);
      pts[2].x=(FXshort)(width/2-aw/2); pts[2].y=(FXshort)(ay+ah/2);
      dc.fillPolygon(pts,3);
      }
    if(rf && !label.empty()){
      FXString text=label.upper();
      FXint top=ay+ah+FXMAX(3,width/8);
      if(rf->getAngle()!=0){
        FXint tw=rf->getTextWidth(text);
        FXint asc=rf->getFontAscent();
        FXint desc=rf->getFontDescent();
        FXint penx=(width-asc+desc)/2;
        FXint peny=top+FXMAX(0,(height-top-2-tw)/2);
        FXRectangle old=dc.getClipRectangle();
        dc.setClipRectangle(old*FXRectangle(0,(FXshort)top,(FXshort)width,(FXshort)FXMAX(0,height-top-2)));
        dc.setFont(rf);
        dc.drawText(penx,peny,text);
        dc.setClipRectangle(old);
        }
      else{
        FXint fh=FXMAX(1,rf->getFontHeight()-FXMAX(1,width/14));
        FXint count=FXMIN((FXint)text.length(),FXMAX(0,(height-top-2)/fh));
        dc.setFont(rf);
        for(FXint i=0; i<count; i++){
          FXchar ch=text[i];
          FXint cw=rf->getTextWidth(&ch,1);
          dc.drawText((width-cw)/2,top+i*fh+rf->getFontAscent()-1,&ch,1);
          }
        }
      }
    return 1;
    }
  FXint r=FXMIN(width,height)/2;
  dc.setForeground(getParent() ? getParent()->getBackColor() : backColor);
  dc.fillRectangle(0,0,width,height);
  getApp()->getStyle()->drawRoundedRectangle(dc,0,0,width,height,r,face,face,0);
  if(f && !label.empty()){
    FXint tw=f->getTextWidth(label);
    FXint aw=FXMAX(5,FXMIN(height/4,9));
    FXint gap=5;
    FXint total=tw+aw+gap;
    FXint start=FXMAX(2,(width-total)/2);
    FXint cy=height/2;
    dc.setForeground(textcolor);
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
