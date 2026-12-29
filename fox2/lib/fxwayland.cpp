/********************************************************************************
*                                                                               *
*                    W a y l a n d   C o n n e c t i o n   D a t a              *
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
#include <vector>
#include "fxver.h"
#include "fxdefs.h"
#include "fxmath.h"
#include "FXElement.h"
#include "FXSize.h"
#include "FXPoint.h"
#include "FXRectangle.h"
#include "FXString.h"
#include "fxshadow.h"
#include "fxwinmap.h"
#include "fxwaylandpriv.h"

#if defined(FOX_WAYLAND)

/*
  Notes:

  - The small helpers that both the application module and the window modules
    need: the event queue and the surfaces of the shells.
  - A surface is created when a shell is created and lives until the shell is
    destroyed; children have no surface of their own, they are drawn into the
    surface of their shell.
  - The configure and close events of the shell are turned into neutral events
    here, so the window module only has to translate them once.
*/

using namespace FX;

/*******************************************************************************/

namespace FX {

// Print a line of diagnostics when FOX_WAYLAND_TRACE is set; a Wayland client
// has no other way to say what it did, and the compositor logs do not show it
static FXbool traceon(){
  static FXint on=-1;
  if(on<0) on=getenv("FOX_WAYLAND_TRACE")?1:0;
  return on!=0;
  }


void fxwaylandTrace(const FXchar* format,...){
  va_list args;
  if(!traceon()) return;
  va_start(args,format);
  {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    fprintf(stderr,"fxwayland: [%ld.%03ld] ",(long)ts.tv_sec,(long)(ts.tv_nsec/1000000));
  }
  vfprintf(stderr,format,args);
  va_end(args);
  fflush(stderr);
  }


// Append an event to the queue
void fxwaylandPost(FXWaylandApp* app,const FXWaylandEvent& event){
  FXuint count;
  if(!app) return;
  count=app->eventcount-app->eventhead;

  // No room at the tail of the queue
  if(app->eventcount==app->eventalloced){

    // Compact the queued events to the front first, so the tail is free again
    if(app->eventhead){
      memmove(app->events,app->events+app->eventhead,count*sizeof(FXWaylandEvent));
      app->eventcount=count;
      app->eventhead=0;
      }
    }

  // Still no room, so grow the queue
  if(app->eventcount==app->eventalloced){
    FXuint cap=app->eventalloced?app->eventalloced*2:64;
    if(!resizeElms(app->events,cap)) return;
    app->eventalloced=cap;
    }
  app->events[app->eventcount++]=event;
  }


// Is a paint of this part of the window already queued?  A queued paint that
// covers the area paints it just as well, and without the question the expose
// cascade below hands the same window to the event loop over and over
FXbool fxwaylandPaintCovered(FXWaylandApp* app,FXID window,const FXRectangle& rect){
  FXuint i;
  if(app){
    for(i=0; i<app->numpaints; i++){
      if(app->paints[i].window==window){
        const FXRectangle& r=app->paints[i].rect;
        if(r.x<=rect.x && r.y<=rect.y && rect.x+rect.w<=r.x+r.w && rect.y+rect.h<=r.y+r.h) return true;
        }
      }
    }
  return false;
  }


// Remember the part of a window that a queued paint covers.  The rectangles of
// a window are kept apart instead of being merged into one bounding box: the
// parts a window is painted in can be two thin strips in an L, and a box over
// both would tell the next request that an area had been painted that the
// strips do not cover
void fxwaylandPaintQueued(FXWaylandApp* app,FXID window,const FXRectangle& rect){
  FXWaylandPaint* grown;
  FXuint i,cap;
  if(!app) return;
  for(i=0; i<app->numpaints; i++){
    if(app->paints[i].window==window){
      const FXRectangle& r=app->paints[i].rect;
      if(r.x<=rect.x && r.y<=rect.y && rect.x+rect.w<=r.x+r.w && rect.y+rect.h<=r.y+r.h) return;
      }
    }
  if(app->numpaints>=app->allocedpaints){
    cap=app->allocedpaints?app->allocedpaints*2:32;
    if(!resizeElms(app->paints,cap)) return;
    app->allocedpaints=cap;
    }
  app->paints[app->numpaints].window=window;
  app->paints[app->numpaints].rect=rect;
  app->numpaints++;
  }


// The paint of a window was dispatched.  Its entry leaves the list: a paint
// that comes later in the same frame may cover the window again (a window
// above it moves over it), and the covered pass has to be able to hand that
// area back to it rather than skip it as "already painted".  The entry is
// looked up by its rectangle, because a window can have more than one paint
// queued and only the one that was dispatched is done
void fxwaylandPaintDispatched(FXWaylandApp* app,FXID window,const FXRectangle& rect){
  FXuint i;
  if(!app) return;
  for(i=0; i<app->numpaints; i++){
    if(app->paints[i].window==window){
      const FXRectangle& r=app->paints[i].rect;
      if(r.x<=rect.x && r.y<=rect.y && rect.x+rect.w<=r.x+r.w && rect.y+rect.h<=r.y+r.h){
        app->paints[i]=app->paints[--app->numpaints];
        break;
        }
      }
    }
  app->paintgeneration++;
  }


// A frame went out, so no paint is queued any more
void fxwaylandPaintFlushed(FXWaylandApp* app){
  if(app) app->numpaints=0;
  }


// Remember that a paint covered part of the windows above it; the areas are
// worked out when the frame is finished, so that a burst of paints that cover
// the same windows only hands them back once
void fxwaylandCovered(FXWaylandApp* app,FXID window,const FXRectangle& area){
  FXWaylandPaint* grown;
  FXuint i,cap;
  if(!app) return;

  // The same area again needs no second entry, but two areas of one window are
  // kept apart: the parts a window painted can be two thin strips in an L, and
  // their bounding box would hand the whole window back to the windows above
  // it, which is a repaint of the window and its tree instead of two strips
  for(i=0; i<app->numcovered; i++){
    if(app->covered[i].window==window && app->covered[i].rect==area){
      return;
      }
    }
  if(app->numcovered>=app->allocedcovered){
    cap=app->allocedcovered?app->allocedcovered*2:32;
    if(!resizeElms(app->covered,cap)) return;
    app->allocedcovered=cap;
    }
  app->covered[app->numcovered].window=window;
  app->covered[app->numcovered].rect=area;
  app->numcovered++;
  }


// Take one area that a paint covered; the areas are handed out one at a time
// so the wave of each has reached the store before the next is posted
FXbool fxwaylandCoveredPop(FXWaylandApp* app,FXWaylandPaint& area){
  if(!app || !app->numcovered) return false;
  area=app->covered[0];
  app->covered[0]=app->covered[--app->numcovered];
  return true;
  }


// Remember a window that moved away from a rectangle; a drag moves the same
// window many times per painted frame, and the frame is painted once for all of
// them.  The trace names the window, which is what a test needs to know which
// rectangle of a dumped frame to leave out of the comparison
void fxwaylandMoved(FXWaylandApp* app,FXID window,const FXRectangle& was){
  FXWaylandPaint* grown;
  FXuint i,cap;
  if(!app) return;
  for(i=0; i<app->nummoved; i++){
    if(app->moved[i].window==window){
      app->moved[i].rect+=was;
      fxwaylandTrace("moved window %u left %dx%d%+d%+d\n",(unsigned int)window,was.w,was.h,was.x,was.y);
      return;
      }
    }
  if(app->nummoved>=app->allocedmoved){
    cap=app->allocedmoved?app->allocedmoved*2:32;
    if(!resizeElms(app->moved,cap)) return;
    app->allocedmoved=cap;
    }
  app->moved[app->nummoved].window=window;
  app->moved[app->nummoved].rect=was;
  app->nummoved++;
  fxwaylandTrace("moved window %u left %dx%d%+d%+d\n",(unsigned int)window,was.w,was.h,was.x,was.y);
  }


// Find the surface of a shell
FXWaylandSurface* fxwaylandFindSurface(FXWaylandApp* app,FXID window){
  FXWaylandSurface* s;
  if(app){
    for(s=app->surfaces; s; s=s->next){
      if(s->window==window) return s;
      }
    }
  return nullptr;
  }


// Find the surface of the shell a window belongs to
FXWaylandSurface* fxwaylandShellSurface(FXWaylandApp* app,FXID window){
  FXID shell;
  if(!app || !window) return nullptr;
  shell=app->childmap.getShell(window);
  if(!shell) return nullptr;
  return fxwaylandFindSurface(app,shell);
  }


// Post an expose for a window and every visible window below it; mapping a
// window makes the server expose it on X11, and this is the same thing
void fxwaylandExpose(FXWaylandApp* app,FXID window){
  FXRectangle r;
  FXID child;
  if(!app || !window) return;
  r=app->childmap.getGeometry(window);
  fxwaylandExposeRect(app,window,FXRectangle(0,0,r.w,r.h));
  fxwaylandTrace("expose window %u %dx%d\n",(unsigned int)window,r.w,r.h);
  for(child=app->childmap.getFirst(window); child; child=app->childmap.getNext(child)){
    fxwaylandExpose(app,child);
    }
  }


// Post a paint for a rectangle of a window, in its own coordinates; what the
// paint covers of the windows above it goes back to them from the paint itself
void fxwaylandExposeRect(FXWaylandApp* app,FXID window,const FXRectangle& rect){
  FXWaylandEvent ev;
  FXRectangle there;
  FXRectangle part;
  if(!app || !window || !app->childmap.isVisible(window)) return;
  there=app->childmap.getGeometry(window);
  part=rect*FXRectangle(0,0,there.w,there.h);
  part.w=FXMAX(part.w,0);
  part.h=FXMAX(part.h,0);
  if(part.w<=0 || part.h<=0) return;
  if(fxwaylandPaintCovered(app,window,part)) return;
  fxwaylandPaintQueued(app,window,part);
  clearElms(&ev,1);
  ev.type=0;
  ev.id=window;
  ev.x=part.x;
  ev.y=part.y;
  ev.w=part.w;
  ev.h=part.h;
  ev.code=FXXWL_EXPOSE;
  ev.state=1;                   // Painted to order, not by the compositor
  fxwaylandPost(app,ev);
  }


// Configure of the shell: acknowledge and tell the core; the toplevel
// configure that came before it carries the size the compositor asks for
static void shellConfigure(void* data,xdg_surface* xdsurface,uint32_t serial){
  FXWaylandSurface* s=(FXWaylandSurface*)data;
  FXWaylandEvent ev;
  FXint w=s->wantw;
  FXint h=s->wanth;
  FXuint mask=s->state&(FXXWL_STATE_MAXIMIZED|FXXWL_STATE_FULLSCREEN);
  xdg_surface_ack_configure(xdsurface,serial);
  s->configured=true;
  s->wantw=0;
  s->wanth=0;

  // A configure that asks for the size the shell already has and changes
  // neither the maximize nor the full screen state only tells about the
  // activation, which arrives with every focus switch. Sending it to the core
  // would lay out the tree and repaint the whole shell for nothing
  if(s->settled && (w==0 || w==s->logicalw) && (h==0 || h==s->logicalh) && mask==s->lastmask){
    fxwaylandTrace("configure %u serial %u needs no layout\n",(unsigned int)s->window,serial);
    return;
    }
  s->settled=true;
  s->lastmask=mask;
  fxwaylandTrace("configure %u serial %u size %dx%d at scale %.3f\n",(unsigned int)s->window,serial,w,h,s->scale);
  clearElms(&ev,1);
  ev.code=FXXWL_CONFIGURE;
  ev.id=s->window;
  s->logicalw=w;
  s->logicalh=h;
  ev.w=fxwaylandScaleIn(s,w);
  ev.h=fxwaylandScaleIn(s,h);
  ev.data[0]=(FXint)(++s->configuregen);
  fxwaylandPost(s->app,ev);
  }


static const xdg_surface_listener shellSurfaceListener={
  shellConfigure
  };


// Close request of the shell
static void toplevelClose(void* data,xdg_toplevel*){
  FXWaylandSurface* s=(FXWaylandSurface*)data;
  FXWaylandEvent ev;
  clearElms(&ev,1);
  ev.code=FXXWL_CLOSE;
  ev.id=s->window;
  fxwaylandPost(s->app,ev);
  }


// Size hints of the shell; the buffer size follows the window, and the state
// array tells us whether the compositor maximized, filled or focused it
static void toplevelConfigure(void* data,xdg_toplevel*,int32_t width,int32_t height,wl_array* states){
  FXWaylandSurface* s=(FXWaylandSurface*)data;
  FXuint mask=0;
  FXuint i,n=states->size/sizeof(uint32_t);
  for(i=0; i<n; i++){
    switch(((uint32_t*)states->data)[i]){
      case XDG_TOPLEVEL_STATE_MAXIMIZED: mask|=FXXWL_STATE_MAXIMIZED; break;
      case XDG_TOPLEVEL_STATE_FULLSCREEN: mask|=FXXWL_STATE_FULLSCREEN; break;
      case XDG_TOPLEVEL_STATE_ACTIVATED: mask|=FXXWL_STATE_ACTIVATED; break;
      }
    }
  s->state=mask;
  s->wantw=width>0?width:0;             // Zero means "the size is yours"
  s->wanth=height>0?height:0;
  fxwaylandTrace("toplevel configure %u %dx%d\n",(unsigned int)s->window,s->wantw,s->wanth);
  }
static const xdg_toplevel_listener toplevelListener={
  toplevelConfigure,
  toplevelClose
  };


// The compositor tells us who draws the title bar; server side is what we ask
// for, and a compositor that refuses leaves the client to draw nothing yet
static void decorationConfigure(void* data,zxdg_toplevel_decoration_v1*,uint32_t mode){
  FXWaylandSurface* s=(FXWaylandSurface*)data;
  FXint barh=(s->borderless || mode==ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE)?0:fxwaylandBarHeight(s->app);
  fxwaylandTrace("decoration of window %u is %s\n",(unsigned int)s->window,
                 mode==ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE?"server side":"client side");
  if(s->barh!=barh){
    s->barh=barh;
    s->dirty=true;
    fxwaylandExpose(s->app,s->window);
    }
  }


static const zxdg_toplevel_decoration_v1_listener decorationListener={
  decorationConfigure
  };


// Create the surface of a shell
FXWaylandSurface* fxwaylandCreateSurface(FXWaylandApp* app,FXID window,FXbool popup){
  FXWaylandSurface* s;
  FXWaylandSurface* parent;
  FXID owner;
  if(!app || !app->compositor || !app->wmbase) return nullptr;
  s=new FXWaylandSurface();
  s->app=app;
  s->window=window;
  s->popup=nullptr;
  s->toplevel=nullptr;
  s->decoration=nullptr;
  s->dialog=nullptr;
  s->configuregen=0;
  s->parent=nullptr;
  s->btitle.clear();
  s->barh=0;
  s->borderless=false;
  s->nmasks=0;
  clearElms(s->masks,FXMAX_MASKS);
  s->buffers=nullptr;
  s->store=nullptr;
  s->storew=0;
  s->storeh=0;
  s->dirty=false;
  s->configured=false;
  s->wantw=0;
  s->wanth=0;
  s->state=0;
  s->settled=false;
  s->lastmask=0;
  s->width=0;
  s->height=0;
  s->opacity=100;
  s->surface=wl_compositor_create_surface(app->compositor);
  if(!s->surface){ delete s; return nullptr; }
  fxwaylandPrepareScale(app,s);
  s->xdsurface=xdg_wm_base_get_xdg_surface(app->wmbase,s->surface);
  if(!s->xdsurface){ wl_surface_destroy(s->surface); delete s; return nullptr; }
  xdg_surface_add_listener(s->xdsurface,&shellSurfaceListener,s);
  if(!popup){
    s->toplevel=xdg_surface_get_toplevel(s->xdsurface);
    if(s->toplevel){
      xdg_toplevel_add_listener(s->toplevel,&toplevelListener,s);

      // An owned toplevel is a dialog of its owner; the parent keeps it above
      // the window it was opened from
      if(owner=app->childmap.getOwner(window)){
        if(parent=fxwaylandFindSurface(app,owner)){
          if(parent->toplevel){
            xdg_toplevel_set_parent(s->toplevel,parent->toplevel);

            // An owned toplevel is a dialog; a compositor that knows the
            // relationship can keep it in front of its parent and, when the
            // modal loop marks it, refuse the parent's input
            if(app->dialogmanager){
              s->dialog=xdg_wm_dialog_v1_get_xdg_dialog(app->dialogmanager,s->toplevel);
              }
            }
          }
        }

      // Ask for the decorations the desktop draws; a compositor without the
      // protocol gets a title bar from us instead
      if(app->decomanager){
        s->decoration=zxdg_decoration_manager_v1_get_toplevel_decoration(app->decomanager,s->toplevel);
        if(s->decoration){
          zxdg_toplevel_decoration_v1_add_listener(s->decoration,&decorationListener,s);
          zxdg_toplevel_decoration_v1_set_mode(s->decoration,ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
          }
        }
      else{
        s->barh=fxwaylandBarHeight(app);
        }
      }
    }
  fxwaylandTrace("create surface for window %u (%s)\n",(unsigned int)window,popup?"popup":"toplevel");
  s->next=app->surfaces;
  app->surfaces=s;

  // Nothing is mapped before the compositor configured the shell, so ask for
  // the first configure now by committing the surface without a buffer
  wl_surface_commit(s->surface);
  wl_display_flush(app->display);
  return s;
  }


// Mark a dialog modal for as long as a modal invocation runs; a compositor
// that knows the relationship may refuse the input of the parent toplevel
void fxwaylandSetModal(FXWaylandApp* app,FXID window,FXbool modal){
  FXWaylandSurface* s;
  if(!app) return;
  if((s=fxwaylandFindSurface(app,window))!=nullptr && s->dialog){
    if(modal) xdg_dialog_v1_set_modal(s->dialog);
    else xdg_dialog_v1_unset_modal(s->dialog);
    fxwaylandTrace("dialog of window %u is %s\n",(unsigned int)window,modal?"modal":"not modal");
    wl_display_flush(app->display);
    }
  }


// Take away the popups that hang off a popup surface.  The protocol only lets
// the topmost popup be destroyed, so a parent is always dismissed from its
// children down; the core is told about each one so it hides the widget too.
static void fxwaylandDismissChildPopups(FXWaylandApp* app,FXWaylandSurface* parent){
  FXWaylandSurface* child;
  FXWaylandEvent ev;
  FXbool again;
  do{
    again=false;
    for(child=app->surfaces; child; child=child->next){
      if(child->parent==parent && child->popup){
        fxwaylandDismissChildPopups(app,child);
        clearElms(&ev,1);
        ev.code=FXXWL_POPUPDONE;
        ev.id=child->window;
        fxwaylandPost(app,ev);
        fxwaylandDestroySurface(app,child->window);
        again=true;                   // The list changed, start over
        break;
        }
      }
    }
  while(again);
  }


// The compositor dismissed a popup, or its parent went away
static void popupDone(void* data,xdg_popup*){
  FXWaylandSurface* s=(FXWaylandSurface*)data;
  FXWaylandEvent ev;
  clearElms(&ev,1);
  ev.code=FXXWL_POPUPDONE;
  ev.id=s->window;
  fxwaylandPost(s->app,ev);
  fxwaylandTrace("popup done %u\n",(unsigned int)s->window);
  }


// Where the popup ends up; the positioner already asked for what we want
static void popupConfigure(void*,xdg_popup*,int32_t,int32_t,int32_t,int32_t){}

static void popupRepositioned(void*,xdg_popup*,uint32_t){}


static const xdg_popup_listener popupListener={
  popupConfigure,
  popupDone,
  popupRepositioned
  };


// Give a window the popup role, hanging off the surface of its parent
FXbool fxwaylandCreatePopup(FXWaylandApp* app,FXID window,FXID parentwindow,FXint x,FXint y,FXint w,FXint h,FXbool grab){
  FXWaylandSurface* s;
  FXWaylandSurface* parent;
  xdg_positioner* positioner;
  FXRectangle place;
  FXRectangle here;
  if(!app || !app->wmbase || !app->compositor) return false;

  // A popup hangs off the surface of the shell that owns it; without one there
  // is nothing to hang off and the window stays a plain toplevel
  if((parent=fxwaylandShellSurface(app,parentwindow))==nullptr) return false;

  s=new FXWaylandSurface();
  s->app=app;
  s->window=window;
  s->popup=nullptr;
  s->toplevel=nullptr;
  s->parent=parent;
  s->btitle.clear();
  s->barh=0;
  s->borderless=false;
  s->nmasks=0;
  clearElms(s->masks,FXMAX_MASKS);
  s->buffers=nullptr;
  s->store=nullptr;
  s->storew=0;
  s->storeh=0;
  s->dirty=false;
  s->configured=false;
  s->wantw=0;
  s->wanth=0;
  s->state=0;
  s->settled=false;
  s->lastmask=0;
  s->width=0;
  s->height=0;
  s->opacity=100;
  s->surface=wl_compositor_create_surface(app->compositor);
  if(!s->surface){ delete s; return false; }
  fxwaylandPrepareScale(app,s);
  s->xdsurface=xdg_wm_base_get_xdg_surface(app->wmbase,s->surface);
  if(!s->xdsurface){ wl_surface_destroy(s->surface); delete s; return false; }
  xdg_surface_add_listener(s->xdsurface,&shellSurfaceListener,s);

  // The core places every window in screen coordinates, the positioner wants
  // the place inside the surface of the parent
  place=app->childmap.getGlobalGeometry(parent->window);
  here=app->childmap.getGlobalGeometry(window);
  if(w<=0) w=here.w;
  if(h<=0) h=here.h;
  positioner=xdg_wm_base_create_positioner(app->wmbase);
  xdg_positioner_set_size(positioner,fxwaylandScaleOut(parent,w),fxwaylandScaleOut(parent,h));
  xdg_positioner_set_anchor_rect(positioner,fxwaylandScaleOut(parent,x-place.x),fxwaylandScaleOut(parent,y-place.y),1,1);
  xdg_positioner_set_anchor(positioner,XDG_POSITIONER_ANCHOR_TOP_LEFT);
  xdg_positioner_set_gravity(positioner,XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);
  xdg_positioner_set_constraint_adjustment(positioner,XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X|
                                                    XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_Y|
                                                    XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_X|
                                                    XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_Y);
  s->popup=xdg_surface_get_popup(s->xdsurface,parent->xdsurface,positioner);
  xdg_positioner_destroy(positioner);
  if(!s->popup){
    xdg_surface_destroy(s->xdsurface);
    wl_surface_destroy(s->surface);
    delete s;
    return false;
    }
  xdg_popup_add_listener(s->popup,&popupListener,s);

  // A popup takes the pointer for as long as it lives, so that a click outside
  // it dismisses it; without a serial from the pointer we cannot ask for that.
  // A tool tip must not grab: it appears while the user is only moving the
  // pointer, and a grab would eat the click that is meant for the window below.
  // A nested popup does grab, because the protocol wants the parent of a
  // grabbing popup to be a toplevel or another grabbing popup.
  if(grab && app->seat && app->pointerserial){
    xdg_popup_grab(s->popup,app->seat,app->pointerserial);
    }
  fxwaylandTrace("create popup for window %u under %u at %+d%+d %dx%d %s\n",(unsigned int)window,(unsigned int)parent->window,x-place.x,y-place.y,w,h,
                 (grab && app->seat && app->pointerserial)?"with grab":"without grab");
  s->next=app->surfaces;
  app->surfaces=s;
  wl_surface_commit(s->surface);
  wl_display_flush(app->display);
  return true;
  }


// Destroy the surface of a shell
void fxwaylandDestroySurface(FXWaylandApp* app,FXID window){
  FXWaylandSurface* s;
  FXWaylandSurface** link;
  if(!app) return;
  for(link=&app->surfaces; (s=*link)!=nullptr; link=&s->next){
    if(s->window==window){
      *link=s->next;
      fxwaylandTrace("destroy surface of window %u%s\n",(unsigned int)window,s->popup?" (popup)":"");

      // The protocol only allows the topmost popup of a chain to go first, so
      // the popups hanging off this one are dismissed before it
      if(s->popup) fxwaylandDismissChildPopups(app,s);
      fxwaylandFreeBuffers(s);
      freeElms(s->store);
      s->store=nullptr;
      fxwaylandFreeWindowIcon(s);
      fxwaylandFreeIdleInhibit(s);
      fxwaylandFreeScale(s);
      if(s->dialog) xdg_dialog_v1_destroy(s->dialog);
      if(s->decoration) zxdg_toplevel_decoration_v1_destroy(s->decoration);
      if(s->toplevel) xdg_toplevel_destroy(s->toplevel);
      if(s->popup) xdg_popup_destroy(s->popup);
      if(s->xdsurface) xdg_surface_destroy(s->xdsurface);
      if(s->surface) wl_surface_destroy(s->surface);
      delete s;
      return;
      }
    }
  }


/*******************************************************************************/

// The compositor is done with a buffer
static void bufferRelease(void* data,wl_buffer*){
  ((FXWaylandBuffer*)data)->busy=false;
  }


static const wl_buffer_listener bufferListener={
  bufferRelease
  };


// Make a shared memory file of the given size
static int createShmFile(FXuval size){
  const FXchar* dir=getenv("XDG_RUNTIME_DIR");
  FXString name;
  std::vector<FXchar> templatefile;
  int fd;
  if(!dir || !dir[0]) dir="/tmp";
  name.format("%s/fox-shm-XXXXXX",dir);
  templatefile.resize((size_t)name.length()+1);
  memcpy(templatefile.data(),name.text(),(size_t)name.length()+1);
  if((fd=mkstemp(templatefile.data()))<0) return -1;
  unlink(templatefile.data());
  if(ftruncate(fd,(off_t)size)<0){
    close(fd);
    return -1;
    }
  return fd;
  }


// Make one buffer of the given size and map it
static FXWaylandBuffer* createBuffer(FXWaylandApp* app,FXint w,FXint h){
  FXWaylandBuffer* b;
  wl_shm_pool* pool;
  FXuval size=(FXuval)w*h*sizeof(FXColor);
  void* map;
  int fd;
  if(!app->shm) return nullptr;
  if((fd=createShmFile(size))<0){
    fxwarning("unable to create a shared memory buffer of %lu bytes\n",(unsigned long)size);
    return nullptr;
    }
  map=mmap(nullptr,size,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
  if(map==MAP_FAILED){
    close(fd);
    fxwarning("unable to map a shared memory buffer of %lu bytes\n",(unsigned long)size);
    return nullptr;
    }
  pool=wl_shm_create_pool(app->shm,fd,(int32_t)size);
  b=new FXWaylandBuffer();
  b->buffer=wl_shm_pool_create_buffer(pool,0,w,h,w*(FXint)sizeof(FXColor),WL_SHM_FORMAT_ARGB8888);
  wl_shm_pool_destroy(pool);
  close(fd);
  if(!b->buffer){
    munmap(map,size);
    delete b;
    return nullptr;
    }
  wl_buffer_add_listener(b->buffer,&bufferListener,b);
  b->pixels=(FXColor*)map;
  b->map=(FXuchar*)map;
  b->mapsize=size;
  b->width=w;
  b->height=h;
  b->busy=false;
  b->next=nullptr;
  fxwaylandTrace("new buffer %dx%d map %p size %lu\n",w,h,map,(unsigned long)size);
  clearElms(b->pixels,w*h);
  return b;
  }


// Return an idle buffer of the given size
FXWaylandBuffer* fxwaylandAcquireBuffer(FXWaylandSurface* surf,FXint w,FXint h){
  FXWaylandBuffer* b;
  FXWaylandBuffer** link;
  FXuint n=0;
  if(!surf || w<=0 || h<=0) return nullptr;
  // Size change: the old buffers no longer fit
  if(surf->buffers && (surf->width!=w || surf->height!=h)){
    fxwaylandFreeBuffers(surf);
    }
  for(b=surf->buffers; b; b=b->next, n++){
    if(!b->busy) return b;
    }
  // Three buffers are enough; if all are held, the caller waits for a release
  if(n>=3) return nullptr;
  if((b=createBuffer(surf->app,w,h))!=nullptr){
    for(link=&surf->buffers; *link; link=&(*link)->next){}
    *link=b;
    surf->width=w;
    surf->height=h;
    }
  return b;
  }


// Coverage of a pixel by the disc that rounds a corner, sampled 4x4; the same
// sampling the style uses, so the drawn corner and the mask agree
static FXuint cornerCoverage(FXint px,FXint py,FXint cx,FXint cy,FXint radius){
  const FXint samples=4;
  FXdouble rr=(FXdouble)radius*(FXdouble)radius;
  FXint inside=0;
  FXint sx,sy;
  for(sy=0; sy<samples; sy++){
    FXdouble fy=py+(sy+0.5)/samples-cy;
    for(sx=0; sx<samples; sx++){
      FXdouble fx=px+(sx+0.5)/samples-cx;
      if(fx*fx+fy*fy<=rr) inside++;
      }
    }
  return (FXuint)((inside*255+samples*samples/2)/(samples*samples));
  }


// Take the corner pixels of a finished frame away.  The compositor blends them
// with what is behind the surface, so a popup shows the window it covers
// instead of its own background.  Every window of the tree paints into one
// store per shell, so this runs on the finished frame: a menu item that fills
// its whole row cannot paint over the corner.
// A surface that carries the margin of its drop shadow holds the ring in the
// same store: the corner square then reaches into the shadow, so those pixels
// are rebuilt as surface coverage over the shadow instead of being cut away.
// The margin is the inset of the rounded rectangle, which only a popup has.
static FXint shadowMargin(const FXWaylandSurface* s,const FXRectangle& area){
  FXint left=area.x;
  FXint top=area.y;
  FXint right=s->storew-(area.x+area.w);
  FXint bottom=s->storeh-(area.y+area.h);
  if(0<left && left==top && left==right && left==bottom) return left;
  return 0;
  }


// Cut the corners of one rounded rectangle out of the store
static void maskRectangle(FXWaylandSurface* s,const FXRectangle& area,FXint radius){
  FXint r=FXMIN(radius,FXMIN(area.w,area.h)/2);
  FXint margin=shadowMargin(s,area);
  FXint cx[4],cy[4],ox[4],oy[4];
  FXColor* p;
  FXColor c;
  FXuint cov,alpha,shadow,calpha,red,green,blue;
  FXint i,px,py;
  if(r<=0 || area.w<=0 || area.h<=0) return;
  cx[0]=cx[2]=area.x+r;
  cx[1]=cx[3]=area.x+area.w-r;
  cy[0]=cy[1]=area.y+r;
  cy[2]=cy[3]=area.y+area.h-r;
  ox[0]=ox[2]=area.x;
  ox[1]=ox[3]=area.x+area.w-r;
  oy[0]=oy[1]=area.y;
  oy[2]=oy[3]=area.y+area.h-r;
  for(i=0; i<4; i++){
    for(py=0; py<r; py++){
      p=s->store+(FXival)(oy[i]+py)*s->storew+ox[i];
      for(px=0; px<r; px++,p++){
        cov=cornerCoverage(ox[i]+px,oy[i]+py,cx[i],cy[i],r);
        if(cov>=255) continue;
        shadow=0;
        if(0<margin){
          shadow=fxShadowAlpha(fxRoundRectDistance(ox[i]+px+0.5,oy[i]+py+0.5,area.x,area.y,area.w,area.h,r),margin);
          }
        c=*p;
        calpha=(FXuint)c>>24;
        red=FXREDVAL(c);
        green=FXGREENVAL(c);
        blue=FXBLUEVAL(c);

        // Nothing was painted in this pixel; only the shadow survives
        if(calpha==0){
          *p=shadow<<24;
          continue;
          }

        // The store is premultiplied, so the coverage below starts from the
        // color the widget painted, not from the faded product of two passes
        if(calpha<255){
          red=FXMIN(255u,(red*255+calpha/2)/calpha);
          green=FXMIN(255u,(green*255+calpha/2)/calpha);
          blue=FXMIN(255u,(blue*255+calpha/2)/calpha);
          }
        alpha=cov+shadow*(255-cov)/255;
        red=(red*cov+127)/255;
        green=(green*cov+127)/255;
        blue=(blue*cov+127)/255;
        *p=(alpha<<24)|(red<<16)|(green<<8)|blue;
        }
      }
    }
  }


// Cut the corners of every rounded rectangle a shell asked for: its own
// surface, a popup and the shadow margin around it, a scroll area viewport
static void maskCorners(FXWaylandSurface* s){
  FXint i;
  for(i=0; i<s->nmasks; i++) maskRectangle(s,s->masks[i].rect,s->masks[i].radius);
  }


// Round the corners of a rectangle of a window.  Any window of a shell can ask:
// the rectangle is in window coordinates and is kept in store coordinates, so
// the pass that finishes the frame can cut every one of them.
void fxwaylandSetRadius(FXWaylandApp* app,FXID window,FXint radius,FXint x,FXint y,FXint w,FXint h){
  FXWaylandSurface* s;
  FXRectangle place;
  FXRectangle here;
  FXint i,slot=-1;
  if(!app) return;
  if((s=fxwaylandShellSurface(app,window))==nullptr) return;

  // Find the entry of this window, or room for a new one
  for(i=0; i<s->nmasks; i++){
    if(s->masks[i].window==window){ slot=i; break; }
    }
  if(slot<0 && radius>0 && 0<w && 0<h){
    if(s->nmasks<FXMAX_MASKS){
      slot=s->nmasks++;
      }
    else{
      slot=0;                                     // Reuse the oldest entry
      }
    s->masks[slot].window=window;
    }

  if(slot<0){
    s->dirty=true;
    return;
    }

  // A radius of zero drops the rounding again
  if(radius<=0){
    s->masks[slot].radius=0;
    s->masks[slot].rect.x=0;
    s->masks[slot].rect.y=0;
    s->masks[slot].rect.w=0;
    s->masks[slot].rect.h=0;
    s->dirty=true;
    return;
    }

  // Window coordinates inside the store of the shell; the bar pushes the tree
  // down, exactly as it does when a window binds to its store
  place=app->childmap.getGlobalGeometry(s->window);
  here=app->childmap.getGlobalGeometry(window);
  s->masks[slot].radius=radius;
  s->masks[slot].rect.x=here.x-place.x+x;
  s->masks[slot].rect.y=here.y-place.y+s->barh+y;
  s->masks[slot].rect.w=w;
  s->masks[slot].rect.h=h;
  s->dirty=true;
  fxwaylandTrace("round %ux%u at %+d%+d radius %d of window %u\n",(unsigned)w,(unsigned)h,
                 (int)s->masks[slot].rect.x,(int)s->masks[slot].rect.y,radius,(unsigned)window);
  }


// Attach, damage and commit
void fxwaylandCommitBuffer(FXWaylandSurface* surf,FXWaylandBuffer* buf,FXint x,FXint y,FXint w,FXint h){
  if(!surf || !buf) return;

  // The buffer holds device pixels; the viewport says how many logical pixels
  // they cover, which is where the scale of the output comes in
  if(surf->viewport && surf->scale>0.0){
    wp_viewport_set_destination(surf->viewport,
                                FXint(buf->width/surf->scale+0.5),
                                FXint(buf->height/surf->scale+0.5));
    }
  else{

    // No viewporter: the integer scale of the surface is all the compositor
    // knows, and a fractional one is rounded to the nearest step
    FXint iscale=FXint(surf->scale+0.5);
    if(iscale<1) iscale=1;
    if(iscale!=surf->bufscale){
      surf->bufscale=iscale;
      wl_surface_set_buffer_scale(surf->surface,iscale);
      }
    }
  wl_surface_damage_buffer(surf->surface,x,y,w,h);
  wl_surface_attach(surf->surface,buf->buffer,0,0);
  wl_surface_commit(surf->surface);
  buf->busy=true;
  }


// Make a buffer that belongs to no surface, such as the icon of a toplevel
FXWaylandBuffer* fxwaylandCreateImageBuffer(FXWaylandApp* app,FXint w,FXint h){
  if(!app || w<=0 || h<=0) return nullptr;
  return createBuffer(app,w,h);
  }


// Drop such a buffer again
void fxwaylandDestroyImageBuffer(FXWaylandBuffer* buf){
  FXuval size;
  if(!buf) return;
  size=(FXuval)buf->width*buf->height*sizeof(FXColor);
  if(buf->buffer) wl_buffer_destroy(buf->buffer);
  if(buf->map) munmap(buf->map,size);
  delete buf;
  }


// Write a committed buffer as PPM when FOX_WAYLAND_DUMP is set; a client side
// title bar is part of the name, so a test knows where the client area starts.
// FOX_WAYLAND_DUMP_FRAMES puts the number of the frame into the name as well,
// so that a drag which commits many frames of one size keeps all of them
// instead of the last one; a test needs that to check every frame of a drag and
// not only the frame it ends on.
// FOX_WAYLAND_DUMP_ALPHA writes a PAM with the alpha channel instead, which is
// how a test tells a transparent corner from an opaque one; the RGB values are
// un-premultiplied there, because PAM carries straight alpha.
void fxwaylandDumpBuffer(FXWaylandSurface* surf,FXWaylandBuffer* buf){
  static FXuint serial=0;
  const FXchar* dir=getenv("FOX_WAYLAND_DUMP");
  const FXchar* frames=getenv("FOX_WAYLAND_DUMP_FRAMES");
  const FXchar* alpha=getenv("FOX_WAYLAND_DUMP_ALPHA");
  FXString bar;
  FXString path;
  FXString part;
  FXbool withalpha;
  FILE* fp;
  FXint x,y;
  FXuint r,g,b,a;
  FXColor c;
  if(!dir || !dir[0] || !buf) return;
  if(surf->barh>0) bar.format("-bar%d",surf->barh);
  withalpha=(alpha && alpha[0])!=0;
  if(frames && frames[0]){
    path.format("%s/window-%u-%dx%d%s-%u.%s",dir,(unsigned int)surf->window,buf->width,buf->height,bar.text(),++serial,withalpha?"pam":"ppm");
    }
  else{
    path.format("%s/window-%u-%dx%d%s.%s",dir,(unsigned int)surf->window,buf->width,buf->height,bar.text(),withalpha?"pam":"ppm");
    }
  part=path+".part";
  if((fp=fopen(part.text(),"wb"))==nullptr) return;
  if(withalpha) fprintf(fp,"P7\n%d %d\n255\n4\nRGB_ALPHA\n",buf->width,buf->height);
  else fprintf(fp,"P6\n%d %d\n255\n",buf->width,buf->height);
  for(y=0; y<buf->height; y++){
    for(x=0; x<buf->width; x++){
      c=buf->pixels[y*buf->width+x];
      r=FXREDVAL(c);
      g=FXGREENVAL(c);
      b=FXBLUEVAL(c);
      a=(FXuint)c>>24;
      if(withalpha && 0<a && a<255){
        r=FXMIN(255u,(r*255+a/2)/a);
        g=FXMIN(255u,(g*255+a/2)/a);
        b=FXMIN(255u,(b*255+a/2)/a);
        }
      fputc((FXuchar)r,fp);
      fputc((FXuchar)g,fp);
      fputc((FXuchar)b,fp);
      if(withalpha) fputc((FXuchar)a,fp);
      }
    }
  fclose(fp);
  rename(part.text(),path.text());
  }


// Drop the buffer pool of a surface
void fxwaylandFreeBuffers(FXWaylandSurface* surf){
  FXWaylandBuffer* b;
  FXWaylandBuffer* n;
  if(!surf) return;
  fxwaylandTrace("free buffers of window %u\n",(unsigned int)surf->window);
  for(b=surf->buffers; b; b=n){
    n=b->next;
    if(b->map) munmap(b->map,b->mapsize);
    if(b->buffer){ wl_buffer_destroy(b->buffer); }
    delete b;
    }
  surf->buffers=nullptr;
  surf->width=0;
  surf->height=0;
  }


/*******************************************************************************/

// Give the backing store of a surface the size of its shell; content that does
// not fit is dropped, which is what a resize does to a window anyway
static FXbool resizeStore(FXWaylandSurface* s,FXint w,FXint h){
  if(s->store && s->storew==w && s->storeh==h) return true;
  freeElms(s->store);
  s->store=nullptr;
  s->storew=0;
  s->storeh=0;
  if(w<=0 || h<=0) return false;
  if(!allocElms(s->store,w*h)) return false;
  clearElms(s->store,w*h);
  s->storew=w;
  s->storeh=h;
  fxwaylandTrace("store of window %u is %dx%d\n",(unsigned int)s->window,w,h);
  return true;
  }


// Ask the compositor to resize a toplevel from an edge or corner
FXbool fxwaylandStartResize(FXWaylandApp* app,FXID window,FXint edge){
  FXWaylandSurface* s;
  if(!app || !app->seat || !app->pointerserial) return false;
  if((s=fxwaylandShellSurface(app,window))==nullptr || !s->toplevel) return false;
  if(edge<=0 || (edge&~15)!=0) return false;
  xdg_toplevel_resize(s->toplevel,app->seat,app->pointerserial,(uint32_t)edge);
  fxwaylandTrace("resize window %u with serial %u\n",(unsigned int)window,app->pointerserial);
  return true;
  }


// Bind a window to the backing store of its shell.  The buffer handed out is
// the whole store with the drawing origin of the window set into it: a window
// that hangs out of the store to the left or above has a negative origin, and
// the clip is what keeps the rasterizer inside pixels that exist.  Cutting the
// buffer down to the visible part instead moved the origin of the drawing, and
// the content of a sub-window dragged to the corner of an MDI client grew over
// its neighbours
FXbool fxwaylandBindWindow(FXWaylandApp* app,FXID window,FXColor*& pixels,FXint& w,FXint& h,FXint& stride,FXint& ox,FXint& oy,FXRectangle& visible){
  FXWaylandSurface* s;
  FXRectangle shell;
  FXRectangle place;
  FXRectangle here;
  FXRectangle above;
  FXID up;
  if(!app) return false;

  // Every window of a shell draws into one frame; a hidden window would write
  // its pixels on top of the visible page.  X11 and Win32 drop the drawing of
  // an unmapped window in the server, so a DC on it has nothing to draw into
  if(!app->childmap.isVisible(window)){
    pixels=nullptr;
    return false;
    }
  if((s=fxwaylandShellSurface(app,window))==nullptr) return false;

  // The store is as large as the shell, plus the client side title bar; every
  // window of the tree paints into it at its own place, which is why a window
  // can be repainted on its own
  shell=app->childmap.getGeometry(s->window);
  if(!resizeStore(s,shell.w,shell.h+s->barh)) return false;

  // Origin of the window inside the shell; the table reports screen
  // coordinates, so the place of the shell itself comes off again, and the bar
  // pushes the whole tree down
  place=app->childmap.getGlobalGeometry(s->window);
  here=app->childmap.getGlobalGeometry(window);
  ox=here.x-place.x;
  oy=here.y-place.y+s->barh;
  pixels=s->store;
  w=s->storew;
  h=s->storeh;
  stride=s->storew;

  // The part of the window that is inside the windows above it.  X11 never
  // lets a child draw outside its parent, but here every window of a shell
  // writes into the same buffer, and a scrolled child is larger than the
  // window that scrolls it
  visible=FXRectangle(0,0,app->childmap.getGeometry(window).w,app->childmap.getGeometry(window).h);
  for(up=app->childmap.getParent(window); up && up!=s->window; up=app->childmap.getParent(up)){
    above=app->childmap.getGlobalGeometry(up);
    above.x-=here.x;
    above.y-=here.y;
    visible*=above;
    visible.w=FXMAX(visible.w,0);
    visible.h=FXMAX(visible.h,0);
    }

  // The store seen from the window; a window that hangs out of it is clipped
  // to the part that exists instead of running past the end of the buffer
  visible*=FXRectangle(-ox,-oy,s->storew,s->storeh);
  visible.w=FXMAX(visible.w,0);
  visible.h=FXMAX(visible.h,0);
  s->dirty=true;

  // A window entirely outside the store has nothing to paint into
  if(visible.w<=0 || visible.h<=0){
    pixels=nullptr;
    return false;
    }
  fxwaylandTrace("bind window %u store %dx%d origin %+d%+d visible %dx%d at %+d%+d\n",(unsigned int)window,s->storew,s->storeh,ox,oy,visible.w,visible.h,visible.x,visible.y);
  return true;
  }


// Post a paint for a window and its children in stacking order.  The wave
// repaints the whole tree, so a paint must not hand the area back to the
// windows above it; state 2 tells the dispatch that the wave is complete.
static void exposeTreeOrdered(FXWaylandApp* app,FXID window){
  FXWaylandEvent ev;
  FXRectangle r;
  FXID child;
  if(!app || !window || !app->childmap.isVisible(window)) return;
  r=app->childmap.getGeometry(window);
  if(0<r.w && 0<r.h){
    clearElms(&ev,1);
    ev.type=0;
    ev.id=window;
    ev.x=0;
    ev.y=0;
    ev.w=r.w;
    ev.h=r.h;
    ev.code=FXXWL_EXPOSE;
    ev.state=2;                 // Posted in tree order, hands nothing on
    fxwaylandPost(app,ev);
    }
  for(child=app->childmap.getFirst(window); child; child=app->childmap.getNext(child)){
    exposeTreeOrdered(app,child);
    }
  }


// Drop queued paints and repaint every shell; the update batch only needs the
// final state, and one full pass puts the windows into stacking order again
void fxwaylandRepaintAll(FXWaylandApp* app){
  FXWaylandSurface* s;
  FXuint i,out;
  if(!app) return;

  // Keep input events, drop the paints of intermediate states
  out=app->eventhead;
  for(i=app->eventhead; i<app->eventcount; i++){
    if(app->events[i].code!=FXXWL_EXPOSE) app->events[out++]=app->events[i];
    }
  app->eventcount=out;
  if(app->eventhead==app->eventcount) app->eventhead=app->eventcount=0;
  app->numpaints=0;
  app->numcovered=0;
  app->nummoved=0;

  for(s=app->surfaces; s; s=s->next){
    if(s->configured && s->store) exposeTreeOrdered(app,s->window);
    }
  }


// A queued paint still has to reach the shared store before the frame goes out
FXbool fxwaylandPaintPending(FXWaylandApp* app){
  FXuint i;
  for(i=app->eventhead; i<app->eventcount; i++){
    if(app->events[i].code==FXXWL_EXPOSE) return true;
    }
  return false;
  }


// Set the opacity the next committed frames are scaled by
void fxwaylandSetOpacity(FXWaylandApp* app,FXID window,FXint opacity){
  FXWaylandSurface *s;
  s=fxwaylandFindSurface(app,window);
  if(!s) return;
  s->opacity=FXCLAMP(0,opacity,100);
  s->dirty=true;
  fxwaylandExpose(app,window);
  }


// Scale a finished ARGB frame by the shell opacity
static void scaleOpacity(FXColor* pixels,FXint count,FXint opacity){
  FXuint alpha;
  FXuint red;
  FXuint green;
  FXuint blue;
  FXColor c;
  for(FXint i=0; i<count; i++){
    c=pixels[i];
    alpha=(FXALPHAVAL(c)*opacity+50)/100;
    red=(FXREDVAL(c)*opacity+50)/100;
    green=(FXGREENVAL(c)*opacity+50)/100;
    blue=(FXBLUEVAL(c)*opacity+50)/100;
    pixels[i]=FXRGBA(red,green,blue,alpha);
    }
  }


// Commit the shells that were painted since the last call
void fxwaylandFlushFrames(FXWaylandApp* app){
  FXWaylandSurface* s;
  FXWaylandBuffer* b;
  if(!app) return;

  // An update batch holds the frame back until every queued paint is done, so
  // a mode or theme change becomes one commit instead of a series of partial
  // frames that show the old content at the new geometry
  if(app->updatebatch>0) return;
  if(app->deferflush){
    if(fxwaylandPaintPending(app)) return;

    if(app->flushgeneration!=app->paintgeneration){
      app->flushgeneration=app->paintgeneration;
      return;
      }
    app->deferflush=false;
    }

  for(s=app->surfaces; s; s=s->next){
    if(s->dirty && s->store){

      // Nothing is shown before the compositor configured the shell
      if(!s->configured) continue;

      // A recycled buffer starts blank, so the whole store goes into it; the
      // client side title bar is painted into the store right before that
      if(s->barh>0) fxwaylandPaintBar(app,s);
      if(0<s->nmasks) maskCorners(s);
      if((b=fxwaylandAcquireBuffer(s,s->storew,s->storeh))!=nullptr){
        memcpy(b->pixels,s->store,(FXuval)s->storew*s->storeh*sizeof(FXColor));
        if(s->opacity<100) scaleOpacity(b->pixels,s->storew*s->storeh,s->opacity);
        fxwaylandCommitBuffer(s,b,0,0,b->width,b->height);
        fxwaylandDumpBuffer(s,b);
        s->dirty=false;
        fxwaylandTrace("commit window %u %dx%d\n",(unsigned int)s->window,b->width,b->height);
        }
      }
    }
  // Nothing is queued once the frame is on its way; a paint that was dropped
  // because its window hid or went away would otherwise stay on the list
  fxwaylandPaintFlushed(app);

  // The requests sit in the client buffer until we push them out
  if(app->display) wl_display_flush(app->display);
  }


// Take the content away from a shell surface
void fxwaylandHideSurface(FXWaylandSurface* surf){
  if(!surf || !surf->surface) return;

  // Nothing to commit for a hidden shell; the store keeps its content so that
  // showing it again has something to copy from
  surf->dirty=false;

  // A surface without a buffer shows nothing
  wl_surface_attach(surf->surface,nullptr,0,0);
  wl_surface_commit(surf->surface);
  if(surf->app->display) wl_display_flush(surf->app->display);
  }

}

#endif
