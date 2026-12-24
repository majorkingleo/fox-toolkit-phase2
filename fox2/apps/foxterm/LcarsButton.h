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
#ifndef LCARSBUTTON_H
#define LCARSBUTTON_H

#include "fx.h"

namespace FX {

/// Push button that paints as an LCARS pill in skin mode and as a normal FXButton otherwise
class LcarsPillButton : public FXButton {
  FXDECLARE(LcarsPillButton)
protected:
  FXbool  lcars;
  FXColor pillColor;
protected:
  LcarsPillButton(){}
public:
  LcarsPillButton(FXComposite* p,const FXString& text,FXIcon* ic=nullptr,FXObject* tgt=nullptr,FXSelector sel=0,FXuint opts=BUTTON_NORMAL,FXint x=0,FXint y=0,FXint w=0,FXint h=0,FXint pl=DEFAULT_PAD,FXint pr=DEFAULT_PAD,FXint pt=DEFAULT_PAD,FXint pb=DEFAULT_PAD);
  void setLcars(FXbool on);
  void setPillColor(FXColor color);
  long onPaint(FXObject*,FXSelector,void*);
  };


/// Menu button that paints as an LCARS pill in skin mode and as a normal FXMenuButton otherwise
class LcarsPillMenuButton : public FXMenuButton {
  FXDECLARE(LcarsPillMenuButton)
protected:
  FXbool  lcars;
  FXbool  rail;
  FXFont *railFont;
  FXColor pillColor;
  FXIcon *railArrow;
  FXint   railArrowW;
  FXint   railArrowH;
protected:
  LcarsPillMenuButton():lcars(false),rail(false),railFont(nullptr),pillColor(0),railArrow(nullptr),railArrowW(0),railArrowH(0){}
  FXIcon* getRailArrow(FXint w,FXint h);
public:
  LcarsPillMenuButton(FXComposite* p,const FXString& text,FXIcon* ic=nullptr,FXPopup* pup=nullptr,FXuint opts=FXuint(JUSTIFY_NORMAL)|FXuint(ICON_BEFORE_TEXT)|FXuint(MENUBUTTON_DOWN),FXint x=0,FXint y=0,FXint w=0,FXint h=0,FXint pl=DEFAULT_PAD,FXint pr=DEFAULT_PAD,FXint pt=DEFAULT_PAD,FXint pb=DEFAULT_PAD);
  void setLcars(FXbool on);
  void setPillColor(FXColor color);

  /// Paint as a flat vertical rail block that opens its popup to the left
  void setRail(FXbool on);

  /// Font for the rail label; null selects the UI font
  void setRailFont(FXFont* f);
  long onPaint(FXObject*,FXSelector,void*);
  virtual ~LcarsPillMenuButton();
  };

}

#endif
