/********************************************************************************
*                                                                               *
*          F O X   P l a t f o r m   W i n d o w   I n t e r n a l              *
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
#ifndef FXPLATFORMWINDOW_H
#define FXPLATFORMWINDOW_H


////////////////////  DO NOT INCLUDE THIS PRIVATE HEADER FILE  //////////////////

// Internal seam between the portable window core and the platform module.  The
// build selects exactly one implementation at compile time.  Declarations in
// this header must never use platform types; the implementations live in
// FXWindow_win32.cpp and FXWindow_x11.cpp.
//
// Only native window creation, attaching and destruction live here.  Showing,
// hiding, placement, cursors and frame changes are later steps.


#include "fxdefs.h"


namespace FX {

class FXVisual;
class FXWindow;


/// Parameters for creating or attaching a native window.  Handles are opaque
/// to the core; the platform module knows what they point to.
struct FXWindowCreateInfo {
  void*       display;          // Display connection
  void*       instance;         // Application instance handle
  const void* classname;        // Native window class
  void*       userdata;         // Opaque pointer stored with the native window
  FXID        parent;           // Parent native window
  FXID        owner;            // Owner native window, 0 when there is none
  FXID        ownershell;       // Native shell of the owner, 0 when there is none
  FXID        shell;            // Native shell of this window, 0 for a shell itself
  FXID        colormap;         // Native colormap
  FXID        cursor;           // Default cursor, 0 when there is none
  FXID        xdndaware;        // XDND awareness atom/tag of the application
  FXint       x;                // Position in pixels
  FXint       y;
  FXint       w;                // Size in pixels, at least 1x1
  FXint       h;
  FXVisual*   visual;           // Visual to create the window for
  FXuint      flags;            // WINDOWINFO_* flags
  };


/// Flags for FXWindowCreateInfo::flags
enum {
  WINDOWINFO_SHELL=1,           // Top level window
  WINDOWINFO_TOPWINDOW=2,       // Decorated top level window
  WINDOWINFO_OVERRIDEREDIRECT=4,// Bypass the window manager
  WINDOWINFO_SAVEUNDER=8,       // Ask for save-unders
  WINDOWINFO_ENABLED=16,        // Window accepts input
  WINDOWINFO_SHOWN=32           // Window is mapped right away
  };


/// Create a native window and return its handle, or 0 on failure.
extern FXID fxplatformCreateWindow(const FXWindowCreateInfo& info);


/// Take over a native window owned by another application.
extern void fxplatformAttachWindow(const FXWindowCreateInfo& info,FXID window);


/// Destroy a native window created by fxplatformCreateWindow().
extern void fxplatformDestroyWindow(void* display,FXID window,FXID shell,FXID colormap,FXID xdndaware);


/// Parts of the placement that fxplatformPlaceWindow() applies
enum {
  PLACEMENT_X=1,                // New x coordinate
  PLACEMENT_Y=2,                // New y coordinate
  PLACEMENT_W=4,                // New width
  PLACEMENT_H=8                 // New height
  };


/// Move, resize or both.  The old size and the shown state decide whether a
/// zero-sized window is unmapped and mapped again.
extern void fxplatformPlaceWindow(void* display,FXID window,FXint x,FXint y,FXint w,FXint h,FXint oldw,FXint oldh,FXbool shown,FXuint placement);


/// Begin or end a layout pass.  Platforms that share one buffer between all
/// widgets use this to suppress intermediate exposures while the tree settles.
extern void fxplatformBeginLayout(void* display);
extern void fxplatformEndLayout(void* display);


/// Begin or end a batch of widget changes.  Platforms that share one buffer
/// hold the frame back until the batch ends, so all changes are committed at once.
extern void fxplatformBeginUpdate(void* display);
extern void fxplatformEndUpdate(void* display);


/// Map or unmap a native window; mapping needs a positive size.
extern void fxplatformShowWindow(void* display,FXID window,FXint w,FXint h,FXbool shown);


/// Reparent a native window under a new parent.
extern void fxplatformReparentWindow(void* display,FXID window,FXID parent);


/// Raise or lower a native window in the stacking order.
extern void fxplatformRaiseWindow(void* display,FXID window,FXbool raised);


/// Release the mouse grab, restoring the cursor.
extern void fxplatformReleaseMouseGrab(void* display,FXID cursor);


/// Release the keyboard grab.
extern void fxplatformReleaseKeyboardGrab(void* display,FXTime time);


/// Mark a widget as the per-pixel-alpha content of its shell (Win32 layered
/// background path); other platforms ignore this.
extern void fxplatformSetWindowBackgroundAlpha(FXWindow* window,FXbool on);


}

#endif
