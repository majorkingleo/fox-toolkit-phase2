/********************************************************************************
*                                                                               *
*              P e r - p i x e l   A l p h a   ( W i n 3 2 )                   *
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
#include "FXElement.h"
#include "FXArray.h"
#include "FXHash.h"
#include "FXMutex.h"
#include "FXSize.h"
#include "FXPoint.h"
#include "FXRectangle.h"
#include "FXString.h"
#include "FXStringDictionary.h"
#include "FXSettings.h"
#include "FXRegistry.h"
#include "FXEvent.h"
#include "FXWindow.h"
#include "FXApp.h"
#include "fxpriv.h"

#if defined(WIN32)

/*
  Notes:

  - A Win32 window surface has no per-pixel alpha.  In background mode every
    widget of the shell paints into one shared top-level 32-bit premultiplied
    ARGB DIB, with the viewport origin of the window being painted.  The
    top-level shell presents that DIB through WS_EX_LAYERED and
    UpdateLayeredWindow; child HWNDs stay alive for input, layout and focus,
    but their own window DCs are not used for painting.
  - Non-alpha widgets have their alpha byte forced to 255 over the part of the
    shared DIB they painted (their child windows are clipped out by the GDI
    clip established in GetDC).  The terminal widget painted through the alpha
    path (clearRectangleAlpha and alpha-aware text/lines) leaves its real
    premultiplied alpha in place.
  - A fully transparent pixel is lifted to alpha 1 when the frame is presented:
    layered windows are hit-tested per pixel and an alpha of 0 would let clicks
    in an empty terminal background fall through to the desktop.
*/

#define FXALPHASHELLPROP   TEXT("FOXAlphaShell")
#define FXALPHACONTENTPROP TEXT("FOXAlphaContent")

using namespace FX;

/*******************************************************************************/

namespace FX {

namespace {

struct FXAlphaFrame {
  int   saved;      // Saved DC state
  FXint x;          // Window client origin in the shell DIB
  FXint y;
  FXint width;      // Window client size
  FXint height;
  FXbool content;   // Window paints its own alpha (terminal background mode)
  };

struct FXAlphaShell {
  HWND         shell;
  HDC          dc;
  HBITMAP      bitmap;
  HBITMAP      oldbitmap;
  FXColor*     pixels;
  FXint        width;           // Size of the whole window, frame included
  FXint        height;
  FXint        offx;            // Client origin inside the window rectangle
  FXint        offy;
  FXint        depth;
  FXbool       presenting;
  FXAlphaFrame frames[64];
  };


FXAlphaShell* getAlphaShell(HWND shell){
  return (FXAlphaShell*)GetProp(shell,FXALPHASHELLPROP);
  }


FXbool isAlphaContent(HWND window){
  return GetProp(window,FXALPHACONTENTPROP)!=nullptr;
  }


BOOL CALLBACK findContentProc(HWND window,LPARAM lparam){
  if(isAlphaContent(window)){
    *(FXbool*)lparam=true;
    return FALSE;
    }
  return TRUE;
  }


FXbool shellHasContent(HWND shell){
  FXbool found=isAlphaContent(shell);
  if(!found) EnumChildWindows(shell,findContentProc,(LPARAM)&found);
  return found;
  }


FXbool resizeAlphaShell(FXAlphaShell* s){
  RECT rect;
  POINT origin;
  FXint width,height;
  FXbool resized;
  BITMAPINFO info;
  if(!s || !IsWindow(s->shell)) return false;

  // UpdateLayeredWindow() replaces the whole window surface, frame included: the
  // bitmap has to be the window rectangle
  GetWindowRect(s->shell,&rect);
  width=FXMAX(1,rect.right-rect.left);
  height=FXMAX(1,rect.bottom-rect.top);
  origin.x=0;
  origin.y=0;
  ClientToScreen(s->shell,&origin);
  s->offx=origin.x-rect.left;
  s->offy=origin.y-rect.top;
  if(s->bitmap && s->width==width && s->height==height) return true;
  resized=(s->bitmap!=nullptr);
  if(s->bitmap){
    SelectObject(s->dc,s->oldbitmap);
    DeleteObject(s->bitmap);
    s->bitmap=nullptr;
    s->pixels=nullptr;
    }
  clearElms(&info,1);
  info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth=width;
  info.bmiHeader.biHeight=-height;
  info.bmiHeader.biPlanes=1;
  info.bmiHeader.biBitCount=32;
  info.bmiHeader.biCompression=BI_RGB;
  s->bitmap=CreateDIBSection(s->dc,&info,DIB_RGB_COLORS,(void**)&s->pixels,nullptr,0);
  if(!s->bitmap) return false;
  s->oldbitmap=(HBITMAP)SelectObject(s->dc,s->bitmap);
  s->width=width;
  s->height=height;
  clearElms(s->pixels,(FXuval)width*height);

  // The new surface is empty.  A child window that was only moved keeps its
  // old pixels as far as the system knows and gets no WM_PAINT, which left a
  // transparent hole where it should be: have every window paint again
  if(resized) RedrawWindow(s->shell,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
  return true;
  }


// Force an opaque window's painted pixels to alpha 255, leaving its child
// windows' pixels untouched
void opaqueWindow(FXAlphaShell* s,FXint ox,FXint oy,FXint width,FXint height,const FXRectangle& clip,FXID window){
  RECT childrects[64];
  FXint nchildren=0;
  FXint y,x;
  HWND child;
  for(child=GetWindow((HWND)window,GW_CHILD); child && nchildren<64; child=GetWindow(child,GW_HWNDNEXT)){
    RECT cr;
    if(!IsWindowVisible(child)) continue;
    GetWindowRect(child,&cr);
    MapWindowPoints(HWND_DESKTOP,(HWND)window,(POINT*)&cr,2);
    childrects[nchildren++]=cr;
    }
  for(y=FXMAX(0,clip.y); y<FXMIN(height,clip.y+clip.h); y++){
    FXint sy=oy+y;
    if(sy<0 || sy>=s->height) continue;
    FXColor* row=s->pixels+(FXuval)sy*s->width;
    for(x=FXMAX(0,clip.x); x<FXMIN(width,clip.x+clip.w); x++){
      FXint sx=ox+x;
      FXbool inChild=false;
      if(sx<0 || sx>=s->width) continue;
      for(FXint i=0; i<nchildren; i++){
        if(childrects[i].left<=x && x<childrects[i].right && childrects[i].top<=y && y<childrects[i].bottom){
          inChild=true;
          break;
          }
        }
      if(!inChild) row[sx]=(row[sx]&0x00ffffffu)|0xff000000u;
      }
    }
  }


void presentAlphaShell(FXAlphaShell* s){
  POINT src;
  POINT dst;
  SIZE size;
  RECT wr;
  RECT cr;
  BLENDFUNCTION blend;
  FXColor c;
  FXuval count;
  if(!s || !s->bitmap || !IsWindow(s->shell) || s->presenting) return;

  // Presenting validates the whole window: let the windows that are still waiting
  // for a paint draw into the DIB first
  s->presenting=true;
  RedrawWindow(s->shell,nullptr,nullptr,RDW_UPDATENOW|RDW_ALLCHILDREN);
  s->presenting=false;
  GdiFlush();

  // The layered surface replaces the frame too: have the system draw the
  // non-client area into the DIB and make it opaque
  GetClientRect(s->shell,&cr);
  SetViewportOrgEx(s->dc,0,0,nullptr);
  SendMessage(s->shell,WM_PRINT,(WPARAM)s->dc,PRF_NONCLIENT);
  GdiFlush();
  for(FXint y=0; y<s->height; y++){
    FXbool rowclient=(s->offy<=y && y<s->offy+cr.bottom);
    for(FXint x=0; x<s->width; x++){
      if(rowclient && s->offx<=x && x<s->offx+cr.right) continue;
      s->pixels[(FXuval)y*s->width+x]|=0xff000000u;
      }
    }
  count=(FXuval)s->width*s->height;
  for(FXuval i=0; i<count; i++){
    c=s->pixels[i];
    if((c&0xff000000u)==0) s->pixels[i]=0x01000000u;
    }
  GetWindowRect(s->shell,&wr);
  dst.x=wr.left;
  dst.y=wr.top;
  size.cx=s->width;
  size.cy=s->height;
  src.x=0;
  src.y=0;
  blend.BlendOp=AC_SRC_OVER;
  blend.BlendFlags=0;
  blend.SourceConstantAlpha=255;
  blend.AlphaFormat=AC_SRC_ALPHA;
  UpdateLayeredWindow(s->shell,nullptr,&dst,&size,s->dc,&src,0,&blend,ULW_ALPHA);
  }


void destroyAlphaShell(FXAlphaShell* s){
  if(!s) return;
  if(s->dc){
    if(s->bitmap) SelectObject(s->dc,s->oldbitmap);
    if(s->bitmap) DeleteObject(s->bitmap);
    DeleteDC(s->dc);
    }
  delete s;
  }


// Find the origin of a window's client area in the shell's client area
FXbool windowOffset(HWND window,HWND shell,FXint& ox,FXint& oy,FXint& width,FXint& height){
  RECT rect;
  POINT pt;
  if(!IsWindow(window)) return false;
  GetClientRect(window,&rect);
  width=FXMAX(0,rect.right-rect.left);
  height=FXMAX(0,rect.bottom-rect.top);
  if(window==shell){
    ox=0;
    oy=0;
    return true;
    }
  pt.x=0;
  pt.y=0;
  ClientToScreen(window,&pt);
  ScreenToClient(shell,&pt);
  ox=pt.x;
  oy=pt.y;
  return true;
  }

}

/*******************************************************************************/

// Notify the Win32 alpha path that a widget wants per-pixel background alpha
void fxwin32AlphaSetWidget(FXID window,FXbool on){
  HWND hwnd=(HWND)window;
  HWND shell;
  FXAlphaShell *s;
  FXbool was;
  FXbool want;
  if(!hwnd || !IsWindow(hwnd)) return;
  was=isAlphaContent(hwnd);
  if(on!=was){
    if(on) SetProp(hwnd,FXALPHACONTENTPROP,(HANDLE)1);
    else RemoveProp(hwnd,FXALPHACONTENTPROP);
    }
  shell=GetAncestor(hwnd,GA_ROOT);
  if(!shell) return;
  s=getAlphaShell(shell);
  want=shellHasContent(shell);
  if(want && !s){
    s=new FXAlphaShell;
    clearElms(s,1);
    s->shell=shell;
    s->dc=CreateCompatibleDC(nullptr);
    if(!s->dc){ delete s; return; }
    if(!resizeAlphaShell(s)){ destroyAlphaShell(s); return; }
    SetProp(shell,FXALPHASHELLPROP,(HANDLE)s);

    // Whole-window opacity (SetLayeredWindowAttributes) and UpdateLayeredWindow exclude each other:
    // drop the layered state of the window opacity mode before the shell presents its own bitmap
    SetWindowLongPtr(shell,GWL_EXSTYLE,GetWindowLongPtr(shell,GWL_EXSTYLE)&~WS_EX_LAYERED);
    SetWindowLongPtr(shell,GWL_EXSTYLE,GetWindowLongPtr(shell,GWL_EXSTYLE)|WS_EX_LAYERED);
    RedrawWindow(shell,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
  else if(!want && s){
    RemoveProp(shell,FXALPHASHELLPROP);
    SetWindowLongPtr(shell,GWL_EXSTYLE,GetWindowLongPtr(shell,GWL_EXSTYLE)&~WS_EX_LAYERED);
    destroyAlphaShell(s);
    RedrawWindow(shell,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
    }
  }


// Return true when the window belongs to a shell presenting per-pixel alpha
FXbool fxwin32AlphaActive(FXID window){
  HWND hwnd=(HWND)window;
  HWND shell;
  if(!hwnd || !IsWindow(hwnd)) return false;
  shell=GetAncestor(hwnd,GA_ROOT);
  return shell && getAlphaShell(shell)!=nullptr;
  }


// Get a DC drawing into the shared shell DIB for this window
FXID fxwin32AlphaGetDC(FXID window){
  HWND hwnd=(HWND)window;
  HWND shell;
  FXAlphaShell *s;
  FXAlphaFrame *f;
  FXint ox,oy,width,height;
  int saved;
  if(!hwnd || !IsWindow(hwnd)) return 0;
  shell=GetAncestor(hwnd,GA_ROOT);
  if(!shell || (s=getAlphaShell(shell))==nullptr) return 0;
  if(s->depth>=64) return 0;
  if(!resizeAlphaShell(s)) return 0;
  if(!windowOffset(hwnd,shell,ox,oy,width,height)) return 0;
  ox+=s->offx;
  oy+=s->offy;
  saved=SaveDC(s->dc);
  SetViewportOrgEx(s->dc,ox,oy,nullptr);
  IntersectClipRect(s->dc,0,0,width,height);
  for(HWND child=GetWindow(hwnd,GW_CHILD); child; child=GetWindow(child,GW_HWNDNEXT)){
    RECT cr;
    if(!IsWindowVisible(child)) continue;
    GetWindowRect(child,&cr);
    MapWindowPoints(HWND_DESKTOP,hwnd,(POINT*)&cr,2);
    ExcludeClipRect(s->dc,cr.left,cr.top,cr.right,cr.bottom);
    }
  f=&s->frames[s->depth++];
  f->saved=saved;
  f->x=ox;
  f->y=oy;
  f->width=width;
  f->height=height;
  f->content=isAlphaContent(hwnd);
  return (FXID)s->dc;
  }


// Release the shared DIB DC, finish the window's alpha and present the shell
int fxwin32AlphaReleaseDC(FXID window,FXID hdc){
  HWND hwnd=(HWND)window;
  HWND shell;
  FXAlphaShell *s;
  FXAlphaFrame *f;
  if(!hwnd || !IsWindow(hwnd)) return 0;
  shell=GetAncestor(hwnd,GA_ROOT);
  if(!shell || (s=getAlphaShell(shell))==nullptr || (FXID)s->dc!=hdc || s->depth<=0) return 0;
  GdiFlush();
  f=&s->frames[s->depth-1];
  if(!f->content){
    FXRectangle clip(0,0,f->width,f->height);
    opaqueWindow(s,f->x,f->y,f->width,f->height,clip,window);
    }
  RestoreDC(s->dc,f->saved);
  s->depth--;
  if(s->depth==0) presentAlphaShell(s);
  return 1;
  }


// Return the shared shell target for the alpha drawing methods of FXDCWindow
FXbool fxwin32AlphaGetTarget(FXID window,FXColor*& pixels,FXint& width,FXint& height,FXint& stride,FXint& ox,FXint& oy){
  HWND hwnd=(HWND)window;
  HWND shell;
  FXAlphaShell *s;
  FXint w,h;
  if(!hwnd || !IsWindow(hwnd)) return false;
  shell=GetAncestor(hwnd,GA_ROOT);
  if(!shell || (s=getAlphaShell(shell))==nullptr) return false;
  if(!resizeAlphaShell(s)) return false;
  if(!windowOffset(hwnd,shell,ox,oy,w,h)) return false;
  ox+=s->offx;
  oy+=s->offy;
  pixels=s->pixels;
  width=s->width;
  height=s->height;
  stride=s->width;
  return true;
  }


// Move a clip region of a window DC to the window's place in the shared shell
// DIB (clip regions are in device units) and keep visible child windows out
void fxwin32AlphaClipRegion(FXID window,FXID hdc,FXID rgn){
  HWND hwnd=(HWND)window;
  HWND shell;
  FXAlphaShell *s;
  POINT org;
  RECT cr;
  if(!hwnd || !IsWindow(hwnd)) return;
  shell=GetAncestor(hwnd,GA_ROOT);
  if(!shell || (s=getAlphaShell(shell))==nullptr || (FXID)s->dc!=hdc) return;
  GetViewportOrgEx(s->dc,&org);
  OffsetRgn((HRGN)rgn,org.x,org.y);
  for(HWND child=GetWindow(hwnd,GW_CHILD); child; child=GetWindow(child,GW_HWNDNEXT)){
    HRGN hole;
    if(!IsWindowVisible(child)) continue;
    GetWindowRect(child,&cr);
    MapWindowPoints(HWND_DESKTOP,hwnd,(POINT*)&cr,2);
    hole=CreateRectRgn(cr.left+org.x,cr.top+org.y,cr.right+org.x,cr.bottom+org.y);
    CombineRgn((HRGN)rgn,(HRGN)rgn,hole,RGN_DIFF);
    DeleteObject(hole);
    }
  }


// Drop the alpha state of a window being destroyed
void fxwin32AlphaDestroyWindow(FXID window){
  HWND hwnd=(HWND)window;
  HWND shell;
  FXAlphaShell *s;
  if(!hwnd || !IsWindow(hwnd)) return;
  if(isAlphaContent(hwnd)){
    RemoveProp(hwnd,FXALPHACONTENTPROP);
    shell=GetAncestor(hwnd,GA_ROOT);
    if(shell && (s=getAlphaShell(shell))!=nullptr && !shellHasContent(shell)){
      RemoveProp(shell,FXALPHASHELLPROP);
      SetWindowLongPtr(shell,GWL_EXSTYLE,GetWindowLongPtr(shell,GWL_EXSTYLE)&~WS_EX_LAYERED);
      destroyAlphaShell(s);
      RedrawWindow(shell,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
      }
    }
  shell=GetAncestor(hwnd,GA_ROOT);
  if(shell==hwnd && (s=getAlphaShell(hwnd))!=nullptr){
    RemoveProp(hwnd,FXALPHASHELLPROP);
    destroyAlphaShell(s);
    }
  }

}

#endif
