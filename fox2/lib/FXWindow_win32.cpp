/********************************************************************************
*                                                                               *
*                  W i n d o w   O b j e c t   ( W i n 3 2 )                    *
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
#include "xincs.h"
#include "fx.h"
#include "fxplatformwindow.h"
#include "fxpriv.h"

#if defined(WIN32)

#define TOPIC_DETAIL    1002
#define TOPIC_EVENT     1011

/*
  Notes:

  - Windows window creation, attaching and destruction; one implementation is
    compiled per build, selected by the same conditional as the rest of the
    platform seam.

  - The window class name, instance handle and creation pointer come in through
    FXWindowCreateInfo; the frame style is derived from the shell flags.
*/


namespace FX {


// Create the native window
FXID fxplatformCreateWindow(const FXWindowCreateInfo& info){
  DWORD dwStyle=WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|WS_CLIPCHILDREN;
  DWORD dwExStyle=WS_EX_NOPARENTNOTIFY;
  HWND hParent=(HWND)info.parent;
  HWND hwnd;
  if(info.flags&WINDOWINFO_SHELL){
    if(info.flags&WINDOWINFO_TOPWINDOW){
      dwStyle=WS_OVERLAPPEDWINDOW|WS_CLIPSIBLINGS|WS_CLIPCHILDREN;
      }
    else if(info.flags&WINDOWINFO_OVERRIDEREDIRECT){
      // To control window placement or control decoration, a window manager
      // often needs to redirect map or configure requests. Popup windows, however,
      // often need to be mapped without a window manager getting in the way.
      dwStyle=WS_POPUP|WS_CLIPSIBLINGS|WS_CLIPCHILDREN;
      dwExStyle=WS_EX_TOOLWINDOW;
      }
    else{
      // Other top-level shell windows (like dialogs)
      dwStyle=WS_POPUP|WS_CAPTION|WS_CLIPSIBLINGS|WS_CLIPCHILDREN;
      dwExStyle=WS_EX_DLGMODALFRAME|WS_EX_TOOLWINDOW;
      }
    if(info.owner) hParent=(HWND)info.owner;
    }

  FXSTATIC_ASSERT(sizeof(FXID)>=sizeof(HWND));

  // Create this window
  hwnd=CreateWindowEx(dwExStyle,(TCHAR*)info.classname,nullptr,dwStyle,info.x,info.y,info.w,info.h,hParent,nullptr,(HINSTANCE)info.instance,info.userdata);
  if(!hwnd) return 0;

  // We put the XdndAware property on all toplevel windows, so that
  // when dragging, we need to search no further than the toplevel window.
  if(info.flags&WINDOWINFO_SHELL){
    HANDLE propdata=(HANDLE)XDND_PROTOCOL_VERSION;
    SetProp(hwnd,(LPCTSTR)MAKELONG(info.xdndaware,0),propdata);
    }

  // Show if it was supposed to be.  Apparently, initial state
  // is neither shown nor hidden, so an explicit hide is needed.
  // Patch thanks to "Glenn Shen" <shen@hks.com>
  if(info.flags&WINDOWINFO_SHOWN)
    ShowWindow(hwnd,SW_SHOWNOACTIVATE);
  else
    ShowWindow(hwnd,SW_HIDE);

  return (FXID)hwnd;
  }


// Take over a window belonging to another application
void fxplatformAttachWindow(const FXWindowCreateInfo& info,FXID window){
  // Reparent under what WE think the parent is
  SetParent((HWND)window,(HWND)info.parent);
  }


static void clearCornerRadius(HWND window);


// Destroy a native window we own
void fxplatformDestroyWindow(void*,FXID window,FXID shell,FXID,FXID xdndaware){
  // Drop the per-pixel background alpha state first
  fxwin32AlphaDestroyWindow(window);

  // Forget the rounded rectangle the window region was built from
  clearCornerRadius((HWND)window);

  // A popup carries its drop shadow in a second window
  fxshadowDestroy(window);

  // Delete the XdndAware property of a toplevel window
  if(shell==window){
    RemoveProp((HWND)window,(LPCTSTR)MAKELONG(xdndaware,0));
    }

  // Zap the window
  DestroyWindow((HWND)window);
  }


// Get this window's device context
FXID FXWindow::GetDC() const {
  FXID hdc=fxwin32AlphaGetDC(xid);
  return hdc ? hdc : ::GetDC((HWND)xid);
  }


// Release it
int FXWindow::ReleaseDC(FXID hdc) const {
  if(fxwin32AlphaReleaseDC(xid,hdc)) return 1;
  return ::ReleaseDC((HWND)xid,(HDC)hdc);
  }


// Window class
const void* FXWindow::GetClass() const { return TEXT("FXWindow"); }


// Move, resize or both
void fxplatformPlaceWindow(void*,FXID window,FXint x,FXint y,FXint w,FXint h,FXint ow,FXint oh,FXbool,FXuint placement){
  UINT flags=SWP_NOZORDER|SWP_NOACTIVATE|SWP_NOOWNERZORDER;
  HWND hwnd=(HWND)window;
  RECT oldrect;
  FXbool alpha=fxwin32AlphaActive(window) && GetAncestor(hwnd,GA_ROOT)!=hwnd;
  if(alpha) GetWindowRect(hwnd,&oldrect);
  if(!(placement&PLACEMENT_X)) flags|=SWP_NOMOVE;
  if(!(placement&(PLACEMENT_W|PLACEMENT_H))) flags|=SWP_NOSIZE;
  SetWindowPos(hwnd,nullptr,x,y,w,h,flags);
  // The window class has no CS_HREDRAW|CS_VREDRAW: those styles also repaint every child of a
  // resized window, so only a window that really changed size is invalidated here
  if((placement&(PLACEMENT_W|PLACEMENT_H)) && (w!=ow || h!=oh)) InvalidateRect(hwnd,nullptr,FALSE);
  // A window in a shared per-pixel alpha bitmap keeps its pixels at the old place:
  // have the parent repaint the background left behind and the window draw again
  if(alpha){
    RECT newrect;
    GetWindowRect(hwnd,&newrect);
    if(!EqualRect(&oldrect,&newrect)){
      HWND parent=GetParent(hwnd);
      if(parent){
        MapWindowPoints(HWND_DESKTOP,parent,(POINT*)&oldrect,2);
        InvalidateRect(parent,&oldrect,FALSE);
        }
      InvalidateRect(hwnd,nullptr,FALSE);
      }
    }
  fxshadowSync(window);
  }


// Win32 draws every widget into its own HWND; no layout suppression needed
void fxplatformBeginLayout(void*){
  }


void fxplatformEndLayout(void*){
  }


// Win32 paints into its own windows; no frame batching needed
void fxplatformBeginUpdate(void*){
  }


void fxplatformEndUpdate(void*){
  }


// Map or unmap
void fxplatformShowWindow(void*,FXID window,FXint,FXint,FXbool shown){
  ShowWindow((HWND)window,shown?SW_SHOWNOACTIVATE:SW_HIDE);
  fxshadowSync(window);
  }


// Reparent under a new parent
void fxplatformReparentWindow(void*,FXID window,FXID parent){
  SetParent((HWND)window,(HWND)parent);
  }


// Raise or lower in the stacking order
void fxplatformRaiseWindow(void*,FXID window,FXbool raised){
  SetWindowPos((HWND)window,raised?HWND_TOP:HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
  fxshadowSync(window);
  }


// Release the mouse grab, restoring the cursor
void fxplatformReleaseMouseGrab(void*,FXID cursor){
  ReleaseCapture();
  if(cursor) SetCursor((HCURSOR)cursor);
  }


// Release the keyboard grab
void fxplatformReleaseKeyboardGrab(void*,FXTime){
  }


// Offset of the client area inside the window; shapes are given in client
// coordinates while SetWindowRgn uses window coordinates, which also include
// the non-client frame of a decorated window
static void fxclientOffset(HWND window,FXint& dx,FXint& dy){
  POINT origin;
  RECT winrect;
  origin.x=0;
  origin.y=0;
  ClientToScreen(window,&origin);
  GetWindowRect(window,&winrect);
  dx=origin.x-winrect.left;
  dy=origin.y-winrect.top;
  }


// Rounded window rectangle in client coordinates, remembered so the window
// region can be rebuilt when the non-client frame changes; the region itself
// lives in window coordinates and would otherwise keep the offset it was given
struct FXCornerRadius {
  FXint radius;
  FXint x,y,w,h;
  FXint offx,offy;      // Non-client offset the region was last built with
  FXbool region;        // True when a window region carries the shape
  };

#define FXCORNERRADIUSPROP TEXT("FOXCornerRadius")

static FXCornerRadius* getCornerRadius(HWND window){
  return (FXCornerRadius*)GetProp(window,FXCORNERRADIUSPROP);
  }

static void clearCornerRadius(HWND window){
  FXCornerRadius *cr=getCornerRadius(window);
  if(cr){
    RemoveProp(window,FXCORNERRADIUSPROP);
    delete cr;
    }
  }


// A shell that presents its own per-pixel alpha bitmap rounds its corners in
// the bitmap; a window region would cut them with hard pixel steps
static FXbool alphaMasksCorners(HWND window){
  return GetAncestor(window,GA_ROOT)==window && fxwin32AlphaActive((FXID)window);
  }


// Suppress the DWM frame a resizable window gets on Windows 11: the thin
// border and the system rounding would otherwise show around the rounded
// window region of a shaped shell
static void applyDwmShape(HWND window){
  typedef HRESULT (WINAPI *DWMSETWINDOWATTRIBUTEPROC)(HWND,DWORD,LPCVOID,DWORD);
  HMODULE dwm=LoadLibraryA("dwmapi.dll");
  DWMSETWINDOWATTRIBUTEPROC setattribute;
  if(!dwm) return;
  setattribute=(DWMSETWINDOWATTRIBUTEPROC)GetProcAddress(dwm,"DwmSetWindowAttribute");
  if(setattribute){
    DWORD corner=1;                 // DWMWCP_DONOTROUND
    DWORD border=0xFFFFFFFEu;       // DWMWA_COLOR_NONE
    setattribute(window,33,&corner,sizeof(corner));
    setattribute(window,34,&border,sizeof(border));
    }
  }


// Build the window region from the client-space rounded rectangle and the
// current non-client offset
static void applyCornerRadius(HWND window,FXCornerRadius *cr){
  FXint r=FXMIN(cr->radius,FXMIN(cr->w,cr->h)/2);
  FXint dx,dy;
  fxclientOffset(window,dx,dy);
  cr->offx=dx;
  cr->offy=dy;
  if(GetAncestor(window,GA_ROOT)==window) applyDwmShape(window);
  if(alphaMasksCorners(window)){
    cr->region=false;
    SetWindowRgn(window,nullptr,false);
    return;
    }
  cr->region=true;
  // SetWindowRgn takes ownership of the region
  SetWindowRgn(window,CreateRoundRectRgn(dx+cr->x,dy+cr->y,dx+cr->x+cr->w+1,dy+cr->y+cr->h+1,r<<1,r<<1),false);
  }


// Rebuild the window region when the non-client offset changed since it was
// set, for instance when the decorations change after the region was created,
// or when the shell started or stopped presenting per-pixel alpha
void fxwin32SyncRegion(FXID window){
  HWND hwnd=(HWND)window;
  FXCornerRadius *cr;
  FXint dx,dy;
  FXbool wantregion;
  if(!hwnd || !IsWindow(hwnd)) return;
  cr=getCornerRadius(hwnd);
  if(!cr) return;
  fxclientOffset(hwnd,dx,dy);
  wantregion=!alphaMasksCorners(hwnd);
  if(dx!=cr->offx || dy!=cr->offy || wantregion!=cr->region) applyCornerRadius(hwnd,cr);
  }


// Return the client-space rounded rectangle of a window, if it has one
FXbool fxwin32GetCornerRadius(FXID window,FXint& radius,FXint& x,FXint& y,FXint& w,FXint& h){
  FXCornerRadius *cr=getCornerRadius((HWND)window);
  if(!cr) return false;
  radius=cr->radius;
  x=cr->x;
  y=cr->y;
  w=cr->w;
  h=cr->h;
  return true;
  }


// Set window shape by means of region
void FXWindow::setShape(const FXRegion& region){
  if(xid){
    FXint dx,dy;
    clearCornerRadius((HWND)xid);
    // Make a copy so as to leave original region intact
    HRGN rgn=CreateRectRgn(0,0,0,0);
    CombineRgn(rgn,(HRGN)region.region,rgn,RGN_COPY);
    fxclientOffset((HWND)xid,dx,dy);
    OffsetRgn(rgn,dx,dy);
    SetWindowRgn((HWND)xid,rgn,false);
    }
  }


// Builds a region from a bitmap
static HRGN makeregion(HDC hdc,FXint w,FXint h){
  const COLORREF clear=RGB(255,255,255);
  HRGN shape,run;
  FXint x,y,z;
  shape=CreateRectRgn(0,0,0,0);
  for(y=0; y<h; y++){
    for(x=0; x<w; ){
      while(x<w && GetPixel(hdc,x,y)==clear) ++x;
      z=x;
      while(x<w && GetPixel(hdc,x,y)!=clear) ++x;
      if(z<x){
        run=CreateRectRgn(z,y,x,y+1);
        CombineRgn(shape,shape,run,RGN_OR);
        DeleteObject(run);
        }
      }
    }
  return shape;
  }


// Set window shape by means of bitmap
void FXWindow::setShape(FXBitmap* bitmap){
  if(!bitmap || !bitmap->id()){ fxerror("%s::setShape: illegal bitmap specified.\n",getClassName()); }
  if(xid){
    HDC hdc=CreateCompatibleDC(nullptr);
    clearCornerRadius((HWND)xid);
    SelectObject(hdc,bitmap->id());
    HRGN rgn=makeregion(hdc,bitmap->getWidth(),bitmap->getHeight());
    SetWindowRgn((HWND)xid,rgn,false);
    DeleteDC(hdc);
    }
  }


// Set window shape by means of bitmap
void FXWindow::setShape(FXIcon* icon){
  if(!icon || !icon->shape){ fxerror("%s::setShape: illegal icon specified.\n",getClassName()); }
  if(xid){
    HDC hdc=CreateCompatibleDC(nullptr);
    clearCornerRadius((HWND)xid);
    SelectObject(hdc,icon->shape);
    HRGN rgn=makeregion(hdc,icon->getWidth(),icon->getHeight());
    SetWindowRgn((HWND)xid,rgn,false);
    DeleteDC(hdc);
    }
  }


// Clear window shape to default rectangle
void FXWindow::clearShape(){
  if(xid){
    clearCornerRadius((HWND)xid);
    SetWindowRgn((HWND)xid,nullptr,false);
    fxshadowDestroy(xid);       // A themed popup's shadow ring goes with its rounded shape
    }
  }


// Round the outer corners of the window; the window region also clips the
// child windows, so a menu item can fill its whole row without covering the
// corner, and the corner pixels show what is behind the popup
void FXWindow::setCornerRadius(FXint radius){
  setCornerRadius(radius,0,0,width,height);
  }


// Round the corners of an inner rectangle of the window
void FXWindow::setCornerRadius(FXint radius,FXint x,FXint y,FXint w,FXint h){
  if(xid){
    FXint r=FXMIN(radius,FXMIN(w,h)/2);
    if(r<=0){
      clearCornerRadius((HWND)xid);
      SetWindowRgn((HWND)xid,nullptr,false);
      fxshadowDestroy(xid);
      return;
      }
    FXCornerRadius *cr=getCornerRadius((HWND)xid);
    if(!cr){
      cr=new FXCornerRadius;
      SetProp((HWND)xid,FXCORNERRADIUSPROP,(HANDLE)cr);
      }
    cr->radius=r;
    cr->x=x;
    cr->y=y;
    cr->w=w;
    cr->h=h;
    applyCornerRadius((HWND)xid,cr);
    // Only a shell carries a drop shadow, and it goes outside the window; an
    // inner rounded viewport would paint one inside its parent
    FXint margin=isShell()?getApp()->getTheme()->metric(METRIC_SHADOW_SIZE,getDisplayScale()):0;
    if(0<margin){
      fxshadowSet(xid,r,margin);
      }
    else{
      fxshadowDestroy(xid);
      }
    }
  }


// Get pointer location (in window coordinates)
FXbool FXWindow::getCursorPosition(FXint& x,FXint& y,FXuint& buttons) const {
  if(xid){
    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient((HWND)xid,&pt);
    x=pt.x; y=pt.y;
    buttons=fxmodifierkeys();
    return true;
    }
  return false;
  }


// Set pointer location (in window coordinates)
// Contributed by David Heath <dave@hipgraphics.com>
FXbool FXWindow::setCursorPosition(FXint x,FXint y){
  if(xid){
    POINT pt;
    pt.x=x;
    pt.y=y;
    ClientToScreen((HWND)xid,&pt);
    SetCursorPos(pt.x,pt.y);
    return true;
    }
  return false;
  }


// Get coordinates from another window (for symmetry)
void FXWindow::translateCoordinatesFrom(FXint& tox,FXint& toy,const FXWindow* fromwindow,FXint fromx,FXint fromy) const {
  if(!fromwindow){ fxerror("%s::translateCoordinatesFrom: from-window is NULL.\n",getClassName()); }
  if(xid && fromwindow->id()){
    POINT pt;
    pt.x=fromx;
    pt.y=fromy;
    ClientToScreen((HWND)fromwindow->id(),&pt);
    ScreenToClient((HWND)xid,&pt);
    tox=pt.x;
    toy=pt.y;
    }
  }


// Get coordinates to another window (for symmetry)
void FXWindow::translateCoordinatesTo(FXint& tox,FXint& toy,const FXWindow* towindow,FXint fromx,FXint fromy) const {
  if(!towindow){ fxerror("%s::translateCoordinatesTo: to-window is NULL.\n",getClassName()); }
  if(xid && towindow->id()){
    POINT pt;
    pt.x=fromx;
    pt.y=fromy;
    ClientToScreen((HWND)xid,&pt);
    ScreenToClient((HWND)towindow->id(),&pt);
    tox=pt.x;
    toy=pt.y;
    }
  }


// Acquire the selection.
// We always generate SEL_SELECTION_LOST and SEL_SELECTION_GAINED
// because we assume the selection types may have changed, and want
// to give target opportunity to allocate the new data for these types.
FXbool FXWindow::acquireSelection(const FXDragType *types,FXuint numtypes){
  if(!types || !numtypes){ fxerror("%s::acquireSelection: should have at least one type to select.\n",getClassName()); }
  if(getApp()->selectionWindow){
    getApp()->selectionWindow->handle(getApp(),FXSEL(SEL_SELECTION_LOST,0),&getApp()->event);
    getApp()->selectionWindow=nullptr;
    freeElms(getApp()->xselTypeList);
    getApp()->xselNumTypes=0;
    }
  if(!getApp()->selectionWindow){
    getApp()->selectionWindow=this;
    getApp()->selectionWindow->handle(getApp(),FXSEL(SEL_SELECTION_GAINED,0),&getApp()->event);
    resizeElms(getApp()->xselTypeList,numtypes);
    copyElms(getApp()->xselTypeList,types,numtypes);
    getApp()->xselNumTypes=numtypes;
    }
  return true;
  }


// Release the selection
FXbool FXWindow::releaseSelection(){
  if(getApp()->selectionWindow==this){
    getApp()->selectionWindow->handle(getApp(),FXSEL(SEL_SELECTION_LOST,0),&getApp()->event);
    getApp()->selectionWindow=nullptr;
    freeElms(getApp()->xselTypeList);
    getApp()->xselNumTypes=0;
    return true;
    }
  return false;
  }


// Acquire the clipboard
// We always generate SEL_CLIPBOARD_LOST and SEL_CLIPBOARD_GAINED
// because we assume the clipboard types may have changed, and want
// to give target opportunity to allocate the new data for these types.
FXbool FXWindow::acquireClipboard(const FXDragType *types,FXuint numtypes){
  if(!types || !numtypes){ fxerror("%s::acquireClipboard: should have at least one type to select.\n",getClassName()); }
  if(getApp()->clipboardWindow){
    getApp()->clipboardWindow->handle(getApp(),FXSEL(SEL_CLIPBOARD_LOST,0),&getApp()->event);
    getApp()->clipboardWindow=nullptr;
    }
  if(xid){
    if(!OpenClipboard((HWND)xid)) return false;
    EmptyClipboard();
    for(FXuint i=0; i<numtypes; i++){ SetClipboardData(types[i],nullptr); }
    CloseClipboard();
    if(GetClipboardOwner()!=xid) return false;
    }
  if(!getApp()->clipboardWindow){
    getApp()->clipboardWindow=this;
    getApp()->clipboardWindow->handle(getApp(),FXSEL(SEL_CLIPBOARD_GAINED,0),&getApp()->event);
    }
  return true;
  }


// Release the clipboard
FXbool FXWindow::releaseClipboard(){
  if(getApp()->clipboardWindow==this){
    getApp()->clipboardWindow->handle(getApp(),FXSEL(SEL_CLIPBOARD_LOST,0),&getApp()->event);
    getApp()->clipboardWindow=nullptr;
    if(xid){
      if(OpenClipboard((HWND)xid)){EmptyClipboard();CloseClipboard();}
      }
    return true;
    }
  return false;
  }


// Set drag rectangle to block events while inside
void FXWindow::setDragRectangle(FXint x,FXint y,FXint w,FXint h,FXbool wantupdates) const {
  if(xid==0){ fxerror("%s::setDragRectangle: window has not yet been created.\n",getClassName()); }
  POINT pt;
  pt.x=x;
  pt.y=y;
  ClientToScreen((HWND)parent->id(),&pt);
  getApp()->xdndRect.x=(short)pt.x;
  getApp()->xdndRect.y=(short)pt.y;
  getApp()->xdndRect.w=w;
  getApp()->xdndRect.h=h;
  }


// Clear drag rectangle
void FXWindow::clearDragRectangle() const {
  if(xid==0){ fxerror("%s::clearDragRectangle: window has not yet been created.\n",getClassName()); }
  getApp()->xdndRect.x=0;
  getApp()->xdndRect.y=0;
  getApp()->xdndRect.w=0;
  getApp()->xdndRect.h=0;
  }


// Update dirty rectangle
void FXWindow::update(FXint x,FXint y,FXint w,FXint h) const {
  if(xid){

    // We toss out rectangles outside the visible area
    if(x>=width || y>=height || x+w<=0 || y+h<=0) return;

    // Intersect with the window
    if(x<0){w+=x;x=0;}
    if(y<0){h+=y;y=0;}
    if(x+w>width){w=width-x;}
    if(y+h>height){h=height-y;}

    // Append the rectangle; it is a synthetic expose event!!
    if(w>0 && h>0){
      RECT r;
      r.left=x;
      r.top=y;
      r.right=x+w;
      r.bottom=y+h;
      InvalidateRect((HWND)xid,&r,true);
      }
    }
  }


// If marked but not yet painted, paint the given area
void FXWindow::repaint(FXint x,FXint y,FXint w,FXint h) const {
  if(xid){

    // We toss out rectangles outside the visible area
    if(x>=width || y>=height || x+w<=0 || y+h<=0) return;

    // Intersect with the window
    if(x<0){w+=x;x=0;}
    if(y<0){h+=y;y=0;}
    if(x+w>width){w=width-x;}
    if(y+h>height){h=height-y;}

    if(w>0 && h>0){
      RECT r;
      r.left=x;
      r.top=y;
      r.right=x+w;
      r.bottom=y+h;
      RedrawWindow((HWND)xid,&r,nullptr,RDW_UPDATENOW);
      }
    }
  }


// Scroll rectangle x,y,w,h by a shift of dx,dy
void FXWindow::scroll(FXint x,FXint y,FXint w,FXint h,FXint dx,FXint dy) const {
  if(xid && 0<w && 0<h && (dx || dy)){
    RECT rect;
    rect.left=x;
    rect.top=y;
    rect.right=x+w;
    rect.bottom=y+h;
    ScrollWindowEx((HWND)xid,dx,dy,&rect,&rect,nullptr,nullptr,SW_INVALIDATE);
    }
  }


// Sent by the drop target
void FXWindow::dropFinished(FXDragAction action) const {
  if(!getApp()->xdndFinishSent){
    if(action==DRAG_ACCEPT) action=getApp()->ansAction;
    PostMessage((HWND)getApp()->xdndSource,WM_DND_FINISH_REJECT+action,0,(LPARAM)xid);
    getApp()->xdndFinishSent=true;
    }
  }




// Start a drag on the types mentioned
FXbool FXWindow::beginDrag(const FXDragType *types,FXuint numtypes){
  if(xid==0){ fxerror("%s::beginDrag: window has not yet been created.\n",getClassName()); }
  if(!isDragging()){
    if(!types || numtypes<1){ fxerror("%s::beginDrag: should have at least one type to drag.\n",getClassName()); }
    getApp()->xdndTypes=CreateFileMappingA(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,(numtypes+1)*sizeof(FXDragType),"XdndTypeList");
    if(getApp()->xdndTypes){
      FXDragType *dragtypes=(FXDragType*)MapViewOfFile(getApp()->xdndTypes,FILE_MAP_WRITE,0,0,0);
      if(dragtypes){
        dragtypes[0]=numtypes;
        copyElms(&dragtypes[1],types,numtypes);
        UnmapViewOfFile(dragtypes);
        }
      }
    getApp()->xdndTarget=0;
    getApp()->ansAction=DRAG_REJECT;
    getApp()->xdndStatusPending=false;
    getApp()->xdndStatusReceived=false;
    getApp()->xdndRect.x=0;
    getApp()->xdndRect.y=0;
    getApp()->xdndRect.w=0;
    getApp()->xdndRect.h=0;
    getApp()->dragWindow=this;
    return true;
    }
  return false;
  }


// Drag to new position
FXbool FXWindow::handleDrag(FXint x,FXint y,FXDragAction action){
  if(xid==0){ fxerror("%s::handleDrag: window has not yet been created.\n",getClassName()); }
  if(action<DRAG_ASK || DRAG_PRIVATE<action){ fxerror("%s::handleDrag: illegal drag action.\n",getClassName()); }
  if(isDragging()){

    HANDLE version=0;
    FXbool forcepos=false;
    POINT point;
    HWND window;

    // Get drop window
    point.x=x;
    point.y=y;
    window=WindowFromPoint(point);      // FIXME wrong for disabled windows
    while(window){
//      version=(FXuint)GetProp(window,(LPCTSTR)MAKELONG(getApp()->xdndAware,0));
      version=GetProp(window,(LPCTSTR)MAKELONG(getApp()->xdndAware,0));
      if(version) break;
      window=GetParent(window);
      }

    // Changed windows
    if(window!=getApp()->xdndTarget){

      // Moving OUT of XDND aware window?
      if(getApp()->xdndTarget!=0){
        PostMessage((HWND)getApp()->xdndTarget,WM_DND_LEAVE,0,(LPARAM)xid);
        }

      // Reset XDND variables
      getApp()->xdndTarget=window;
      getApp()->ansAction=DRAG_REJECT;
      getApp()->xdndStatusPending=false;
      getApp()->xdndStatusReceived=false;
      getApp()->xdndRect.x=x;
      getApp()->xdndRect.y=y;
      getApp()->xdndRect.w=1;
      getApp()->xdndRect.h=1;

      // Moving INTO XDND aware window?
      if(getApp()->xdndTarget!=0){
        PostMessage((HWND)getApp()->xdndTarget,WM_DND_ENTER,0,(LPARAM)xid);
        forcepos=true;
        }
      }

    // Now send a position message
    if(getApp()->xdndTarget!=0){

      // Send position if we're outside the mouse box or ignoring it
     if(forcepos || x<getApp()->xdndRect.x || y<getApp()->xdndRect.y || getApp()->xdndRect.x+getApp()->xdndRect.w<=x || getApp()->xdndRect.y+getApp()->xdndRect.h<=y){

        // No outstanding status message, so send new pos right away
        if(!getApp()->xdndStatusPending){
          PostMessage((HWND)getApp()->xdndTarget,WM_DND_POSITION_REJECT+action,MAKELONG(x,y),(LPARAM)xid);
          getApp()->xdndStatusPending=true;       // Waiting for the other app to respond
          }
        }
      }

    return true;
    }
  return false;
  }




// Terminate the drag; if drop flag is false, don't drop even if accepted.
FXDragAction FXWindow::endDrag(FXbool drop){
  FXDragAction action=DRAG_REJECT;
  if(xid==0){ fxerror("%s::endDrag: window has not yet been created.\n",getClassName()); }
  if(isDragging()){

    FXbool nodrop=true;
    FXuint loops;
    MSG msg;

    // Ever received a status
    if(getApp()->xdndStatusReceived && drop){

      // If a status message is still pending, wait for it
      if(getApp()->xdndStatusPending){
        loops=1000;
        do{
          FXTRACE(TOPIC_EVENT,"Waiting for XdndStatus\n");
          if(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
            getApp()->dispatchEvent(msg);

            // We got the status update, finally
            if(WM_DND_STATUS_REJECT<=msg.message && msg.message<=WM_DND_STATUS_PRIVATE){
              FXTRACE(TOPIC_EVENT,"Got XdndStatus\n");
              getApp()->xdndStatusPending=false;
              break;
              }

            // We got a selection request message, so there is still hope that
            // the target is functioning; lets give it a bit more time...
            if(msg.message==WM_DND_REQUEST){
              FXTRACE(TOPIC_EVENT,"Got SelectionRequest\n");
              loops=1000;
              }
            }
          FXThread::sleep(10000000);
          }
        while(--loops);
        FXTRACE(TOPIC_EVENT,"Waiting for pending XdndStatus\n");
        getApp()->xdndStatusPending=false;
        }

      // Got our status message
      if(!getApp()->xdndStatusPending && getApp()->ansAction!=DRAG_REJECT){

        FXTRACE(TOPIC_EVENT,"Sending XdndDrop\n");
        PostMessage((HWND)getApp()->xdndTarget,WM_DND_DROP,0,(LPARAM)xid);

        // Wait until the target has processed the drop; since the
        // target may be us, we keep processing all XDND related messages
        // while we're waiting here.  After some time, we assume the target
        // may have core dumped and we fall out of the loop.....
        loops=1000;
        do{
          FXTRACE(TOPIC_EVENT,"Waiting for XdndFinish\n");
          if(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
            getApp()->dispatchEvent(msg);

            // Got the finish message; we now know which action was taken
            if(WM_DND_FINISH_REJECT<=msg.message && msg.message<=WM_DND_FINISH_PRIVATE){
              action=(FXDragAction)(msg.message-WM_DND_FINISH_REJECT);
              FXTRACE(TOPIC_EVENT,"Got XdndFinish action=%d\n",action);
              break;
              }

            // We got a selection request message, so there is still hope that
            // the target is functioning; lets give it a bit more time...
            if(msg.message==WM_DND_REQUEST){
              FXTRACE(TOPIC_EVENT,"Got SelectionRequest\n");
              loops=1000;
              }
            }
          FXThread::sleep(10000000);
          }
        while(--loops);

        // We tried a drop
        nodrop=false;
        }
      }

    // Didn't drop, or didn't get any response, so just send a leave
    if(nodrop){
      FXTRACE(TOPIC_EVENT,"Sending XdndLeave\n");
      PostMessage((HWND)getApp()->xdndTarget,WM_DND_LEAVE,0,(LPARAM)xid);
      }

    // Get rid of the shared memory block containing the types list
    if(getApp()->xdndTypes) CloseHandle(getApp()->xdndTypes);
    getApp()->xdndTypes=nullptr;

    // Clean up
    getApp()->xdndTarget=0;
    getApp()->ansAction=DRAG_REJECT;
    getApp()->xdndStatusPending=false;
    getApp()->xdndStatusReceived=false;
    getApp()->xdndRect.x=0;
    getApp()->xdndRect.y=0;
    getApp()->xdndRect.w=0;
    getApp()->xdndRect.h=0;
    getApp()->dragWindow=nullptr;

    }
  return action;
  }


// The string type is predefined and hardwired
const FXDragType FXWindow::stringType=CF_TEXT;


// The image type is predefined and hardwired
const FXDragType FXWindow::imageType=CF_DIB;


// The UTF-16 string type is predefined and hardwired
FXDragType FXWindow::utf16Type=CF_UNICODETEXT;


// Convert a logical length to device pixels
FXint FXWindow::scale(FXint value) const {
  if(dpi) return MulDiv(value,dpi,96);
  return value;
  }


// Convert a device length to logical units
FXint FXWindow::unscale(FXint value) const {
  if(dpi) return MulDiv(value,96,dpi);
  return value;
  }


// Acquire grab; also switches to the drag cursor
void FXWindow::grab(){
  if(xid){
    FXTRACE(TOPIC_DETAIL,"%s::grab %p\n",getClassName(),this);
    if(dragCursor->id()==0){ fxerror("%s::grab: Cursor has not been created yet.\n",getClassName()); }
    if(!shown()){ fxwarning("%s::grab: Window is not visible.\n",getClassName()); }
    SetCapture((HWND)xid);
    if(GetCapture()!=(HWND)xid){
      SetCapture((HWND)xid);
      }
    SetCursor((HCURSOR)dragCursor->id());
    getApp()->mouseGrabWindow=this;
    }
  }


// Release grab; also switches back to the normal cursor
void FXWindow::ungrab(){
  if(xid){
    FXTRACE(TOPIC_DETAIL,"%s::ungrab %p\n",getClassName(),this);
    getApp()->mouseGrabWindow=nullptr;
    ReleaseCapture();
    SetCursor((HCURSOR)defaultCursor->id());
    }
  }


// Grab keyboard device; note grabbing keyboard generates
// SEL_FOCUSIN on the grab-window and SEL_FOCUSOUT on the old
// focus-window
void FXWindow::grabKeyboard(){
  if(xid){
    FXTRACE(TOPIC_DETAIL,"%s::grabKeyboard %p\n",getClassName(),this);
    if(!shown()){ fxwarning("%s::ungrabKeyboard: Window is not visible.\n",getClassName()); }
    SetActiveWindow((HWND)xid); // FIXME Check this
    getApp()->keyboardGrabWindow=this;
    }
  }


// Ungrab keyboard device; note ungrabbing keyboard generates
// SEL_FOCUSOUT on the grab-window and SEL_FOCUSIN on the
// current focus-window
void FXWindow::ungrabKeyboard(){
  if(xid){
    FXTRACE(TOPIC_DETAIL,"%s::ungrabKeyboard %p\n",getClassName(),this);
    getApp()->keyboardGrabWindow=nullptr;
    }
  }


// Show or hide the cursor
void FXWindow::showCursor(FXbool flag){
  if(!cursorShown() && flag){
    if(xid){
      ShowCursor(true);
      }
    flags|=FLAG_CURSOR;
    }
  else if(cursorShown() && !flag){
    if(xid){
      ShowCursor(false);
      }
    flags&=~FLAG_CURSOR;
    }
  }


// Set cursor
void FXWindow::setDefaultCursor(FXCursor* cur){
  if(defaultCursor!=cur){
    if(!cur){ fxerror("%s::setDefaultCursor: NULL cursor argument.\n",getClassName()); }
    if(xid){
      if(cur->id()==0){ fxerror("%s::setDefaultCursor: Cursor has not been created yet.\n",getClassName()); }
      if(cursorShown()){
        if(underCursor() && !grabbed()) SetCursor((HCURSOR)cur->id());
        }
      }
    defaultCursor=cur;
    }
  }


// Set drag cursor
void FXWindow::setDragCursor(FXCursor* cur){
  if(dragCursor!=cur){
    if(!cur){ fxerror("%s::setDragCursor: NULL cursor argument.\n",getClassName()); }
    if(xid){
      if(cur->id()==0){ fxerror("%s::setDragCursor: Cursor has not been created yet.\n",getClassName()); }
      if(grabbed()){
        SetCursor((HCURSOR)cur->id());
        }
      }
    dragCursor=cur;
    }
  }


// Enable the window
void FXWindow::enable(){
  if(!isEnabled()){
    flags|=FLAG_ENABLED;
    if(xid){
      EnableWindow((HWND)xid,true);
      }
    }
  }


// Disable the window
void FXWindow::disable(){
  killFocus();
  if(isEnabled()){
    flags&=~FLAG_ENABLED;
    if(xid){
      EnableWindow((HWND)xid,false);
      if(getApp()->mouseGrabWindow==this){
        ReleaseCapture();
        SetCursor((HCURSOR)defaultCursor->id());
        handle(this,FXSEL(SEL_UNGRABBED,0),&getApp()->event);
        getApp()->mouseGrabWindow=nullptr;
        }
      if(getApp()->keyboardGrabWindow==this){
        getApp()->keyboardGrabWindow=nullptr;
        }
      }
    }
  }


// Apply whole-shell opacity with a layered window
void FXWindow::setOpacity(FXint percent){
  HWND hwnd;
  LONG_PTR style;
  opacity=FXCLAMP(0,percent,100);
  if(!xid || !isShell()) return;
  // In background-alpha mode the shell owns WS_EX_LAYERED and presents a
  // per-pixel bitmap; whole-window opacity is not mixed into that surface
  if(fxwin32AlphaActive(xid)) return;
  hwnd=(HWND)xid;
  style=GetWindowLongPtr(hwnd,GWL_EXSTYLE);
  if(opacity>=100){
    style&=~WS_EX_LAYERED;
    SetWindowLongPtr(hwnd,GWL_EXSTYLE,style);
    }
  else{
    style|=WS_EX_LAYERED;
    SetWindowLongPtr(hwnd,GWL_EXSTYLE,style);
    SetLayeredWindowAttributes(hwnd,0,(BYTE)((opacity*255+50)/100),LWA_ALPHA);
    }
  }


// Layered windows are available on all supported Win32 versions
FXbool FXWindow::isOpacitySupported() const {
  return true;
  }


// Enable or disable per-pixel background alpha for the shell of this widget
void fxplatformSetWindowBackgroundAlpha(FXWindow* window,FXbool on){
  if(window) fxwin32AlphaSetWidget(window->id(),on);
  }


}

#endif
