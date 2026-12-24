/********************************************************************************
*                                                                               *
*              P l a t f o r m   W i n d o w   ( W a y l a n d )                *
*                                                                               *
*********************************************************************************
* Copyright (C) 2026 by Jeroen van der Zijp.   All Rights Reserved.             *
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
#include "FXElement.h"
#include "FXArray.h"
#include "FXSize.h"
#include "FXPoint.h"
#include "FXRectangle.h"
#include "FXMetaClass.h"
#include "FXHash.h"
#include "FXStream.h"
#include "FXString.h"
#include "FXStringDictionary.h"
#include "FXSettings.h"
#include "FXRegistry.h"
#include "FXEvent.h"
#include "FXWindow.h"
#include "FXApp.h"
#include "FXPopup.h"
#include "fxplatformwindow.h"
#include "fxwinmap.h"
#include "fxwaylandpriv.h"
#include "fxglwayland.h"

#if defined(FOX_WAYLAND)

/*
  Notes:

  - The native window of this platform is a row in the virtual window table:
    only a shell owns a surface, every other window is drawn into the surface
    of the shell it belongs to.  The core keeps its own window objects; this
    module answers with synthetic ids and never shows them to the compositor.
  - Creating a shell creates its wl_surface, xdg_surface and xdg_toplevel (a
    popup role comes with the popup code of phase 7).  The buffer that the
    shell draws into is attached when the window paints.
  - Attaching to a window of another process is not a Wayland concept, so
    fxplatformAttachWindow() does nothing; grabs are implicit in the popup and
    seat protocol and are released in phase 6.
*/

using namespace FX;

/*******************************************************************************/

namespace FX {

// Create a native window
FXID fxplatformCreateWindow(const FXWindowCreateInfo& info){
  FXWaylandApp* app=fxwayland(info.display);
  FXuint flags=0;
  FXID parent=info.parent;
  FXID id;
  FXbool popup=(info.flags&WINDOWINFO_OVERRIDEREDIRECT)!=0;
  fxwaylandTrace("create window parent %u %dx%d%+d%+d flags %u\n",(unsigned int)info.parent,info.w,info.h,info.x,info.y,info.flags);
  if(!app) return 0;
  if(info.flags&WINDOWINFO_SHELL) flags|=WINMAP_SHELL;
  if(info.flags&WINDOWINFO_SHOWN) flags|=WINMAP_SHOWN;
  if(popup) flags|=WINMAP_POPUP;

  // Both a menu and a tool tip are override redirect shells.  The menu is an
  // FXPopup and takes the pointer grab, the tool tip is a plain shell and must
  // not, or it would eat the click meant for the window below it
  if(popup && !((FXWindow*)info.userdata)->isMemberOf(FXMetaClass::getMetaClassFromName("FXPopup"))){
    flags|=WINMAP_NOGRAB;
    }

  // A shell hangs off the root window, which has no row in the table
  if(!app->childmap.hasWindow(parent)){
    parent=0;
    flags|=WINMAP_SHELL;
    }
  id=app->childmap.create(parent,info.x,info.y,info.w,info.h,flags);
  if(!id) return 0;
  if(flags&WINMAP_SHELL){

    // A shell remembers the shell it belongs to; a dialog names it as its
    // parent, so a compositor can keep it above the window it belongs to
    app->childmap.setOwner(id,info.ownershell?info.ownershell:info.owner);

    // A popup is made when it is shown, because its surface is sized by the
    // positioner once and can not grow afterwards
    if(popup){
      return id;
      }
    if(!fxwaylandCreateSurface(app,id,false)){
      fxwaylandTrace("no surface for window %u\n",(unsigned int)id);
      app->childmap.destroy(id);
      return 0;
      }
    }
  return id;
  }


// Take over a native window; there are no foreign windows on this platform
void fxplatformAttachWindow(const FXWindowCreateInfo& info,FXID window){
  }


// Destroy a native window
void fxplatformDestroyWindow(void* display,FXID window,FXID shell,FXID colormap,FXID xdndaware){
  FXWaylandApp* app=fxwayland(display);
  if(!app) return;
  fxglwaylandDestroyCanvas((FXApp*)app->foxapp,window);
  fxwaylandDestroySurface(app,window);
  app->childmap.destroy(window);
  }


// Move, resize, or both
void fxplatformPlaceWindow(void* display,FXID window,FXint x,FXint y,FXint w,FXint h,FXint oldw,FXint oldh,FXbool shown,FXuint placement){
  FXWaylandApp* app=fxwayland(display);
  FXRectangle was;
  if(!app) return;
  was=app->childmap.getGlobalGeometry(window);
  app->childmap.setPlacement(window,x,y,w,h,placement);

  // A child that moves or resizes leaves the pixels it painted behind in the
  // parent.  On X11 the server exposes the uncovered area, here nobody does:
  // everything shares one buffer.  The places the window left are remembered
  // and painted when the frame is finished, so that a drag, which moves the
  // same window many times, pays for them once
  if(shown && !app->inlayout && app->childmap.isVisible(window)){
    fxwaylandMoved(app,window,was);
    }

  // A GL canvas moves its subsurface along
  fxglwaylandPlaceCanvas((FXApp*)app->foxapp,window);
  }


// Begin a layout pass: all widgets share one buffer, so suppress the exposes
// that every intermediate move would otherwise generate
void fxplatformBeginLayout(void* display){
  FXWaylandApp* app=fxwayland(display);
  if(app) app->inlayout=true;
  }


// End a layout pass
void fxplatformEndLayout(void* display){
  FXWaylandApp* app=fxwayland(display);
  if(app) app->inlayout=false;
  }


// Begin a batch of widget changes
void fxplatformBeginUpdate(void* display){
  FXWaylandApp* app=fxwayland(display);
  if(app) app->updatebatch++;
  }


// End a batch; let the queued paints finish before the next frame goes out
void fxplatformEndUpdate(void* display){
  FXWaylandApp* app=fxwayland(display);
  if(app && app->updatebatch>0 && --app->updatebatch==0){
    fxwaylandRepaintAll(app);
    app->deferflush=true;
    app->flushgeneration=app->paintgeneration-1;
    }
  }


// Map or unmap a native window
void fxplatformShowWindow(void* display,FXID window,FXint w,FXint h,FXbool shown){
  FXWaylandApp* app=fxwayland(display);
  const FXWinEntry* entry;
  FXRectangle place;
  FXID parent;
  FXID owner;
  FXbool grab;
  if(!app) return;

  // A popup gets its surface when it is shown: the positioner fixes its size
  // and its place once, so a new show starts from a new surface.  Whether it
  // takes the pointer grab was decided when the window was made.
  if((entry=app->childmap.getEntry(window))!=nullptr && (entry->flags&WINMAP_POPUP)){
    grab=(entry->flags&WINMAP_NOGRAB)==0;
    fxwaylandDestroySurface(app,window);
    if(shown && w>0 && h>0){

      // A popup hangs off the surface of the window it belongs to, which is
      // its parent in the virtual window table: the shell of a menu, or the
      // parent popup of a submenu.  The pointer is only the fallback, for a
      // tool tip, which FOX creates without an owner; taking the pointer for
      // every popup posts a menu from another window (or from the keyboard)
      // under whatever surface the pointer happens to be over
      // A submenu hangs off the popup that posted it, not off the shell that
      // owns both menus: its coordinates are relative to the parent menu
      owner=0;
      {
        FXApp *foxapp=(FXApp*)app->foxapp;
        FXPopup *active=foxapp ? foxapp->getPopupWindow() : nullptr;
        if(active && active->shown() && (FXID)active->id()!=(FXID)window) owner=(FXID)active->id();
      }
      if(!owner || !fxwaylandShellSurface(app,owner)){
        owner=app->childmap.getParent(window);
        if(!owner || !fxwaylandShellSurface(app,owner)){
          owner=app->childmap.getOwner(window);
          }
        }
      if(!owner && app->pointersurface){
        owner=app->pointersurface->window;
        }
      if(owner){
        app->childmap.setOwner(window,owner);
        }
      place=app->childmap.getGeometry(window);
      if(!fxwaylandCreatePopup(app,window,owner,place.x,place.y,w,h,grab)){
        fxwaylandTrace("no popup for window %u, it has no parent surface\n",(unsigned int)window);
        }
      }
    }
  app->childmap.setShown(window,shown);

  // A GL canvas maps or unmaps its own subsurface
  fxglwaylandShowCanvas((FXApp*)app->foxapp,window,shown);

  // A toplevel that appears asks for the focus; a window that is only mapped
  // inside the client has no surface of its own and nothing to ask for
  if(shown) fxwaylandActivateWindow(app,window);

  // Mapping a window exposes it, and with it everything below it, just like
  // the server does on X11; unmapping exposes what it uncovered in its parent
  if(shown){
    fxwaylandExpose(app,window);
    }
  else{
    parent=app->childmap.getParent(window);
    if(parent && app->childmap.isVisible(parent)) fxwaylandExpose(app,parent);
    }
  }


// Reparent a native window
void fxplatformReparentWindow(void* display,FXID window,FXID parent){
  FXWaylandApp* app=fxwayland(display);
  if(!app) return;
  app->childmap.reparent(window,parent);
  }


// Raise or lower a native window
void fxplatformRaiseWindow(void* display,FXID window,FXbool raised){
  FXWaylandApp* app=fxwayland(display);
  if(!app) return;
  if(raised){
    app->childmap.raise(window);

    // Raising is how the application asks for the focus; the compositor is the
    // one that decides, so this is a request with a token and not a command
    fxwaylandActivateWindow(app,window);
    }
  else{
    app->childmap.lower(window);
    }
  }


// Release the mouse grab; grabs are implicit in the protocols that use them
void fxplatformReleaseMouseGrab(void* display,FXID cursor){
  }


// Release the keyboard grab
void fxplatformReleaseKeyboardGrab(void* display,FXTime time){
  }


// Wayland surfaces are already premultiplied ARGB; nothing extra to enable
void fxplatformSetWindowBackgroundAlpha(FXWindow*,FXbool){
  }

}

#endif
