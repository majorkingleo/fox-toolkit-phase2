/********************************************************************************
*                                                                               *
*                          S t y l e    O b j e c t s                            *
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
#ifndef FXSTYLE_H
#define FXSTYLE_H

#ifndef FXDEFS_H
#include "fxdefs.h"
#endif

#ifndef FXRECTANGLE_H
#include "FXRectangle.h"
#endif

namespace FX {


class FXApp;
class FXTheme;
class FXWindow;
class FXImage;
class FXDCWindow;
struct FXEvent;


/// State handed to the style when drawing a button
struct FXButtonState {
  FXbool enabled;     /// Widget is enabled
  FXbool hover;       /// Pointer is inside the widget
  FXbool down;        /// Button is pressed
  FXbool engaged;     /// Button is engaged or checked
  FXbool focused;     /// Widget has keyboard focus
  FXbool defaulted;   /// Widget is the default button
  FXbool toolbar;     /// Toolbar style button
  FXint  border;      /// Border width of the widget
  FXuint options;     /// Frame options of the widget
  FXColor back;       /// Background color of the widget
  FXColor hilite;     /// Highlight color of the widget
  FXColor shadow;     /// Shadow color of the widget
  FXColor edge;       /// Border color of the widget
  FXColor surface;    /// Base color of the widget
  FXColor text;       /// Text color of the widget
  FXColor parentBack; /// Background color of the parent
  FXdouble scale;     /// Display scale of the window, 0 for the theme scale
  FXButtonState():enabled(false),hover(false),down(false),engaged(false),focused(false),defaulted(false),toolbar(false),border(0),options(0),back(0),hilite(0),shadow(0),edge(0),surface(0),text(0),parentBack(0),scale(0.0){}
  };


/**
* A style draws widget chrome from a theme's colors and metrics.  Widgets keep
* their behavior and their content layout; the style owns only the visual
* decoration, so rounded corners and borders never disturb icon or label
* placement.  The classic style reproduces FOX's original drawing exactly.
*/
class FXAPI FXStyle {
protected:
  struct FXCornerMask;
  struct FXCheckMask;
  FXTheme *theme;                 // Colors and metrics to draw with
  FXbool   xrender;               // XRender compositing available
  FXbool   xrenderChecked;        // Capability already probed
  void    *dpy;                   // Display used for the mask cache
  FXCornerMask *masks;            // Cached corner masks by radius
  FXCheckMask  *checkmasks;       // Cached check-mark masks by size
  FXImage      *buffer;           // Shared off-screen paint buffer
protected:

  /// Probe whether the drawable supports antialiased compositing
  FXbool hasXRender(FXDCWindow& dc);

  /// Return cached corner mask for the given radius
  FXCornerMask* getMask(FXint radius);

  /// Return cached check-mark mask for the given size
  FXCheckMask* getCheckMask(FXint size);

  /// Draw an antialiased rounded rectangle; returns false if unsupported
  FXbool drawRoundRect(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXint radius,FXColor face,FXColor border,FXint borderWidth);

  /// Fill the outside of the rounded corners with hard edges; the fallback for
  /// platforms whose cutRoundedCorners() has no antialiasing
  void fillOutsideCorners(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXint radius,FXColor color);
public:

  /// Construct style for the given theme
  FXStyle(FXTheme* thm=nullptr);

  /// Change theme
  void setTheme(FXTheme* thm){ theme=thm; }

  /// Drop cached chrome resources after a theme change
  virtual void invalidate();

  /// Return the shared off-screen buffer, at least w by h pixels, when widgets
  /// must compose their chrome and content off-screen to avoid flicker; null
  /// when the platform paints directly
  FXImage* paintBuffer(FXApp* app,FXint w,FXint h);

  /// Return theme
  FXTheme* getTheme() const { return theme; }

  /// Draw button chrome; returns rectangle available to icon and label
  virtual FXRectangle drawButton(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,const FXButtonState& state);

  /// Draw frame chrome for the given frame options
  virtual void drawFrame(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXuint options);

  /// Draw frame chrome with the colors of the widget
  void drawFrame(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXuint options,FXColor hilite,FXColor shadow,FXColor border,FXColor surface);

  /// Draw keyboard focus ring at the given display scale; 0 uses the theme scale
  virtual void drawFocusRing(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXdouble scale=0.0);

  /// Draw a rounded rectangle with a solid face and border; returns true for the rounded path
  FXbool drawRoundedRectangle(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXint radius,FXColor face,FXColor border,FXint borderWidth=1);

  /// Fill the part of the rectangle that lies outside its rounded corners with
  /// the given color; a widget that paints its own content uses this to cut the
  /// corners of a rounded viewport out of that content
  virtual void cutRoundedCorners(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXint radius,FXColor color);

  /// Margin a popup needs around its surface for the drop shadow; zero when the
  /// platform cannot composite a translucent shadow, so no margin is wasted
  virtual FXint shadowMargin(FXdouble scale=0.0);

  /// Draw the drop shadow around the surface rectangle (x,y,w,h) of a popup
  virtual void drawShadow(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,FXint radius);

  /// Draw an antialiased check mark in the given square
  virtual void drawCheckMark(FXDCWindow& dc,FXint x,FXint y,FXint size,FXColor color);

  /// Draw border rectangle
  void drawBorderRectangle(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h);

  /// Draw raised rectangle
  void drawRaisedRectangle(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h);

  /// Draw sunken rectangle
  void drawSunkenRectangle(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h);

  /// Draw double raised rectangle
  void drawDoubleRaisedRectangle(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h);

  /// Draw double sunken rectangle
  void drawDoubleSunkenRectangle(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h);

  /// Draw ridge rectangle
  void drawRidgeRectangle(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h);

  /// Draw groove rectangle
  void drawGrooveRectangle(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h);

  /// Destructor
  virtual ~FXStyle();
  };


/**
* Paint a widget for an expose event.  Where the style asks for it the widget
* is composed in a shared off-screen buffer and only the finished exposed area
* is copied to the window when this object goes out of scope, so intermediate
* states (cleared background, chrome, label) are never visible.  Otherwise it
* paints directly, exactly like an FXDCWindow.  When a widget's paint handler
* calls the paint handler of its base class, the inner object shares the
* device context of the outer one and leaves the copy to it.
*/
class FXAPI FXStylePaint {
private:
  FXWindow    *window;            // Window being painted
  FXDCWindow  *context;           // Device context painted into
  FXImage     *image;             // Off-screen buffer, or null
  FXRectangle  area;              // Exposed area
  FXStylePaint *outer;            // Enclosing paint of the same window, or null
private:
  FXStylePaint(const FXStylePaint&);
  FXStylePaint &operator=(const FXStylePaint&);
public:

  /// Begin painting the exposed area of the window.  Pass opaque=true when the
  /// paint handler overpaints the whole exposed area, so the buffer does not have
  /// to be initialized from the (slow to read back) window contents.
  FXStylePaint(FXWindow* win,FXEvent* ev,FXbool opaque=false);

  /// Device context to paint with
  FXDCWindow& dc(){ return *context; }

  /// Finish painting and copy the buffer to the window
  ~FXStylePaint();
  };

}

#endif
