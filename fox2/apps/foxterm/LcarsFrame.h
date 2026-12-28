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

class TerminalTabBar;

/// What a rail entry does
enum {
  LCARS_RAIL_LABEL=0,          /// Decorative text, no action
  LCARS_RAIL_COMMAND=1,        /// Opens a new tab running a command
  LCARS_RAIL_CLOCK=2,          /// Shows the current time, formatted with strftime
  LCARS_RAIL_TABS=3,           /// Shows the number of open tabs
  LCARS_RAIL_PROFILE=4,        /// Shows the active profile name
  LCARS_RAIL_FOOTER=5,         /// Footer history clock
  LCARS_RAIL_RESET=6,          /// Rescans shells and resets the rail buttons
  LCARS_RAIL_SLOTS=9,          /// Maximum entries on the left rail
  LCARS_BOTTOM_SLOTS=5,        /// Maximum entries on the bottom rail
  LCARS_BOTTOM_DEFAULT=3,      /// Default number of visible entries on the bottom rail
  LCARS_RAIL_HEADER_SLOT=LCARS_RAIL_SLOTS+LCARS_BOTTOM_SLOTS, /// Mandatory top-left corner entry
  LCARS_RAIL_RIGHT_SLOT=LCARS_RAIL_HEADER_SLOT+1, /// Right rail block below the profile and menu buttons
  LCARS_RAIL_TOTAL_SLOTS=LCARS_RAIL_RIGHT_SLOT+1
  };


/// Configuration of one rail entry
struct LcarsRailEntry {
  FXint    type;
  FXString label;              // Caption of a label or command entry
  FXString command;            // Command line of a command entry
  FXString format;             // strftime format of a clock entry
  LcarsRailEntry():type(LCARS_RAIL_LABEL){}
  };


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
  FXString  footerStatus;
  FXTime    historyTime;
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
  TerminalTabBar *tabBar;
  LcarsRailEntry railEntries[LCARS_RAIL_TOTAL_SLOTS];
  FXString  railText[LCARS_RAIL_TOTAL_SLOTS];
  FXObject *railTarget;
  FXSelector railRunSel;
  FXMenuPane *railPopup;
  FXint     railMenuSlot;
  FXFont   *titleFont;
  FXFont   *labelFont;
  FXFont   *railFont;
  FXint     titleFontDpi;
  FXint     leftcount;          // Visible buttons on the left rail
  FXint     bottomcount;        // Visible buttons on the bottom rail
  FXint     leftwidth;          // Left rail width in logical pixels, 0 = automatic
protected:
  LcarsFrame():content(nullptr),tabCount(0),lcars(false),hoverButton(0),pressedButton(0),dragging(false),resizing(false),dragx(0),dragy(0),resizeEdge(0),resizeX(0),resizeY(0),resizeW(0),resizeH(0),railProfile(nullptr),railMenu(nullptr),railHome(nullptr),tabBar(nullptr),railTarget(nullptr),railRunSel(0),railPopup(nullptr),railMenuSlot(-1),titleFont(nullptr),labelFont(nullptr),railFont(nullptr),titleFontDpi(0){}
  FXint sc(FXint value) const;
  FXint headerHeight() const;
  FXint footerHeight() const;
  FXint leftRailWidth();
  FXint rightRailWidth() const;
  FXbool buttonBounds(FXint which,FXint& x,FXint& y,FXint& w,FXint& h);
  FXint buttonAt(FXint x,FXint y);
  FXString railCaption(FXint slot) const;
  FXbool updateClocks();
  void startClock();
  void stopClock();
  FXint edgeAt(FXint x,FXint y);
  void setResizeCursor(FXint edge);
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
    ID_TICK,
    ID_HOVERCHECK,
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

  /// Give the frame the optional profile and menu buttons that move into the
  /// right rail in LCARS mode; they return to the home composite in normal mode
  void setRailButtons(FXWindow* profilebutton,FXWindow* menubutton,FXComposite* home);

  /// Give the frame the tab strip that uses the LCARS title font
  void setTabBar(TerminalTabBar* bar);

  /// Set the header title directly
  void setHeaderTitle(const FXString& title);

  /// Set the header title; the LCARS header shows the last three path parts
  void setDirectory(const FXString& path);

  /// Show a history row time in the footer clock; 0 shows the current time
  void setHistoryTime(FXTime time);

  /// Show a transient status message in the FOOTER rail widget; empty clears it
  void setFooterStatus(const FXString& text);

  /// Locate a file relative to the bundled fonts directory
  static FXString findFontFile(const FXString& relative);

  /// Default configuration of a rail entry (left slots then bottom slots)
  static void defaultRailEntry(FXint slot,LcarsRailEntry& entry);

  /// Get or replace the configuration of one rail entry (left slots then bottom slots)
  const LcarsRailEntry& getRailEntry(FXint slot) const { return railEntries[FXCLAMP(0,slot,LCARS_RAIL_TOTAL_SLOTS-1)]; }
  void setRailEntry(FXint slot,const LcarsRailEntry& entry);

  /// Number of visible buttons on the left and bottom rail, and the left rail width (0 = automatic)
  FXint getLeftCount() const { return leftcount; }
  FXint getBottomCount() const { return bottomcount; }
  FXint getLeftWidth() const { return leftwidth; }
  void setLeftCount(FXint count);
  void setBottomCount(FXint count);
  void setLeftWidth(FXint width);

  /// Target and message of a command entry (the unified slot index is passed as
  /// the pointer argument), and the popup shown by a right click on an entry
  void setRailActions(FXObject* tgt,FXSelector runsel,FXMenuPane* popup);

  /// Slot the popup was opened for
  FXint getRailMenuSlot() const { return railMenuSlot; }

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

  /// Clear a stale rail hover once the pointer moved into a child window
  long onHoverCheck(FXObject*,FXSelector,void*);

  /// Right click on a left rail entry opens the configuration popup
  long onRightBtnPress(FXObject*,FXSelector,void*);

  /// Clock tick
  long onTick(FXObject*,FXSelector,void*);

  /// Double click on the header maximizes or restores the window
  long onDoubleClick(FXObject*,FXSelector,void*);

  /// Destructor
  virtual ~LcarsFrame();
  };

}

#endif
