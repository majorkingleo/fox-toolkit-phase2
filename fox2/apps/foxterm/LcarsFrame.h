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
#ifndef LCARSFRAME_H
#define LCARSFRAME_H

#include "fx.h"

namespace FX {

/**
* Outer frame of the foxterm LCARS skin.  In normal mode it is a transparent
* full-window wrapper around the content.  In LCARS mode it paints the rounded
* outer rails, header, footer and central terminal cutout, and acts as the
* window's own title bar (drag, double click, minimize/maximize/close) because
* the top level window is borderless on Wayland.
*/
class LcarsFrame : public FXComposite {
  FXDECLARE(LcarsFrame)
protected:
  FXWindow *content;
  FXString  profile;
  FXString  headerTitle;
  FXint     tabCount;
  FXbool    lcars;
  FXint     hoverButton;
  FXint     pressedButton;
  FXbool    dragging;
  FXbool    resizing;
  FXint     dragx;
  FXint     dragy;
  FXint     resizeEdge;
  FXint     resizeX;
  FXint     resizeY;
  FXint     resizeW;
  FXint     resizeH;
  FXWindow *railProfile;
  FXWindow *railMenu;
  FXComposite *railHome;
  FXFont   *titleFont;
  FXFont   *labelFont;
  FXFont   *railFont;
  FXint     titleFontDpi;
protected:
  LcarsFrame():content(nullptr),tabCount(0),lcars(false),hoverButton(0),pressedButton(0),dragging(false),resizing(false),dragx(0),dragy(0),resizeEdge(0),resizeX(0),resizeY(0),resizeW(0),resizeH(0),railProfile(nullptr),railMenu(nullptr),railHome(nullptr),titleFont(nullptr),labelFont(nullptr),railFont(nullptr),titleFontDpi(0){}
  FXint sc(FXint value) const;
  FXint headerHeight() const;
  FXint footerHeight() const;
  FXint leftRailWidth() const;
  FXint rightRailWidth() const;
  FXbool buttonBounds(FXint which,FXint& x,FXint& y,FXint& w,FXint& h) const;
  FXint buttonAt(FXint x,FXint y) const;
  FXint edgeAt(FXint x,FXint y) const;
  void paintHeader(FXDCWindow& dc,FXint w);
  void paintRails(FXDCWindow& dc,FXint w,FXint h);
  void paintFooter(FXDCWindow& dc,FXint w,FXint h);
  void paintButtons(FXDCWindow& dc,FXint w);
  void drawPill(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXint radius,FXColor face,FXint pad=0);
  void drawVerticalText(FXDCWindow& dc,FXint x,FXint y,FXint h,const FXString& text,FXColor color);
  FXFont* makeAntonio(FXint num,FXint den,FXuint weight,FXint angle=0);
  FXFont* getTitleFont();
  FXFont* getLabelFont();
  FXFont* getRailFont();
  void releaseFonts();
  void drawBlock(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXColor face,FXint tl,FXint tr,FXint br,FXint bl);
public:
  enum {
    ID_MINIMIZE=FXComposite::ID_LAST,
    ID_MAXIMIZE,
    ID_CLOSE,
    ID_LAST
    };
public:
  LcarsFrame(FXComposite* p,FXuint opts=0,FXint x=0,FXint y=0,FXint w=0,FXint h=0);

  /// Set the child that occupies the central cutout
  void setContent(FXWindow* window){ content=window; recalc(); }

  /// Switch between the ordinary wrapper and the LCARS frame
  void setLcars(FXbool on);

  /// Return true when the LCARS frame is active
  FXbool isLcars() const { return lcars; }

  /// Give the frame the profile and menu buttons that move into the right rail
  /// in LCARS mode; they return to the home composite in normal mode
  void setRailButtons(FXWindow* profilebutton,FXWindow* menubutton,FXComposite* home);

  /// Set the header title; the LCARS header shows the last three path parts
  void setDirectory(const FXString& path);

  /// Set the active profile name shown in the header
  void setProfileName(const FXString& name);

  /// Set the number of open tabs shown in the footer
  void setTabCount(FXint count);

  /// Create children and perform the first layout
  virtual void create() override;

  /// Layout content and update the outer corner radius
  virtual void layout() override;

  /// Re-apply theme colors and invalidate the LCARS title font
  virtual void applyTheme(FXTheme* theme) override;

  /// Paint the frame
  long onPaint(FXObject*,FXSelector,void*);

  /// Press in the frame: window buttons, drag or resize
  long onLeftBtnPress(FXObject*,FXSelector,void*);

  /// Release in the frame: trigger the control under the pointer
  long onLeftBtnRelease(FXObject*,FXSelector,void*);

  /// Track fallback moves and resizes, and button hover
  long onMotion(FXObject*,FXSelector,void*);

  /// Clear hover and transient drag state
  long onLeave(FXObject*,FXSelector,void*);

  /// Double click on the header maximizes or restores the window
  long onDoubleClick(FXObject*,FXSelector,void*);

  /// Destructor
  virtual ~LcarsFrame();
  };

}

#endif
