/********************************************************************************
*                                                                               *
*                         T e r m i n a l   W i d g e t                         *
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
#include "fxkeys.h"
#include "FXMutex.h"
#include "FXSize.h"
#include "FXArray.h"
#include "FXPoint.h"
#include "FXRectangle.h"
#include "FXElement.h"
#include "FXMetaClass.h"
#include "FXString.h"
#include "FXFont.h"
#include "FXEvent.h"
#include "FXDCWindow.h"
#include "FXImage.h"
#include "FXHash.h"
#include "FXStream.h"
#include "FXStringDictionary.h"
#include "FXSettings.h"
#include "FXRegistry.h"
#include "FXAccelTable.h"
#include "FXWindow.h"
#include "FXApp.h"
#include "FXScrollBar.h"
#include "FXScrollArea.h"
#include "FXComposeContext.h"
#include "FXTheme.h"
#include "FXAutoThreadStorageKey.h"
#include "FXThread.h"
#include "FXTerminal.h"
#include "FXTerminalLog.h"
#include "fxterminallogformat.h"
#include "fxterminalscreen.h"
#include "fxterminalcharset.h"
#include "fxterminalparser.h"
#include "fxpty.h"
#include "fxplatform.h"
#include "fxplatformwindow.h"

#include <vector>
#include <algorithm>
#include <memory>

using namespace FX;

/*******************************************************************************/

namespace FX {

// A find match in absolute row and cell coordinates
struct FXTerminalFind {
  FXint row;
  FXint col;
  FXint length;
  };


// Session log sink attached to the screen of one terminal view
class TerminalLogSink : public FXTerminalHistorySink {
public:
  FXTerminalScreen      *screen;
  FXTerminalLogWriter   *writer;
  FXString               pending;
  FXTime                 pendingtime;
  FXbool                 pendingvalid;
  TerminalLogSink():screen(nullptr),writer(nullptr),pendingtime(0),pendingvalid(false){}
  FXTime now() const {
    FXTime t=screen ? screen->getClock() : 0;
    if(t<=0) t=FXThread::time();
    return t;
    }
  void reset(){
    pending.clear();
    pendingtime=0;
    pendingvalid=false;
    }
  void flushLine(){
    if(pendingvalid && writer){
      writer->line(pendingtime,pending,false);
      }
    pending.clear();
    pendingtime=0;
    pendingvalid=false;
    }
  virtual void rowCommitted(const FXTerminalRow& row) override {
    FXString text;
    FXTime stamp;
    if(!writer || !screen) return;
    text=screen->getRowText(row,true);
    stamp=row.stamp>0 ? row.stamp : now();
    if(!pendingvalid){
      pending=text;
      pendingtime=stamp;
      pendingvalid=true;
      }
    else{
      pending+=text;
      }
    if(!row.wrapped) flushLine();
    }
  virtual void screenFlushed() override {
    flushLine();
    }
  virtual void alternateScreen(FXbool on) override {
    if(!writer) return;
    flushLine();
    writer->record(on ? FXLOG_ALT_ENTER : FXLOG_ALT_EXIT,now(),on && screen ? screen->getTitle() : FXString::null);
    }
  virtual void eventTitle(const FXString& title) override {
    if(!writer || !screen) return;
    writer->record(FXLOG_TITLE,now(),title);
    writer->updateInfo(title,screen->getWorkingDirectory());
    }
  virtual void eventDirectory(const FXString& dir) override {
    if(!writer || !screen) return;
    writer->record(FXLOG_DIRECTORY,now(),dir);
    writer->updateInfo(screen->getTitle(),dir);
    }
  virtual void eventResize(FXint cols,FXint rows) override {
    FXString text;
    if(!writer) return;
    text.format("%dx%d",cols,rows);
    writer->record(FXLOG_RESIZE,now(),text);
    }
  };


// Private terminal state
struct FXTerminalPrivate {
  FXTerminalScreen      screen;
  FXTerminalCharset     charset;
  FXTerminalParser      parser;
  FXPty                 pty;
  FXFont               *font;
  FXObject             *notify;
  FXSelector            notifyselector;
  FXint                 cellw;
  FXint                 cellh;
  FXint                 ascent;
  FXint                 padding;
  FXint                 marginleft;
  FXint                 marginright;
  FXint                 margintop;
  FXint                 marginbottom;
  FXint                 contentwidth;
  FXint                 contentheight;
  FXint                 selstartrow;
  FXint                 selstartcol;
  FXint                 selendrow;
  FXint                 selendcol;
  FXint                 anchorrow;
  FXint                 anchorcol;
  FXint                 mousemode;
  FXbool                mousereport;
  FXbool                rightreport;
  FXbool                middlereport;
  FXbool                follow;
  FXbool                blinkon;
  FXbool                fixedpitch;
  FXbool                readwatch;
  FXbool                writewatch;
  FXbool                exitnotified;
  FXint                 kind;
  FXString              term;
  FXString              clipped;
  FXString              clipboardrequest;
  FXString              findpattern;
  FXuint                findflags;
  std::vector<FXwchar>  oddadvance;
  FXint                 findindex;
  std::vector<FXTerminalFind> matches;
  FXString              lasttitle;
  FXString              lastdirectory;
  FXint                 lastbell;
  FXColor               defaultfg;
  FXColor               defaultbg;
  FXColor               cursorcolor;
  FXColor               selbackcolor;
  FXColor               seltextcolor;
  std::vector<FXColor>  custompalette;
  FXbool                customselection;
  FXFont               *customfont;
  FXImage              *backbuffer;
  FXString              fontface;
  FXint                 fontzoom=0;
  FXint                 requestedtransparency;
  FXint                 transparency;
  FXint                 backgroundopacity;
  FXTerminalLogWriter  *sessionlog;
  TerminalLogSink      *logsink;
  FXTerminalPrivate():parser(screen,&charset),font(nullptr),notify(nullptr),notifyselector(0),cellw(1),cellh(1),ascent(1),padding(-1),marginleft(0),marginright(0),margintop(0),marginbottom(0),contentwidth(1),contentheight(1),selstartrow(-1),selstartcol(-1),selendrow(-1),selendcol(-1),anchorrow(-1),anchorcol(-1),mousemode(0),mousereport(false),rightreport(false),middlereport(false),follow(true),blinkon(true),fixedpitch(false),readwatch(false),writewatch(false),exitnotified(false),kind(TERMINAL_XTERM),findflags(0),findindex(-1),lastbell(0),defaultfg(FXRGB(204,204,204)),defaultbg(FXRGB(12,12,12)),cursorcolor(FXRGB(255,255,255)),selbackcolor(FXRGB(38,79,120)),seltextcolor(FXRGB(255,255,255)),customselection(false),customfont(nullptr),backbuffer(nullptr),fontface(FXString::null),requestedtransparency(TRANSPARENCY_OFF),transparency(TRANSPARENCY_OFF),backgroundopacity(100),sessionlog(nullptr),logsink(nullptr){ }
  };


// Object implementation
FXDEFMAP(FXTerminal) FXTerminalMap[]={
  FXMAPFUNC(SEL_PAINT,0,FXTerminal::onPaint),
  FXMAPFUNC(SEL_KEYPRESS,0,FXTerminal::onKeyPress),
  FXMAPFUNC(SEL_LEFTBUTTONPRESS,0,FXTerminal::onLeftBtnPress),
  FXMAPFUNC(SEL_LEFTBUTTONRELEASE,0,FXTerminal::onLeftBtnRelease),
  FXMAPFUNC(SEL_MIDDLEBUTTONPRESS,0,FXTerminal::onMiddleBtnPress),
  FXMAPFUNC(SEL_MIDDLEBUTTONRELEASE,0,FXTerminal::onMiddleBtnRelease),
  FXMAPFUNC(SEL_RIGHTBUTTONPRESS,0,FXTerminal::onRightBtnPress),
  FXMAPFUNC(SEL_RIGHTBUTTONRELEASE,0,FXTerminal::onRightBtnRelease),
  FXMAPFUNC(SEL_MOTION,0,FXTerminal::onMotion),
  FXMAPFUNC(SEL_LEAVE,0,FXTerminal::onLeave),
  FXMAPFUNC(SEL_MOUSEWHEEL,0,FXTerminal::onMouseWheel),
  FXMAPFUNC(SEL_FOCUSIN,0,FXTerminal::onFocusIn),
  FXMAPFUNC(SEL_FOCUSOUT,0,FXTerminal::onFocusOut),
  FXMAPFUNC(SEL_IME_START,0,FXTerminal::onIMEStart),
  FXMAPFUNC(SEL_CLIPBOARD_LOST,0,FXTerminal::onClipboardLost),
  FXMAPFUNC(SEL_CLIPBOARD_REQUEST,0,FXTerminal::onClipboardRequest),
  FXMAPFUNC(SEL_SELECTION_LOST,0,FXTerminal::onSelectionLost),
  FXMAPFUNC(SEL_SELECTION_REQUEST,0,FXTerminal::onSelectionRequest),
  FXMAPFUNC(SEL_IO_READ,FXTerminal::ID_READ,FXTerminal::onRead),
  FXMAPFUNC(SEL_IO_WRITE,FXTerminal::ID_WRITE,FXTerminal::onWrite),
  FXMAPFUNC(SEL_TIMEOUT,FXTerminal::ID_BLINK,FXTerminal::onBlink),
  FXMAPFUNC(SEL_COMMAND,FXScrollArea::ID_VSCROLLED,FXTerminal::onVScrollerChanged),
  FXMAPFUNC(SEL_CHANGED,FXScrollArea::ID_VSCROLLED,FXTerminal::onVScrollerDragged),
  };


FXIMPLEMENT(FXTerminal,FXScrollArea,FXTerminalMap,ARRAYNUMBER(FXTerminalMap))


/*******************************************************************************/

// Return the total number of rows, including scrollback
static FXint totalRows(FXTerminalPrivate *p){
  return p->screen.getScrollbackCount()+p->screen.getRows();
  }


// Return one row
static const FXTerminalRow& rowAt(FXTerminalPrivate *p,FXint row){
  if(row<p->screen.getScrollbackCount()) return p->screen.getScrollbackRow(row);
  return p->screen.getRow(row-p->screen.getScrollbackCount());
  }


// Return one cell text
static FXString cellTextAt(FXTerminalPrivate *p,FXint row,FXint col){
  if(row<p->screen.getScrollbackCount()) return p->screen.getScrollbackCellText(row,col);
  return p->screen.getCellText(row-p->screen.getScrollbackCount(),col);
  }


// Return the text of one absolute row
static FXString rowTextAt(FXTerminalPrivate *p,FXint row,FXbool trimmed){
  if(row<p->screen.getScrollbackCount()) return p->screen.getScrollbackText(row,trimmed);
  return p->screen.getRowText(row-p->screen.getScrollbackCount(),trimmed);
  }


// Construct a scheme with the built-in terminal colours and ANSI palette
FXTerminalColorScheme::FXTerminalColorScheme(){
  foreground=FXRGB(204,204,204);
  background=FXRGB(12,12,12);
  cursor=FXRGB(255,255,255);
  selectionBackground=FXRGB(38,79,120);
  selectionText=FXRGB(255,255,255);
  FXColor basic[16]={
    FXRGB(12,12,12),FXRGB(197,15,31),FXRGB(19,161,14),FXRGB(193,156,0),
    FXRGB(59,120,255),FXRGB(184,79,201),FXRGB(58,150,221),FXRGB(204,204,204),
    FXRGB(118,118,118),FXRGB(231,72,86),FXRGB(22,198,12),FXRGB(249,241,165),
    FXRGB(122,166,255),FXRGB(214,112,214),FXRGB(97,214,214),FXRGB(242,242,242)
    };
  for(FXint i=0; i<16; i++) palette[i]=basic[i];
  }


// Pick a readable foreground on a colored background: a background set by an
// application can have nearly the brightness of its foreground (for example
// blue on green in dircolors), so fall back to black or white
static FXColor readableColor(FXColor fg,FXColor bg){
  FXint fgb=(FXREDVAL(fg)*299+FXGREENVAL(fg)*587+FXBLUEVAL(fg)*114)/1000;
  FXint bgb=(FXREDVAL(bg)*299+FXGREENVAL(bg)*587+FXBLUEVAL(bg)*114)/1000;
  if(FXABS(fgb-bgb)>=120) return fg;
  return bgb>128 ? FXRGB(0,0,0) : FXRGB(255,255,255);
  }


// Resolve a terminal color
static FXColor resolveColor(FXTerminalPrivate *p,FXuint color,FXColor def){
  if(color==TERMCOLOR_DEFAULT_FG || color==TERMCOLOR_DEFAULT_BG) return def;
  if(color&TERMCOLOR_RGB) return FXRGB((color>>16)&0xFF,(color>>8)&0xFF,color&0xFF);
  return p->screen.getPaletteColor((FXint)(color&0xFF));
  }


// Normalize a selection
static void normalizeSelection(FXTerminalPrivate *p,FXint& r1,FXint& c1,FXint& r2,FXint& c2){
  if(p->selstartrow<0 || p->selendrow<0){
    r1=c1=r2=c2=-1;
    return;
    }
  r1=p->selstartrow;
  c1=p->selstartcol;
  r2=p->selendrow;
  c2=p->selendcol;
  if(r1>r2 || (r1==r2 && c1>c2)){
    FXint t;
    t=r1; r1=r2; r2=t;
    t=c1; c1=c2; c2=t;
    }
  }


// Test whether a cell is selected
static FXbool isSelected(FXTerminalPrivate *p,FXint row,FXint col){
  FXint r1,c1,r2,c2;
  normalizeSelection(p,r1,c1,r2,c2);
  if(r1<0 || row<r1 || row>r2) return false;
  if(r1==r2) return c1<=col && col<=c2;
  if(row==r1) return c1<=col;
  if(row==r2) return col<=c2;
  return true;
  }


// Select one cell or extend the selection
static void setSelection(FXTerminalPrivate *p,FXint row,FXint col,FXbool extend){
  FXint total=totalRows(p);
  if(total<=0) return;
  row=FXCLAMP(0,row,total-1);
  col=FXCLAMP(0,col,FXMAX(0,p->screen.getColumns()-1));
  if(!extend || p->selstartrow<0){
    p->selstartrow=row;
    p->selstartcol=col;
    }
  p->selendrow=row;
  p->selendcol=col;
  p->anchorrow=row;
  p->anchorcol=col;
  }


// Select a whole line
static void setLineSelection(FXTerminalPrivate *p,FXint row){
  FXint total=totalRows(p);
  if(total<=0) return;
  row=FXCLAMP(0,row,total-1);
  p->selstartrow=row;
  p->selstartcol=0;
  p->selendrow=row;
  p->selendcol=FXMAX(0,p->screen.getColumns()-1);
  p->anchorrow=row;
  p->anchorcol=0;
  }


// Select a word around a cell
static void setWordSelection(FXTerminalPrivate *p,FXint row,FXint col){
  FXString text=rowTextAt(p,row,false);
  FXint start=col;
  FXint end=col;
  FXbool word=false;
  while(start>0){
    FXString c=cellTextAt(p,row,start-1);
    if(c.empty() || c[0]==' ' || c[0]=='\t') break;
    word=true;
    start--;
    }
  while(end<p->screen.getColumns()){
    FXString c=cellTextAt(p,row,end);
    if(c.empty() || c[0]==' ' || c[0]=='\t') break;
    word=true;
    end++;
    }
  if(!word){ start=col; end=FXMIN(col+1,p->screen.getColumns()); }
  p->selstartrow=row;
  p->selstartcol=start;
  p->selendrow=row;
  p->selendcol=FXMAX(start,end-1);
  p->anchorrow=row;
  p->anchorcol=start;
  }


// Make the active selection available as the primary selection, so a middle
// click can paste it
static void claimPrimarySelection(FXTerminal *term,FXTerminalPrivate *p){
  FXDragType types[4]={FXWindow::stringType,FXWindow::textType,FXWindow::utf8Type,FXWindow::utf16Type};
  if(p->selstartrow>=0 && p->selendrow>=0){
    if(term->getApp()->getSelectionWindow()!=term) term->acquireSelection(types,ARRAYNUMBER(types));
    }
  else if(term->getApp()->getSelectionWindow()==term){
    term->releaseSelection();
    }
  }


// Map an absolute row through one scroll operation; -1 when its content left
static FXint mapScrolledRow(const FXTerminalScrollOp& op,FXint row){
  if(row<op.trimmed) return -1;
  row-=op.trimmed;
  if(op.retained) return row;
  if(row<op.first || row>op.last) return row;
  if(op.up){
    if(row<op.first+op.count) return -1;
    return row-op.count;
    }
  if(row>op.last-op.count) return -1;
  return row+op.count;
  }


// Keep the selection attached to its text while the screen scrolls
static void applyScrollOps(FXTerminalPrivate *p){
  std::vector<FXTerminalScrollOp> ops;
  p->screen.takeScrollOps(ops);
  if(ops.empty() || p->selstartrow<0 || p->selendrow<0) return;
  for(size_t i=0; i<ops.size(); i++){
    const FXTerminalScrollOp& op=ops[i];
    FXint r1=p->selstartrow;
    FXint c1=p->selstartcol;
    FXint r2=p->selendrow;
    FXint c2=p->selendcol;
    FXint nr1;
    FXint nr2;
    if(r1>r2){
      FXint tr=r1; r1=r2; r2=tr;
      FXint tc=c1; c1=c2; c2=tc;
      }
    nr1=mapScrolledRow(op,r1);
    nr2=mapScrolledRow(op,r2);
    if(nr1<0 && nr2<0){
      p->selstartrow=p->selstartcol=p->selendrow=p->selendcol=-1;
      p->anchorrow=p->anchorcol=-1;
      return;
      }
    if(nr1<0){
      if(op.retained){
        nr1=0;
        c1=0;
        }
      else if(op.up){
        nr1=op.first;
        c1=0;
        }
      else{
        p->selstartrow=p->selstartcol=p->selendrow=p->selendcol=-1;
        p->anchorrow=p->anchorcol=-1;
        return;
        }
      }
    if(nr2<0){
      if(!op.retained && !op.up){
        nr2=op.last;
        c2=FXMAX(0,p->screen.getColumns()-1);
        }
      else{
        p->selstartrow=p->selstartcol=p->selendrow=p->selendcol=-1;
        p->anchorrow=p->anchorcol=-1;
        return;
        }
      }
    p->selstartrow=nr1;
    p->selstartcol=c1;
    p->selendrow=nr2;
    p->selendcol=c2;
    }
  }


// Map a content row to the first visible row
static FXint firstVisibleRow(FXTerminal *term,FXTerminalPrivate *p){
  FXint first=(-term->getContentY())/FXMAX(1,p->cellh);
  return FXMAX(0,first);
  }


// Map window coordinates to an absolute row and column
static void cellAtPoint(FXTerminal *term,FXTerminalPrivate *p,FXint x,FXint y,FXint& row,FXint& col){
  FXint first=firstVisibleRow(term,p);
  FXint total=totalRows(p);
  row=first+(y-p->margintop)/FXMAX(1,p->cellh);
  col=(x-p->marginleft)/FXMAX(1,p->cellw);
  row=FXCLAMP(0,row,FXMAX(0,total-1));
  col=FXCLAMP(0,col,FXMAX(0,p->screen.getColumns()-1));
  }


// Send one mouse report
static void sendMouseReport(FXTerminalPrivate *p,FXTerminal *term,FXint button,FXint row,FXint col,FXbool release){
  FXString report;
  FXint history=p->screen.getScrollbackCount();
  FXint screenrow=row-history;
  FXint screencol=col;
  if(screenrow<0 || screenrow>=p->screen.getRows()) return;
  if(release && !p->screen.getPrivateMode(1006)) button=3;
  if(p->screen.getPrivateMode(1006)){
    report.format("\x1b[<%d;%d;%d%c",button,screencol+1,screenrow+1,release?'m':'M');
    }
  else{
    report.format("\x1b[M%c%c%c",32+button,32+screencol+1,32+screenrow+1);
    }
  term->send(report);
  }


// Return the modifier parameter for a key sequence
static FXint keyModifier(FXuint state){
  return 1+((state&SHIFTMASK)?1:0)+((state&ALTMASK)?2:0)+((state&CONTROLMASK)?4:0);
  }


// Send a cursor/function key sequence
static FXbool sendKeySequence(FXTerminalPrivate *p,FXTerminal *term,FXEvent *event){
  FXString sequence;
  FXint modifier=keyModifier(event->state);
  FXint code=event->code;
  FXbool appcursor=p->screen.getPrivateMode(1);
  switch(code){
    case KEY_Up:
    case KEY_KP_Up:
      if(modifier==1) sequence=appcursor ? "\x1bOA" : "\x1b[A";
      else sequence.format("\x1b[1;%dA",modifier);
      break;
    case KEY_Down:
    case KEY_KP_Down:
      if(modifier==1) sequence=appcursor ? "\x1bOB" : "\x1b[B";
      else sequence.format("\x1b[1;%dB",modifier);
      break;
    case KEY_Right:
    case KEY_KP_Right:
      if(modifier==1) sequence=appcursor ? "\x1bOC" : "\x1b[C";
      else sequence.format("\x1b[1;%dC",modifier);
      break;
    case KEY_Left:
    case KEY_KP_Left:
      if(modifier==1) sequence=appcursor ? "\x1bOD" : "\x1b[D";
      else sequence.format("\x1b[1;%dD",modifier);
      break;
    case KEY_Home:
    case KEY_KP_Home:
      if(modifier==1) sequence=appcursor ? "\x1bOH" : "\x1b[H";
      else sequence.format("\x1b[1;%dH",modifier);
      break;
    case KEY_End:
    case KEY_KP_End:
      if(modifier==1) sequence=appcursor ? "\x1bOF" : "\x1b[F";
      else sequence.format("\x1b[1;%dF",modifier);
      break;
    case KEY_Insert:
    case KEY_KP_Insert:
      if(modifier==1) sequence="\x1b[2~";
      else sequence.format("\x1b[2;%d~",modifier);
      break;
    case KEY_Delete:
    case KEY_KP_Delete:
      if(modifier==1) sequence="\x1b[3~";
      else sequence.format("\x1b[3;%d~",modifier);
      break;
    case KEY_Page_Up:
    case KEY_KP_Page_Up:
      if(modifier==1) sequence="\x1b[5~";
      else sequence.format("\x1b[5;%d~",modifier);
      break;
    case KEY_Page_Down:
    case KEY_KP_Page_Down:
      if(modifier==1) sequence="\x1b[6~";
      else sequence.format("\x1b[6;%d~",modifier);
      break;
    case KEY_F1:
    case KEY_F2:
    case KEY_F3:
    case KEY_F4:
      if(modifier==1) sequence.format("\x1bO%c",'P'+(code-KEY_F1));
      else sequence.format("\x1b[1;%d%c",modifier,'P'+(code-KEY_F1));
      break;
    case KEY_F5:
    case KEY_F6:
    case KEY_F7:
    case KEY_F8:
    case KEY_F9:
    case KEY_F10:
    case KEY_F11:
    case KEY_F12:
      {
        static const FXint codevalue[8]={15,17,18,19,20,21,23,24};
        FXint value=codevalue[code-KEY_F5];
        if(modifier==1) sequence.format("\x1b[%d~",value);
        else sequence.format("\x1b[%d;%d~",value,modifier);
      }
      break;
    default:
      return false;
    }
  return term->send(sequence);
  }


// Update the terminal content metrics
static void updateMetrics(FXTerminalPrivate *p){
  FXchar digit;
  FXint advance;
  if(!p->font) return;

  // A cell holds the widest glyph of the grid; a fixed pitch face makes every
  // advance equal, so a run of cells cannot drift away from the column grid
  advance=FXMAX(1,p->font->getTextWidth("M",1));
  advance=FXMAX(advance,p->font->getTextWidth("W",1));
  for(digit='0'; digit<='9'; digit++) advance=FXMAX(advance,p->font->getTextWidth(&digit,1));
  p->cellw=advance;

  // No extra leading: the cell is the ascent plus the descent, so rows pack
  // the way the terminal targets do
  p->ascent=FXMAX(0,p->font->getFontAscent());
  p->cellh=FXMAX(1,p->ascent+FXMAX(0,p->font->getFontDescent()));

  // A run of equal attribute cells is drawn with one text call, which is only
  // exact when ten glyphs advance ten cells
  p->fixedpitch=p->font->isFontMono() && p->font->getTextWidth("MMMMMMMMMM",10)==10*p->cellw;

  // Which glyphs advance one cell depends on the face and the size
  p->oddadvance.clear();
  }


// Padding used when the constructor did not ask for explicit margins; the
// metric follows the scale of the monitor this view's window is on
static FXint defaultPadding(FXWindow* window){
  return FXMAX(6,window->metric(METRIC_PADDING));
  }


// Supported transparency modes of the platform under this view
static FXuint supportedTransparencyModes(FXTerminal *term){
  FXuint mask=1u<<TRANSPARENCY_OFF;
  FXWindow *shell=term->getShell();
  if(shell && shell->isOpacitySupported()) mask|=1u<<TRANSPARENCY_WINDOW;
  if(fxplatformSupportsBackgroundAlpha()) mask|=1u<<TRANSPARENCY_BACKGROUND;
  return mask;
  }


// Downgrade a requested mode to the next mode the platform supports
static FXint effectiveTransparencyMode(FXTerminal *term,FXint requested){
  FXuint mask=supportedTransparencyModes(term);
  FXint mode=FXCLAMP(TRANSPARENCY_OFF,requested,TRANSPARENCY_BACKGROUND);
  if(mode==TRANSPARENCY_BACKGROUND && !(mask&(1u<<TRANSPARENCY_BACKGROUND))) mode=TRANSPARENCY_WINDOW;
  if(mode==TRANSPARENCY_WINDOW && !(mask&(1u<<TRANSPARENCY_WINDOW))) mode=TRANSPARENCY_OFF;
  return mode;
  }


// Apply the current transparency settings to the view and its shell
static void applyTerminalTransparency(FXTerminal *term,FXTerminalPrivate *p){
  FXint mode=effectiveTransparencyMode(term,p->requestedtransparency);
  FXbool changed=(mode!=p->transparency);
  FXWindow *shell;
  FXint want;
  p->transparency=mode;
  fxplatformSetWindowBackgroundAlpha(term,mode==TRANSPARENCY_BACKGROUND);
  if((shell=term->getShell())!=nullptr){
    want=(mode==TRANSPARENCY_WINDOW) ? p->backgroundopacity : 100;
    if(shell->isOpacitySupported()){
      if(shell->getOpacity()!=want) shell->setOpacity(want);
      }
    }
  if(changed && p->notify) p->notify->tryHandle(term,FXSEL(SEL_COMMAND,FXTerminal::ID_TRANSPARENCY),nullptr);
  term->update();
  }


// Well-known terminal faces across Linux, Windows and macOS, alphabetically
// sorted. Only the ones that are installed and really resolve to that family
// are listed by the chooser.
static const FXchar* const terminalfaces[]={
  "Adwaita Mono","Andale Mono","Anonymous Pro","Bitstream Vera Sans Mono",
  "Cascadia Code","Cascadia Mono","Consolas","Courier New","Cousine",
  "DejaVu Sans Mono","Droid Sans Mono","Fira Code","Fira Mono","Hack",
  "IBM Plex Mono","Inconsolata","JetBrains Mono","Liberation Mono",
  "Lucida Console","Menlo","Meslo LG L","Meslo LG M","Meslo LG S","Monaco",
  "Noto Sans Mono","PT Mono","Roboto Mono","SF Mono","Share Tech Mono","Source Code Pro",
  "Terminus","Ubuntu Mono","Victor Mono"
  };


// Return the installed subset of the well-known terminal faces
static const std::vector<FXString>& installedTerminalFonts(){
  static FXApp* cachedapp=nullptr;
  static std::vector<FXString> cached;
  FXApp *app=FXApp::instance();
  FXFont *font;
  FXFontDesc desc;
  FXFontDesc actual;
  FXString matched;
  if(cachedapp!=app){
    cached.clear();
    cachedapp=app;
    if(app && app->isInitialized() && app->getNormalFont()){
      desc=app->getNormalFont()->getFontDesc();
      for(FXuint i=0; i<ARRAYNUMBER(terminalfaces); i++){
        fxstrlcpy(desc.face,terminalfaces[i],sizeof(desc.face));
        font=new FXFont(app,desc);
        font->create();
        actual=font->getActualFontDesc();
        matched=FXString(actual.face).before('[').trimEnd();
        if(font->isFontMono() && FXString::comparecase(matched.text(),terminalfaces[i])==0){
          cached.push_back(terminalfaces[i]);
          }
        font->destroy();
        delete font;
        }
      std::sort(cached.begin(),cached.end(),[](const FXString& a,const FXString& b){
        return FXString::comparecase(a.text(),b.text())<0;
        });
      }
    }
  return cached;
  }


// Create a font for the terminal face, keeping the size and metrics of the
// theme fixed pitch role, grown or shrunk by zoom steps of ten percent; an
// empty face keeps the theme face.  Return null when a named face is not that
// installed face.
static FXFont* createTerminalFont(FXApp* app,const FXString& face,FXint dpivalue,FXint zoom=0){
  FXFont *base;
  FXFont *font;
  FXFontDesc desc;
  FXFontDesc actual;
  FXString wanted;
  FXString matched;
  if(!app || !app->isInitialized()) return nullptr;
  base=app->getRoleFont(FONT_MONO,dpivalue);
  desc=base->getFontDesc();
  if(desc.size) desc.size=(FXushort)FXCLAMP(40,desc.size+zoom*FXMAX(5,desc.size/10),720);
  wanted=face.before('[').trimEnd();
  if(!wanted.empty()) fxstrlcpy(desc.face,wanted.text(),sizeof(desc.face));
  font=new FXFont(app,desc);
  font->setResolution(base->getResolution());
  font->create();
  if(wanted.empty()) return font;
  actual=font->getActualFontDesc();
  matched=FXString(actual.face).before('[').trimEnd();
  if(font->isFontMono() && FXString::comparecase(matched.text(),wanted.text())==0) return font;
  font->destroy();
  delete font;
  return nullptr;
  }


// Take the font of the view from the chosen face and zoom, for the DPI of the
// monitor the view is on; a face that is not installed is dropped
static void rebuildTerminalFont(FXTerminal* term,FXTerminalPrivate* p){
  FXApp *app=term->getApp();
  FXFont *font=nullptr;
  if(!p->fontface.empty()){
    font=createTerminalFont(app,p->fontface,term->getWindowDPI(),p->fontzoom);
    if(!font) p->fontface=FXString::null;
    }
  if(!font && p->fontzoom!=0) font=createTerminalFont(app,FXString::null,term->getWindowDPI(),p->fontzoom);
  p->font=font ? font : app->getRoleFont(FONT_MONO,term->getWindowDPI());
  if(p->customfont){
    p->customfont->destroy();
    delete p->customfont;
    }
  p->customfont=font;
  }


// Return the text of a selected cell range
static FXString selectedText(FXTerminalPrivate *p){
  FXint r1,c1,r2,c2;
  FXString text;
  normalizeSelection(p,r1,c1,r2,c2);
  if(r1<0) return text;
  for(FXint row=r1; row<=r2; row++){
    FXint start=(row==r1)?c1:0;
    FXint end=(row==r2)?c2:p->screen.getColumns()-1;
    for(FXint col=start; col<=end; col++){
      FXString piece=cellTextAt(p,row,col);
      if(!piece.empty()) text+=piece;
      else if(col<p->screen.getColumns()) text+=' ';
      }
    if(row<r2) text+='\n';
    }
  return text;
  }


// Fingerprint the selected rows from their content revisions.  A redraw by a
// full-screen application changes the revision of every row it writes, while
// the terminal's own scrollback keeps the revision of a row as it moves.
static FXulong selectionFingerprint(FXTerminalPrivate *p){
  FXint r1,c1,r2,c2;
  FXulong h=1469598103934665603ULL;
  normalizeSelection(p,r1,c1,r2,c2);
  if(r1<0) return 0;
  for(FXint row=r1; row<=r2; row++){
    FXulong value=rowAt(p,row).revision;
    for(FXint i=0; i<8; i++){
      h^=(value&0xFF);
      h*=1099511628211ULL;
      value>>=8;
      }
    }
  return h;
  }


// Drop a selection whose selected cells changed underneath it, as happens when
// a full-screen application redraws or scrolls its own screen
static void verifySelectionUnchanged(FXTerminal *term,FXTerminalPrivate *p,FXbool hadselection,FXulong before){
  if(!hadselection) return;
  if(p->selstartrow>=0 && p->selendrow>=0 && selectionFingerprint(p)==before) return;
  p->selstartrow=p->selstartcol=p->selendrow=p->selendcol=-1;
  p->anchorrow=p->anchorcol=-1;
  if(term){
    claimPrimarySelection(term,p);
    term->update();
    }
  }


// Find the cell column for a byte offset in a row
static FXint columnForByte(FXTerminalPrivate *p,FXint row,FXint offset){
  FXint bytes=0;
  FXString part;
  for(FXint col=0; col<p->screen.getColumns(); col++){
    part=cellTextAt(p,row,col);
    if(part.empty()) part.assign(" ",1);
    if(bytes+part.length()>offset) return col;
    bytes+=part.length();
    }
  return FXMAX(0,p->screen.getColumns()-1);
  }


// One detected URL on an absolute row, in inclusive cell columns
struct FXTerminalLink {
  FXint    row;
  FXint    startcol;
  FXint    endcol;
  FXString url;
  };


// Characters that may appear inside a URL in terminal text
static FXbool isUrlChar(FXchar ch){
  unsigned char c=(unsigned char)ch;
  if((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9')) return true;
  return c && strchr("-._~:/?#[]@!$&*+,;=%",c)!=nullptr;
  }


static FXbool hasPrefixAt(const FXString& line,FXint pos,const FXchar* prefix){
  FXint len=(FXint)strlen(prefix);
  if(pos<0 || pos+len>(FXint)line.length()) return false;
  return FXString::comparecase(line.mid(pos,len),prefix)==0;
  }


// Find the URLs on the logical line containing the given absolute row; append
// one link per row the URL covers so wrapped links stay clickable
static void findLinksForRow(FXTerminalPrivate *p,FXint row,std::vector<FXTerminalLink>& links){
  static const FXchar* schemes[]={"https://","http://","ftps://","ftp://","file://","ssh://","git://","mailto:","www."};
  std::vector<FXint> byteRow;
  std::vector<FXint> byteCol;
  FXString line;
  FXint total;
  FXint first;
  FXint last;
  links.clear();
  if(!p) return;
  total=totalRows(p);
  if(row<0 || row>=total) return;
  first=row;
  while(first>0 && rowAt(p,first-1).wrapped) first--;
  last=first;
  while(last+1<total && rowAt(p,last).wrapped) last++;
  if(last-first>256) last=first+256;
  for(FXint r=first; r<=last; r++){
    const FXTerminalRow& termrow=rowAt(p,r);
    for(FXint c=0; c<p->screen.getColumns(); c++){
      FXString piece;
      if(c<(FXint)termrow.cells.size() && termrow.cells[c].width==0) continue;
      piece=cellTextAt(p,r,c);
      if(piece.empty()) piece.assign(" ",1);
      for(FXint k=0; k<(FXint)piece.length(); k++){
        byteRow.push_back(r);
        byteCol.push_back(c);
        }
      line+=piece;
      }
    }
  for(FXint pos=0; pos<(FXint)line.length(); ){
    FXint scheme=0;
    FXint end;
    FXint start=pos;
    FXbool ok=false;
    if(pos>0 && (isUrlChar(line[pos-1]) || line[pos-1]=='@')){
      pos++;
      continue;
      }
    for(FXuint i=0; i<ARRAYNUMBER(schemes); i++){
      if(hasPrefixAt(line,pos,schemes[i])){
        scheme=(FXint)strlen(schemes[i]);
        break;
        }
      }
    if(scheme==0){
      pos++;
      continue;
      }
    end=pos+scheme;
    while(end<(FXint)line.length() && isUrlChar(line[end])) end++;
    while(end>start && (line[end-1]=='.' || line[end-1]==',' || line[end-1]==';' ||
                        line[end-1]==':' || line[end-1]=='!' || line[end-1]=='?')) end--;
    if(end<=pos+scheme) ok=false;
    else if(hasPrefixAt(line,pos,"www.")) ok=(end-pos)>4;
    else if(hasPrefixAt(line,pos,"mailto:")) ok=line.mid(pos+scheme,end-pos-scheme).find('@')>=0;
    else ok=true;
    if(ok && !byteRow.empty()){
      FXint r1=byteRow[pos];
      FXint c1=byteCol[pos];
      FXint r2=byteRow[end-1];
      FXint c2=byteCol[end-1];
      FXString url=line.mid(pos,end-pos);
      if(hasPrefixAt(line,pos,"www.")) url="https://"+url;
      if(row>=r1 && row<=r2){
        FXTerminalLink link;
        link.row=row;
        link.startcol=(row==r1) ? c1 : 0;
        link.endcol=(row==r2) ? c2 : FXMAX(0,p->screen.getColumns()-1);
        link.url=url;
        links.push_back(link);
        }
      pos=end;
      }
    else{
      pos++;
      }
    }
  }


static FXbool urlAtCell(FXTerminalPrivate *p,FXint row,FXint col,FXString& url){
  std::vector<FXTerminalLink> links;
  findLinksForRow(p,row,links);
  for(size_t i=0; i<links.size(); i++){
    if(links[i].row==row && links[i].startcol<=col && col<=links[i].endcol){
      url=links[i].url;
      return true;
      }
    }
  return false;
  }


/*******************************************************************************/

// Construct
FXTerminal::FXTerminal():FXScrollArea(),priv(nullptr){
  }


// Construct and initialize
FXTerminal::FXTerminal(FXComposite *p,FXObject* tgt,FXSelector sel,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FXScrollArea(p,opts|HSCROLLER_NEVER,x,y,w,h){
  priv=new FXTerminalPrivate();

  // Explicit margins replace the theme padding; otherwise every side gets the
  // theme padding, which already carries the display scale
  if(pl || pr || pt || pb){
    priv->marginleft=pl;
    priv->marginright=pr;
    priv->margintop=pt;
    priv->marginbottom=pb;
    }
  else{
    priv->padding=defaultPadding(this);
    priv->marginleft=priv->marginright=priv->margintop=priv->marginbottom=priv->padding;
    }
  priv->screen.setScrollTracking(true);
  priv->font=getApp()->getRoleFont(FONT_MONO);
  priv->term="xterm-256color";
  updateMetrics(priv);
  priv->notify=tgt;
  priv->notifyselector=sel;
  target=nullptr;
  message=0;
  flags|=FLAG_ENABLED;
  defaultCursor=getApp()->getDefaultCursor(DEF_TEXT_CURSOR);
  dragCursor=getApp()->getDefaultCursor(DEF_TEXT_CURSOR);
  priv->contentwidth=priv->marginleft+priv->marginright+80*priv->cellw;
  priv->contentheight=priv->margintop+priv->marginbottom+24*priv->cellh;
  }


// Destructor
FXTerminal::~FXTerminal(){
  if(priv){
    removeWatches();
    priv->screen.setHistorySink(nullptr);
    if(priv->logsink){
      delete priv->logsink;
      priv->logsink=nullptr;
      }
    priv->sessionlog=nullptr;
    getApp()->removeTimeout(this,ID_BLINK);
    fxplatformSetWindowBackgroundAlpha(this,false);
    priv->pty.close();
    if(priv->customfont){
      priv->customfont->destroy();
      delete priv->customfont;
      priv->customfont=nullptr;
      }
    delete priv->backbuffer;
    delete priv;
    priv=nullptr;
    }
  }


// Create native resources
void FXTerminal::create(){
  FXScrollArea::create();
  if(priv && priv->font) priv->font->create();

  // The metrics taken in the constructor came from a font that was not
  // realized yet; take them again from the real face
  if(priv) updateMetrics(priv);
  createComposeContext();
  if(getComposeContext() && priv && priv->font) getComposeContext()->setFont(priv->font);
  if(priv) applyTerminalTransparency(this,priv);
  recalc();
  }


// Detach native resources
void FXTerminal::detach(){
  getApp()->removeTimeout(this,ID_BLINK);
  destroyComposeContext();
  if(priv && priv->font) priv->font->detach();
  if(priv && priv->backbuffer) priv->backbuffer->detach();
  FXScrollArea::detach();
  }


// Can focus
FXbool FXTerminal::canFocus() const {
  return true;
  }


// Default width
FXint FXTerminal::getDefaultWidth(){
  if(priv) return priv->marginleft+priv->marginright+80*FXMAX(1,priv->cellw);
  return FXScrollArea::getDefaultWidth();
  }


// Default height
FXint FXTerminal::getDefaultHeight(){
  if(priv) return priv->margintop+priv->marginbottom+24*FXMAX(1,priv->cellh);
  return FXScrollArea::getDefaultHeight();
  }


// Content width
FXint FXTerminal::getContentWidth(){
  return priv ? priv->contentwidth : FXScrollArea::getContentWidth();
  }


// Content height
FXint FXTerminal::getContentHeight(){
  return priv ? priv->contentheight : FXScrollArea::getContentHeight();
  }


// Move the viewport
void FXTerminal::moveContents(FXint x,FXint y){
  if(!priv){ FXScrollArea::moveContents(x,y); return; }
  pos_x=x;
  pos_y=y;
  priv->follow=(y<=-FXMAX(0,priv->contentheight-getVisibleHeight()));
  update();
  }


// Update the content size after rows arrived and keep the view at the end
// while output is followed.  The grid cannot wait for layout() here: on
// Wayland a window is laid out on a configure event only, so a child that
// prints more rows than the grid holds would leave contentheight and the view
// position at the size of the last configure, and the view would stop at the
// row where that happened
void FXTerminal::updateContentSize(){
  FXbool follow;
  FXint newheight;
  if(!priv) return;
  newheight=priv->screen.getScrollbackCount()*priv->cellh+FXMAX(getVisibleHeight(),priv->screen.getRows()*priv->cellh);
  if(newheight==priv->contentheight) return;
  follow=priv->follow;
  priv->contentheight=newheight;
  // placeScrollBars() takes the size of the viewport, which is the widget size:
  // the content height is not that.  The first version named its local
  // `height`, which hid the member, and so passed the content height as the
  // viewport: the scroll bar was hidden, the page was the whole content, and a
  // view that was scrolled up jumped to the top whenever a row arrived
  placeScrollBars(width,height);
  if(follow) moveContents(pos_x,-FXMAX(0,newheight-getVisibleHeight()));
  }


// Layout the widget
void FXTerminal::layout(){
  FXbool follow;
  FXint pass;
  FXint columns;
  FXint rows;
  FXint vw;
  FXint vh;
  FXint nvw;
  FXint nvh;
  if(!priv){ FXScrollArea::layout(); return; }
  // placeScrollBars() moves the contents while it re-ranges the scroll bars and
  // that intermediate move can clear follow; the intent is what counts here
  follow=priv->follow;
  updateMetrics(priv);

  // Start from the area the view has now, scroll bar included: the grid is
  // sized for the viewport that is left, and the screen is resized (and the
  // child told, which sends SIGWINCH) only when that size has settled.  The
  // first version started from the whole widget width every time, so a view
  // with a scroll bar resized the screen wide, then narrow again on every
  // layout; each pass reflowed the screen and moved the cursor
  vw=FXMAX(1,getVisibleWidth()-priv->marginleft-priv->marginright);
  vh=FXMAX(1,getVisibleHeight()-priv->margintop-priv->marginbottom);
  for(pass=0; pass<4; pass++){
    columns=FXMAX(1,vw/FXMAX(1,priv->cellw));
    rows=FXMAX(1,vh/FXMAX(1,priv->cellh));
    if(columns!=priv->screen.getColumns() || rows!=priv->screen.getRows()){
      priv->screen.resize(columns,rows);
      if(priv->pty.isRunning()) priv->pty.resize(columns,rows);
      }
    priv->contentwidth=priv->marginleft+priv->marginright+columns*priv->cellw;
    priv->contentheight=priv->screen.getScrollbackCount()*priv->cellh+FXMAX(getVisibleHeight(),rows*priv->cellh);
    placeScrollBars(width,height);
    nvw=FXMAX(1,getVisibleWidth()-priv->marginleft-priv->marginright);
    nvh=FXMAX(1,getVisibleHeight()-priv->margintop-priv->marginbottom);
    if(nvw==vw && nvh==vh) break;
    vw=nvw;
    vh=nvh;
    }
  if(follow) moveContents(0,-FXMAX(0,priv->contentheight-getVisibleHeight()));
  // The grid snaps to whole rows, so a line is exactly one row and a wheel
  // notch moves exactly one line; a fraction of a row per step made some notches
  // skip a row and others do nothing
  vertical->setLine(FXMAX(1,priv->cellh));
  vertical->setWheelLines(1);
  }


// Change the object that receives the notifications of this view
void FXTerminal::setNotifyTarget(FXObject* tgt){
  if(priv) priv->notify=tgt;
  }


// Return the object that receives the notifications of this view
FXObject* FXTerminal::getNotifyTarget() const {
  return priv ? priv->notify : nullptr;
  }


// Start a shell on a new PTY
FXbool FXTerminal::start(const FXTerminalLaunch& launch){
  FXString error;
  return start(launch,error);
  }


// Start a shell and report an error
FXbool FXTerminal::start(const FXTerminalLaunch& launch,FXString& error){
  FXTerminalLaunch copy=launch;
  FXInputHandle handle;
  if(!priv){
    error="terminal is not initialized";
    return false;
    }
  removeWatches();
  priv->pty.close();
  priv->kind=launch.kind;
  priv->term=launch.term;
  if(priv->term.empty()) priv->term=(launch.kind==TERMINAL_VT100) ? "vt100" : "xterm-256color";
  priv->screen.reset(launch.kind);
  if(!priv->custompalette.empty()){
    for(FXint i=0; i<(FXint)priv->custompalette.size(); i++) priv->screen.setPaletteColor(i,priv->custompalette[i]);
    }
  priv->parser.reset();
  if(launch.columns>0 || launch.rows>0){
    priv->screen.resize(launch.columns>0 ? launch.columns : priv->screen.getColumns(),launch.rows>0 ? launch.rows : priv->screen.getRows());
    }
  if(copy.columns<=0) copy.columns=priv->screen.getColumns();
  if(copy.rows<=0) copy.rows=priv->screen.getRows();
  if(copy.term.empty()) copy.term=priv->term;
  if(!priv->pty.start(copy,error)) return false;
  handle=priv->pty.getWakeHandle();
  if(!handle || !getApp()->addInput(this,ID_READ,handle,INPUT_READ)){
    error="could not watch the pseudo terminal";
    priv->pty.close();
    return false;
    }
  priv->readwatch=true;
  priv->writewatch=false;
  priv->exitnotified=false;
  priv->follow=true;
  priv->blinkon=true;
  priv->selstartrow=priv->selstartcol=priv->selendrow=priv->selendcol=-1;
  priv->lasttitle=priv->screen.getTitle();
  priv->lastdirectory=priv->screen.getWorkingDirectory();
  priv->lastbell=priv->screen.getBellCount();
  priv->clipboardrequest.clear();
  recalc();
  update();
  return true;
  }


// Stop watching the PTY
void FXTerminal::removeWatches(){
  FXInputHandle handle;
  if(!priv) return;
  handle=priv->pty.getWakeHandle();
  if(priv->readwatch && handle) getApp()->removeInput(handle,INPUT_READ);
  if(priv->writewatch && handle) getApp()->removeInput(handle,INPUT_WRITE);
  priv->readwatch=false;
  priv->writewatch=false;
  }


// Add a write watch when input is backlogged
void FXTerminal::addWriteWatch(){
  FXInputHandle handle;
  if(!priv || priv->writewatch) return;
  handle=priv->pty.getWakeHandle();
  if(handle && getApp()->addInput(this,ID_WRITE,handle,INPUT_WRITE)) priv->writewatch=true;
  }


// Signal the child
void FXTerminal::terminate(FXbool force){
  if(priv) priv->pty.terminate(force);
  }


// Return true while the child runs
FXbool FXTerminal::isRunning(){
  return priv && priv->pty.isRunning();
  }


// Return true when a foreground job other than the shell itself is running
FXbool FXTerminal::hasForegroundJob(){
  return priv && priv->pty.hasForegroundJob();
  }


// Return the child exit code
FXint FXTerminal::getExitCode(){
  return priv ? priv->pty.getExitCode() : -1;
  }


// Return the process id
FXint FXTerminal::getProcessID() const {
  return priv ? priv->pty.getProcessID() : -1;
  }


// Send raw bytes
FXbool FXTerminal::send(const FXString& bytes){
  FXival count;
  if(!priv || bytes.empty()) return false;
  count=priv->pty.write(bytes.text(),bytes.length());
  if(count<0) return false;
  if(priv->pty.hasPendingWrites()) addWriteWatch();
  return true;
  }


// Send text; keys, pasted text and IME text go through the encoding of the
// session, so a single byte session sends one byte per character and reports
// the characters it cannot express
FXbool FXTerminal::sendText(const FXString& text){
  FXbool lossy=false;
  FXString bytes;
  if(!priv) return false;
#if defined(WIN32)
  // ConPTY's input pipe is UTF-8 by construction; raw single-byte text sent to
  // it is decoded as UTF-8 and invalid bytes turn into U+FFFD.
  (void)lossy;
  (void)bytes;
  return send(text);
#else
  bytes=priv->charset.encode(text,lossy);
  if(lossy && priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_CHANGED,ID_ENCODING_LOSS),nullptr);
  return send(bytes);
#endif
  }


// Select the character encoding of this session
FXString FXTerminal::setEncoding(const FXString& name){
  if(!priv) return FXString("UTF-8");
  FXString selected=priv->charset.setName(name);
  // Switching the encoding drops a partial escape or UTF-8 sequence but keeps
  // the screen, so already drawn cells keep their codepoints and the child is
  // not restarted
  priv->parser.setCharset(&priv->charset);
  return selected;
  }


// Return the character encoding of this session
FXString FXTerminal::getEncoding() const {
  return priv ? FXString(priv->charset.getName()) : FXString("UTF-8");
  }


// Number of supported character encodings
FXint FXTerminal::getSupportedEncodingCount(){
  return FXTerminalCharset::count();
  }


// Canonical name of a supported character encoding
FXString FXTerminal::getSupportedEncodingName(FXint index){
  return FXString(FXTerminalCharset::name(index));
  }


// Index of an encoding name or alias
FXint FXTerminal::findEncoding(const FXString& name){
  return FXTerminalCharset::find(name);
  }


// Parse child output
void FXTerminal::feed(const FXString& bytes){
  FXString reply;
  FXbool output=!bytes.empty();
  FXbool hadselection;
  FXulong selectionbefore;
  if(!priv) return;
  hadselection=priv->selstartrow>=0 && priv->selendrow>=0;
  selectionbefore=hadselection ? selectionFingerprint(priv) : 0;
  priv->screen.setClock(FXThread::time());
  priv->parser.feed(bytes);
  while(priv->screen.takeResponse(reply)) send(reply);
  applyScrollOps(priv);
  verifySelectionUnchanged(this,priv,hadselection,selectionbefore);
  updateNotifications();
  if(output && priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_CHANGED,ID_ACTIVITY),nullptr);
  updateContentSize();
  recalc();
  update();
  }


// Return the title
FXString FXTerminal::getTitle() const {
  return priv ? priv->screen.getTitle() : FXString();
  }


// Return the working directory
FXString FXTerminal::getWorkingDirectory() const {
  return priv ? priv->screen.getWorkingDirectory() : FXString();
  }


// Return the live working directory of the child
FXString FXTerminal::getProcessWorkingDirectory() const {
  return priv ? priv->pty.getWorkingDirectory() : FXString();
  }


// Return the command line of the foreground process
FXString FXTerminal::getForegroundCommand() const {
  return priv ? priv->pty.getForegroundCommand() : FXString();
  }


// Attach a session log writer
void FXTerminal::setSessionLog(FXTerminalLogWriter* log){
  if(!priv) return;
  if(priv->sessionlog==log) return;
  if(priv->sessionlog){
    priv->screen.flushHistory();
    priv->screen.setHistorySink(nullptr);
    priv->sessionlog=nullptr;
    }
  if(log){
    if(!priv->logsink) priv->logsink=new TerminalLogSink;
    priv->logsink->screen=&priv->screen;
    priv->logsink->writer=log;
    priv->logsink->reset();
    priv->sessionlog=log;
    priv->screen.setHistorySink(priv->logsink);
    }
  }


// Return the attached session log id
FXString FXTerminal::getSessionLogId() const {
  return priv && priv->sessionlog ? priv->sessionlog->getId() : FXString::null;
  }


// Commit the visible rows and flush the session log
void FXTerminal::flushSessionLog(){
  if(!priv) return;
  priv->screen.flushHistory();
  if(priv->sessionlog) priv->sessionlog->flush();
  }


// Return the TERM value
FXString FXTerminal::getTerm() const {
  return priv ? priv->term : FXString();
  }


// Select the transparency mode
void FXTerminal::setTransparencyMode(FXint mode){
  if(!priv) return;
  mode=FXCLAMP(TRANSPARENCY_OFF,mode,TRANSPARENCY_BACKGROUND);
  if(priv->requestedtransparency!=mode){
    priv->requestedtransparency=mode;
    }
  applyTerminalTransparency(this,priv);
  }


// Return the effective transparency mode
FXint FXTerminal::getTransparencyMode() const {
  return priv ? priv->transparency : TRANSPARENCY_OFF;
  }


// Set the opacity percentage used by window and background modes
void FXTerminal::setBackgroundOpacity(FXint percent){
  if(!priv) return;
  percent=FXCLAMP(0,percent,100);
  if(priv->backgroundopacity!=percent){
    priv->backgroundopacity=percent;
    }
  applyTerminalTransparency(this,priv);
  }


// Return the background opacity percentage
FXint FXTerminal::getBackgroundOpacity() const {
  return priv ? priv->backgroundopacity : 100;
  }


// Return the bit mask of supported transparency modes
FXuint FXTerminal::getSupportedTransparencyModes() const {
  return supportedTransparencyModes(const_cast<FXTerminal*>(this));
  }


// Change one ANSI palette entry
void FXTerminal::setPaletteColor(FXint index,FXColor color){
  if(!priv || index<0 || index>255) return;
  if(priv->custompalette.empty()){
    priv->custompalette.resize(256);
    for(FXint i=0; i<256; i++) priv->custompalette[i]=priv->screen.getPaletteColor(i);
    }
  priv->custompalette[index]=color;
  priv->screen.setPaletteColor(index,color);
  update();
  }


// Return one ANSI palette entry
FXColor FXTerminal::getPaletteColor(FXint index) const {
  if(!priv || index<0 || index>255) return 0;
  return priv->screen.getPaletteColor(index);
  }


// Change the default foreground colour
void FXTerminal::setDefaultForeground(FXColor color){
  if(!priv || priv->defaultfg==color) return;
  priv->defaultfg=color;
  update();
  }


// Return the default foreground colour
FXColor FXTerminal::getDefaultForeground() const {
  return priv ? priv->defaultfg : FXRGB(204,204,204);
  }


// Change the default background colour
void FXTerminal::setDefaultBackground(FXColor color){
  if(!priv || priv->defaultbg==color) return;
  priv->defaultbg=color;
  update();
  }


// Return the default background colour
FXColor FXTerminal::getDefaultBackground() const {
  return priv ? priv->defaultbg : FXRGB(12,12,12);
  }


// Change the cursor colour
void FXTerminal::setCursorColor(FXColor color){
  if(!priv || priv->cursorcolor==color) return;
  priv->cursorcolor=color;
  update();
  }


// Return the cursor colour
FXColor FXTerminal::getCursorColor() const {
  return priv ? priv->cursorcolor : FXRGB(255,255,255);
  }


// Change the selection colours
void FXTerminal::setSelectionColors(FXColor background,FXColor text){
  if(!priv) return;
  priv->customselection=true;
  if(priv->selbackcolor!=background || priv->seltextcolor!=text){
    priv->selbackcolor=background;
    priv->seltextcolor=text;
    update();
    }
  }


// Return the selection background colour
FXColor FXTerminal::getSelectionBackground() const {
  return priv ? priv->selbackcolor : FXRGB(38,79,120);
  }


// Return the selection text colour
FXColor FXTerminal::getSelectionText() const {
  return priv ? priv->seltextcolor : FXRGB(255,255,255);
  }


// Apply a complete colour scheme; reset() keeps the palette
void FXTerminal::applyColorScheme(const FXTerminalColorScheme& scheme){
  if(!priv) return;
  priv->defaultfg=scheme.foreground;
  priv->defaultbg=scheme.background;
  priv->cursorcolor=scheme.cursor;
  priv->selbackcolor=scheme.selectionBackground;
  priv->seltextcolor=scheme.selectionText;
  priv->customselection=true;
  priv->custompalette.resize(256);
  for(FXint i=0; i<256; i++) priv->custompalette[i]=priv->screen.getPaletteColor(i);
  for(FXint i=0; i<16; i++){
    priv->custompalette[i]=scheme.palette[i];
    priv->screen.setPaletteColor(i,scheme.palette[i]);
    }
  update();
  }


// Return the current colours and ANSI palette
FXTerminalColorScheme FXTerminal::getColorScheme() const {
  FXTerminalColorScheme scheme;
  if(priv){
    scheme.foreground=priv->defaultfg;
    scheme.background=priv->defaultbg;
    scheme.cursor=priv->cursorcolor;
    scheme.selectionBackground=priv->selbackcolor;
    scheme.selectionText=priv->seltextcolor;
    for(FXint i=0; i<16; i++) scheme.palette[i]=priv->screen.getPaletteColor(i);
    }
  return scheme;
  }


// Restore the default colours, palette and theme selection colours
void FXTerminal::resetColorScheme(){
  if(!priv) return;
  priv->defaultfg=FXRGB(204,204,204);
  priv->defaultbg=FXRGB(12,12,12);
  priv->cursorcolor=FXRGB(255,255,255);
  priv->customselection=false;
  priv->custompalette.clear();
  priv->screen.resetPalette();
  if(getApp() && getApp()->getTheme()){
    priv->selbackcolor=getApp()->getTheme()->color(ROLE_SELECTION_BG);
    priv->seltextcolor=getApp()->getTheme()->color(ROLE_SELECTION_TEXT);
    }
  else{
    priv->selbackcolor=FXRGB(38,79,120);
    priv->seltextcolor=FXRGB(255,255,255);
    }
  update();
  }


// Return the terminal kind
FXint FXTerminal::getTerminalKind() const {
  return priv ? priv->kind : TERMINAL_XTERM;
  }


// Change the terminal kind without clearing the screen; a partial escape
// sequence parsed under the old kind is dropped
void FXTerminal::setTerminalKind(FXint kind){
  if(!priv) return;
  priv->kind=(kind==TERMINAL_VT100) ? TERMINAL_VT100 : TERMINAL_XTERM;
  priv->screen.setTerminalKind(priv->kind);
  priv->parser.reset();
  update();
  }


// Change the terminal font face; empty restores the theme fixed-pitch font
void FXTerminal::setFontFace(const FXString& face){
  if(!priv) return;
  priv->fontface=face.before('[').trimEnd();
  rebuildTerminalFont(this,priv);
  if(getComposeContext()) getComposeContext()->setFont(priv->font);
  updateMetrics(priv);
  recalc();
  layout();
  update();
  }


// Change the font size by steps of ten percent of the theme size; 0 is the theme size
void FXTerminal::setFontZoom(FXint steps){
  if(!priv) return;
  steps=FXCLAMP(-6,steps,20);
  if(steps==priv->fontzoom) return;
  priv->fontzoom=steps;
  rebuildTerminalFont(this,priv);
  if(getComposeContext()) getComposeContext()->setFont(priv->font);
  updateMetrics(priv);
  recalc();
  layout();
  update();
  if(priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_CHANGED,ID_FONTZOOM),nullptr);
  }


// Return the font size steps
FXint FXTerminal::getFontZoom() const {
  return priv ? priv->fontzoom : 0;
  }


// Return the selected font size in deci-points
FXint FXTerminal::getFontSize() const {
  if(!priv || !priv->font) return 0;
  return priv->font->getFontDesc().size;
  }


// Return the selected font face, or empty for the theme fixed-pitch font
FXString FXTerminal::getFontFace() const {
  return priv ? priv->fontface : FXString::null;
  }


// Return the number of installed well-known terminal fonts
FXint FXTerminal::getTerminalFontCount(){
  return (FXint)installedTerminalFonts().size();
  }


// Return the sorted name of an installed well-known terminal font
FXString FXTerminal::getTerminalFontName(FXint index){
  const std::vector<FXString>& fonts=installedTerminalFonts();
  if(index<0 || index>=(FXint)fonts.size()) return FXString::null;
  return fonts[index];
  }


// Return the index of an installed well-known terminal font, or -1
FXint FXTerminal::findTerminalFont(const FXString& name){
  const std::vector<FXString>& fonts=installedTerminalFonts();
  FXString wanted=name.before('[').trimEnd();
  for(FXint i=0; i<(FXint)fonts.size(); i++){
    if(FXString::comparecase(fonts[i].text(),wanted.text())==0) return i;
    }
  return -1;
  }


// Return columns
FXint FXTerminal::getColumns() const {
  return priv ? priv->screen.getColumns() : 0;
  }


// Return rows
FXint FXTerminal::getRows() const {
  return priv ? priv->screen.getRows() : 0;
  }


// Return cursor row
FXint FXTerminal::getCursorRow() const {
  return priv ? priv->screen.getCursorRow() : 0;
  }


// Return cursor column
FXint FXTerminal::getCursorColumn() const {
  return priv ? priv->screen.getCursorColumn() : 0;
  }


// Return scrollback capacity
FXint FXTerminal::getScrollbackLines() const {
  return priv ? priv->screen.getScrollbackLines() : 0;
  }


// Return the number of retained scrollback rows
FXint FXTerminal::getScrollbackCount() const {
  return priv ? priv->screen.getScrollbackCount() : 0;
  }


// Change scrollback capacity
void FXTerminal::setScrollbackLines(FXint lines){
  if(priv){
    priv->screen.setScrollbackLines(lines);
    recalc();
    update();
    }
  }


// Change cursor style
void FXTerminal::setCursorStyle(FXint style){
  if(priv){ priv->screen.setCursorStyle(style); update(); }
  }


// Change follow mode
void FXTerminal::setFollowOutput(FXbool on){
  if(!priv) return;
  if(on) scrollToEnd(); else priv->follow=false;
  }


// Return follow mode
FXbool FXTerminal::isFollowOutput() const {
  return priv ? priv->follow : false;
  }


// Scroll to the end
void FXTerminal::scrollToEnd(){
  if(!priv) return;
  priv->follow=true;
  recalc();
  layout();
  update();
  }


// Change font
void FXTerminal::setFont(FXFont* fnt){
  if(!priv || !fnt) return;
  if(priv->font!=fnt){
    priv->font=fnt;
    updateMetrics(priv);
    recalc();
    layout();
    update();
    }
  }


// Return font
FXFont* FXTerminal::getFont() const {
  return priv ? priv->font : nullptr;
  }


// Change the padding on all four sides; the background fills it and the grid
// starts inside it, so the padding never moves a cell
void FXTerminal::setPadding(FXint pad){
  if(!priv) return;
  priv->padding=(0<=pad) ? pad : -1;
  if(pad<0) pad=defaultPadding(this);
  if(priv->marginleft!=pad || priv->marginright!=pad || priv->margintop!=pad || priv->marginbottom!=pad){
    priv->marginleft=priv->marginright=priv->margintop=priv->marginbottom=pad;
    recalc();
    layout();
    update();
    }
  }


// Return the padding; -1 when the constructor gave explicit margins
FXint FXTerminal::getPadding() const {
  return priv ? priv->padding : 0;
  }


// Update title/bell/clipboard notifications
void FXTerminal::updateNotifications(){
  FXString request;
  if(!priv) return;
  if(priv->screen.getTitle()!=priv->lasttitle){
    priv->lasttitle=priv->screen.getTitle();
    if(priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_COMMAND,ID_TITLE),nullptr);
    }
  if(priv->screen.getWorkingDirectory()!=priv->lastdirectory){
    priv->lastdirectory=priv->screen.getWorkingDirectory();
    if(priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_COMMAND,ID_TITLE),nullptr);
    }
  if(priv->screen.getBellCount()!=priv->lastbell){
    priv->lastbell=priv->screen.getBellCount();
    if(priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_COMMAND,ID_BELL),nullptr);
    }
  request=priv->screen.takeClipboardRequest();
  if(!request.empty()){
    priv->clipboardrequest=request;
    if(priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_COMMAND,ID_CLIPBOARD),nullptr);
    }
  }


// Return selected text
FXString FXTerminal::getSelectedText() const {
  return priv ? selectedText(priv) : FXString();
  }


// Select all
void FXTerminal::selectAll(){
  FXTerminalPrivate *p=priv;
  FXint total;
  if(!p) return;
  total=totalRows(p);
  if(total<=0) return;
  p->selstartrow=0;
  p->selstartcol=0;
  p->selendrow=total-1;
  p->selendcol=FXMAX(0,p->screen.getColumns()-1);
  claimPrimarySelection(this,p);
  update();
  }


// Copy the selection
FXbool FXTerminal::copySelection(){
  FXString text;
  FXDragType types[4];
  if(!priv) return false;
  text=selectedText(priv);
  if(text.empty()) return false;
  types[0]=stringType;
  types[1]=textType;
  types[2]=utf8Type;
  types[3]=utf16Type;
  if(!acquireClipboard(types,ARRAYNUMBER(types))) return false;
  priv->clipped=text;
  return true;
  }


// Send pasted text, bracketed when the child asked for it
static FXbool sendPastedText(FXTerminal *term,FXTerminalPrivate *p,const FXString& text){
  if(!p->follow) term->scrollToEnd();
  if(p->screen.getPrivateMode(2004)){
    FXString paste="\x1b[200~";
    paste+=text;
    paste+="\x1b[201~";
    return term->sendText(paste);
    }
  return term->sendText(text);
  }


// Paste clipboard text
FXbool FXTerminal::pasteClipboard(){
  FXString text;
  if(!priv) return false;
  if(getDNDData(FROM_CLIPBOARD,utf8Type,text) || getDNDData(FROM_CLIPBOARD,utf16Type,text) || getDNDData(FROM_CLIPBOARD,stringType,text)){
    return sendPastedText(this,priv,text);
    }
  return false;
  }


// Paste primary selection text
FXbool FXTerminal::pasteSelection(){
  FXString text;
  if(!priv) return false;
  if(getDNDData(FROM_SELECTION,utf8Type,text) || getDNDData(FROM_SELECTION,utf16Type,text) || getDNDData(FROM_SELECTION,stringType,text)){
    return sendPastedText(this,priv,text);
    }
  return false;
  }


// Return true when a selection exists, so a menu can enable Copy
FXbool FXTerminal::hasSelection() const {
  return priv && priv->selstartrow>=0 && priv->selendrow>=0;
  }


// Drop the retained scrollback rows and keep the screen; a selection that sat
// in the dropped rows goes with them, one that reached the screen moves up
void FXTerminal::clearScrollback(){
  FXTerminalPrivate *p=priv;
  FXint count;
  if(!p) return;
  count=p->screen.getScrollbackCount();
  p->screen.flushHistory();
  if(count<=0) return;
  p->screen.clearScrollback();
  if(p->selendrow>=0 && p->selendrow<count){
    p->selstartrow=p->selstartcol=p->selendrow=p->selendcol=-1;
    p->anchorrow=p->anchorcol=-1;
    }
  else{
    if(p->selstartrow>=0) p->selstartrow=FXMAX(0,p->selstartrow-count);
    if(p->selendrow>=0) p->selendrow=FXMAX(0,p->selendrow-count);
    if(p->anchorrow>=0) p->anchorrow=FXMAX(0,p->anchorrow-count);
    }
  for(FXTerminalFind& match : p->matches) match.row=FXMAX(0,match.row-count);
  if(p->findindex>=(FXint)p->matches.size()) p->findindex=-1;
  p->follow=true;
  recalc();
  layout();
  update();
  }


// Append plain text lines to the scrollback
void FXTerminal::appendHistoryText(const FXString& text,FXTime stamp){
  FXTerminalPrivate *p=priv;
  if(!p || text.empty()) return;
  p->screen.appendHistoryText(text,stamp);
  updateContentSize();
  recalc();
  layout();
  update();
  }


// Append restored history lines with their original timestamps
void FXTerminal::appendHistoryLines(const FXString* lines,FXint count,const FXTime* stamps){
  FXTerminalPrivate *p=priv;
  if(!p || !lines || count<=0) return;
  for(FXint i=0; i<count; i++){
    p->screen.appendHistoryText(lines[i],stamps ? stamps[i] : 0);
    }
  updateContentSize();
  recalc();
  layout();
  update();
  }


// Return the timestamp of the first visible history row
FXTime FXTerminal::getVisibleHistoryTime() const {
  FXTerminalPrivate *p=priv;
  FXint firstrow;
  FXint total;
  FXint visible;
  if(!p) return 0;
  firstrow=(-getContentY())/FXMAX(1,p->cellh);
  if(firstrow<0) firstrow=0;
  total=totalRows(p);
  visible=FXMAX(1,(getVisibleHeight()-p->margintop-p->marginbottom+p->cellh-1)/FXMAX(1,p->cellh));
  for(FXint row=firstrow; row<total && row<firstrow+visible; row++){
    const FXTerminalRow& r=rowAt(p,row);
    if(r.stamp>0) return r.stamp;
    }
  return 0;
  }


// Reset the emulator; this is the RIS the child can send as ESC c as well
void FXTerminal::reset(){
  FXTerminalPrivate *p=priv;
  if(!p) return;
  p->screen.reset(p->kind);
  for(FXint i=0; i<(FXint)p->custompalette.size(); i++) p->screen.setPaletteColor(i,p->custompalette[i]);
  p->parser.reset();
  p->matches.clear();
  p->findindex=-1;
  p->findpattern.clear();
  p->findflags=0;
  p->selstartrow=p->selstartcol=p->selendrow=p->selendcol=-1;
  p->anchorrow=p->anchorcol=-1;
  p->clipboardrequest.clear();
  p->follow=true;
  p->lasttitle=p->screen.getTitle();
  p->lastdirectory=p->screen.getWorkingDirectory();
  p->lastbell=p->screen.getBellCount();
  recalc();
  layout();
  update();
  }


// Take the pending clipboard request
FXString FXTerminal::takeClipboardRequest(){
  FXString request;
  if(!priv) return request;
  request=priv->clipboardrequest;
  priv->clipboardrequest.clear();
  return request;
  }


// Find text in the retained rows
FXint FXTerminal::findText(const FXString& pattern,FXuint searchflags){
  FXString hay;
  FXString needle=pattern;
  FXint row;
  FXint pos;
  FXint col;
  if(!priv) return 0;
  priv->findpattern=pattern;
  priv->findflags=searchflags;
  priv->matches.clear();
  priv->findindex=-1;
  if(pattern.empty()){ update(); return 0; }
  if(searchflags&SEARCH_IGNORECASE) needle.lower();
  for(row=0; row<totalRows(priv); row++){
    hay=rowTextAt(priv,row,false);
    if(searchflags&SEARCH_IGNORECASE) hay.lower();
    pos=0;
    while((pos=hay.find(needle,pos))>=0){
      col=columnForByte(priv,row,pos);
      priv->matches.push_back({row,col,(FXint)needle.length()});
      pos+=FXMAX(1,(FXint)needle.length());
      }
    }
  update();
  return (FXint)priv->matches.size();
  }


// Reveal an absolute row
static void revealRow(FXTerminal *term,FXTerminalPrivate *p,FXint row){
  FXint first=firstVisibleRow(term,p);
  FXint visible=FXMAX(1,(term->getVisibleHeight()-p->margintop-p->marginbottom+p->cellh-1)/FXMAX(1,p->cellh));
  FXint y;
  if(row>=first && row<first+visible) return;
  y=row*p->cellh;
  y=FXCLAMP(0,y,FXMAX(0,p->contentheight-term->getVisibleHeight()));
  term->setPosition(0,-y);
  }


// Select the next match
FXbool FXTerminal::findNext(){
  FXTerminalFind *match;
  if(!priv || priv->matches.empty()) return false;
  priv->findindex=(priv->findindex+1)%(FXint)priv->matches.size();
  match=&priv->matches[priv->findindex];
  setSelection(priv,match->row,match->col,false);
  priv->selendcol=FXMIN(priv->screen.getColumns()-1,match->col+FXMAX(0,match->length-1));
  revealRow(this,priv,match->row);
  update();
  return true;
  }


// Select the previous match
FXbool FXTerminal::findPrev(){
  FXTerminalFind *match;
  if(!priv || priv->matches.empty()) return false;
  priv->findindex=(priv->findindex<=0) ? (FXint)priv->matches.size()-1 : priv->findindex-1;
  match=&priv->matches[priv->findindex];
  setSelection(priv,match->row,match->col,false);
  priv->selendcol=FXMIN(priv->screen.getColumns()-1,match->col+FXMAX(0,match->length-1));
  revealRow(this,priv,match->row);
  update();
  return true;
  }


// Clear find state
void FXTerminal::clearFind(){
  if(priv){
    priv->matches.clear();
    priv->findindex=-1;
    priv->findpattern.clear();
    update();
    }
  }


// Return number of matches
FXint FXTerminal::getFindCount() const {
  return priv ? (FXint)priv->matches.size() : 0;
  }


// Re-apply theme
void FXTerminal::applyTheme(FXTheme* theme){
  FXScrollArea::applyTheme(theme);
  if(!priv) return;

  // A chosen face or zoom is a private font of one DPI; make it again for this monitor
  if(priv->customfont) rebuildTerminalFont(this,priv);
  else priv->font=getApp()->retargetRoleFont(priv->font,FONT_MONO,getWindowDPI());
  if(getComposeContext()) getComposeContext()->setFont(priv->font);
  updateMetrics(priv);
  if(0<=priv->padding){
    priv->padding=defaultPadding(this);
    priv->marginleft=priv->marginright=priv->margintop=priv->marginbottom=priv->padding;
    }
  if(!priv->customselection){
    priv->selbackcolor=theme->color(ROLE_SELECTION_BG);
    priv->seltextcolor=theme->color(ROLE_SELECTION_TEXT);
    }
  recalc();
  layout();
  update();
  }


// True if the main font lacks the character of a simple cell, so a fallback
// font draws it; such a glyph may have another advance than the cell
static FXbool usesFallback(FXTerminalPrivate *p,const FXTerminalCell& cell){
  return cell.cluster==0 && cell.ch>=0x80 && !p->font->hasChar(cell.ch);
  }


// True if a glyph the main font has advances exactly one cell.  A face is
// fixed pitch only for the characters it was designed for: U+FFFD advances
// fifteen pixels here against an eight pixel cell, and drawing such a glyph in
// a run of one text call would shift the text after it.
static FXbool advancesOneCell(FXTerminalPrivate *p,const FXTerminalCell& cell){
  if(cell.cluster!=0 || cell.ch<0x80) return true;
  for(size_t i=0; i<p->oddadvance.size(); i++){
    if(p->oddadvance[i]==(FXwchar)cell.ch) return false;
    }
  if(p->font->getCharWidth(cell.ch)!=p->cellw){
    if(p->oddadvance.size()<256) p->oddadvance.push_back(cell.ch);
    return false;
    }
  return true;
  }


// A glyph drawn after its row, so that the background of the next cell does not cover it
struct FXTerminalDeferred {
  FXint     x;
  FXint     width;
  FXColor   color;
  FXString  text;
  };


// Paint the terminal
long FXTerminal::onPaint(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  std::unique_ptr<FXDCWindow> windowdc;
  std::unique_ptr<FXDCWindow> bufferdc;
  FXint hist;
  FXint total;
  FXint firstrow;
  FXint visible;
  FXint r;
  FXint c;
  FXint x;
  FXint y;
  FXColor fg;
  FXColor bg;
  FXuint bgalpha=255;
  FXbool translucent;
  FXString text;
  std::vector<FXTerminalDeferred> deferred;
  std::vector<FXTerminalLink> links;
  if(!priv) return 0;
  translucent=(priv->transparency==TRANSPARENCY_BACKGROUND);
  if(translucent){
    bgalpha=(FXuint)((priv->backgroundopacity*FXALPHAVAL(priv->defaultbg)+50)/100);
    bgalpha=FXMIN(bgalpha,255u);
    }

  // An opaque terminal is composed off-screen and copied in one step, so the
  // window never shows the cleared background or half drawn rows.  The
  // translucent path already paints into the shared shell bitmap.
  if(!translucent && getWidth()>0 && getHeight()>0){
    if(!priv->backbuffer){
      priv->backbuffer=new FXImage(getApp(),nullptr,IMAGE_OPAQUE,getWidth(),getHeight());
      priv->backbuffer->create();
      }
    else if(priv->backbuffer->getWidth()!=getWidth() || priv->backbuffer->getHeight()!=getHeight()){
      priv->backbuffer->resize(getWidth(),getHeight());
      }
    bufferdc.reset(new FXDCWindow(priv->backbuffer));
    }
  else{
    windowdc.reset(new FXDCWindow(this,event));
    }
  FXDCWindow& dc=bufferdc ? *bufferdc : *windowdc;
  FXRectangle area(0,0,getVisibleWidth(),getVisibleHeight());

  // The translucent path writes pixels straight into the shell bitmap, which
  // knows nothing of the scroll bars on top of it: keep it off their area, or
  // a repaint of the view wipes the bars until they are invalidated
  if(translucent) dc.setClipRectangle(area);
  dc.setFont(priv->font);
  dc.setForeground(priv->defaultbg);
  if(translucent) dc.clearRectangleAlpha(event->rect.x,event->rect.y,event->rect.w,event->rect.h,bgalpha);
  else dc.fillRectangle(event->rect.x,event->rect.y,event->rect.w,event->rect.h);
  hist=priv->screen.getScrollbackCount();
  total=hist+priv->screen.getRows();
  firstrow=firstVisibleRow(this,priv);
  visible=FXMAX(1,(getVisibleHeight()-priv->margintop-priv->marginbottom+priv->cellh-1)/FXMAX(1,priv->cellh));
  for(r=firstrow; r<total && r<firstrow+visible+1; r++){
    const FXTerminalRow& row=rowAt(priv,r);
    y=priv->margintop+(r-firstrow)*priv->cellh;
    if(y+priv->cellh<event->rect.y || y>event->rect.y+event->rect.h) continue;
    deferred.clear();
    findLinksForRow(priv,r,links);
    for(c=0; c<priv->screen.getColumns(); ){
      const FXTerminalCell& cell=(c<(FXint)row.cells.size()) ? row.cells[c] : priv->screen.getCell(0,0);
      FXint span=cell.width;
      FXint cells=span;
      FXbool drawable=(cell.attr&TERMATTR_HIDDEN)==0;
      FXbool alone;
      if(span==0){ c++; continue; }
      x=priv->marginleft+c*priv->cellw;
      if(x+span*priv->cellw<event->rect.x){ c+=span; continue; }
      if(x>event->rect.x+event->rect.w) break;
      fg=resolveColor(priv,cell.fg,priv->defaultfg);
      bg=resolveColor(priv,cell.bg,priv->defaultbg);
      if(cell.attr&TERMATTR_REVERSE){ FXColor t=fg; fg=bg; bg=t; }
      if(cell.bg!=TERMCOLOR_DEFAULT_BG || (cell.attr&TERMATTR_REVERSE)) fg=readableColor(fg,bg);
      if(isSelected(priv,r,c)){ fg=priv->seltextcolor; bg=priv->selbackcolor; }
      text=cellTextAt(priv,r,c);

      // Collect a run of cells with one rendition, so a word is a single text
      // call; only for a fixed pitch face, where the call advances exactly one
      // cell per character, and only over simple one cell glyphs.  A glyph the
      // face cannot draw, or draws with another advance than the cell, gets its
      // own call instead, so the rest of the row keeps its columns
      alone=usesFallback(priv,cell) || !advancesOneCell(priv,cell);
      if(priv->fixedpitch && span==1 && cell.cluster==0 && drawable && !alone){
        FXint c2=c+1;
        while(c2<priv->screen.getColumns()){
          const FXTerminalCell& neighbor=(c2<(FXint)row.cells.size()) ? row.cells[c2] : priv->screen.getCell(0,0);
          FXColor nfg;
          FXColor nbg;
          FXString piece;
          if(neighbor.width!=1 || neighbor.cluster!=0) break;
          if(neighbor.attr!=cell.attr) break;
          if(neighbor.attr&TERMATTR_HIDDEN) break;
          if(usesFallback(priv,neighbor) || !advancesOneCell(priv,neighbor)) break;
          nfg=resolveColor(priv,neighbor.fg,priv->defaultfg);
          nbg=resolveColor(priv,neighbor.bg,priv->defaultbg);
          if(neighbor.attr&TERMATTR_REVERSE){ FXColor t=nfg; nfg=nbg; nbg=t; }
          if(neighbor.bg!=TERMCOLOR_DEFAULT_BG || (neighbor.attr&TERMATTR_REVERSE)) nfg=readableColor(nfg,nbg);
          if(isSelected(priv,r,c2)){ nfg=priv->seltextcolor; nbg=priv->selbackcolor; }
          if(nfg!=fg || nbg!=bg) break;
          piece=cellTextAt(priv,r,c2);
          if(piece.empty()) text+=' ';
          else text+=piece;
          cells++;
          c2++;
          }
        }
      dc.setForeground(bg);
      if(translucent) dc.clearRectangleAlpha(x,y,cells*priv->cellw,priv->cellh,bgalpha);
      else dc.fillRectangle(x,y,cells*priv->cellw,priv->cellh);
      if(!text.empty() && drawable && alone){
        // Draw later, clipped to its cells; a blank cell after it may be used
        // too, as the icon fonts draw glyphs a little wider than the cell
        FXTerminalDeferred item;
        FXint nextc=c+span;
        FXbool blank=true;
        if(nextc<(FXint)row.cells.size()){
          const FXTerminalCell& next=row.cells[nextc];
          blank=(next.cluster==0 && (next.ch==0 || next.ch==' ') && !isSelected(priv,r,nextc));
          }
        item.x=x;
        item.width=span*priv->cellw+(blank ? priv->cellw : 0);
        item.color=fg;
        item.text=text;
        deferred.push_back(item);
        }
      else if(!text.empty() && drawable){
        dc.setForeground(fg);
        dc.drawText(x,y+priv->ascent,text);
        }
      if(drawable && (cell.attr&TERMATTR_UNDERLINE)){
        dc.setForeground(fg);
        dc.drawLine(x,y+priv->cellh-2,x+cells*priv->cellw-1,y+priv->cellh-2);
        }
      if(drawable && (cell.attr&TERMATTR_OVERLINE)){
        dc.setForeground(fg);
        dc.drawLine(x,y+1,x+cells*priv->cellw-1,y+1);
        }
      if(drawable && (cell.attr&TERMATTR_STRIKE)){
        dc.setForeground(fg);
        dc.drawLine(x,y+priv->cellh/2,x+cells*priv->cellw-1,y+priv->cellh/2);
        }
      c+=cells;
      }
    for(size_t i=0; i<links.size(); i++){
      const FXTerminalLink& link=links[i];
      FXint lx=priv->marginleft+link.startcol*priv->cellw;
      FXint lw=(link.endcol-link.startcol+1)*priv->cellw;
      const FXTerminalCell& linkcell=(link.startcol<(FXint)row.cells.size()) ? row.cells[link.startcol] : priv->screen.getCell(0,0);
      fg=resolveColor(priv,linkcell.fg,priv->defaultfg);
      bg=resolveColor(priv,linkcell.bg,priv->defaultbg);
      if(linkcell.attr&TERMATTR_REVERSE){ FXColor t=fg; fg=bg; bg=t; }
      if(linkcell.bg!=TERMCOLOR_DEFAULT_BG || (linkcell.attr&TERMATTR_REVERSE)) fg=readableColor(fg,bg);
      if(isSelected(priv,r,link.startcol)) fg=priv->seltextcolor;
      dc.setForeground(fg);
      dc.drawLine(lx,y+priv->cellh-2,lx+FXMAX(1,lw)-1,y+priv->cellh-2);
      }
    for(size_t i=0; i<deferred.size(); i++){
      dc.setClipRectangle(deferred[i].x,y,deferred[i].width,priv->cellh);
      dc.setForeground(deferred[i].color);
      dc.drawText(deferred[i].x,y+priv->ascent,deferred[i].text);
      if(translucent) dc.setClipRectangle(area);
      else dc.clearClipRectangle();
      }
    }
  if(hasFocus() && priv->screen.getPrivateMode(25)){
    FXint cursor=hist+priv->screen.getCursorRow();
    if(cursor>=firstrow && cursor<firstrow+visible){
      const FXTerminalRow& row=rowAt(priv,cursor);
      c=priv->screen.getCursorColumn();
      x=priv->marginleft+c*priv->cellw;
      y=priv->margintop+(cursor-firstrow)*priv->cellh;
      FXint style=priv->screen.getCursorStyle();
      FXbool blinkstyle=(style==TERMCURSOR_BLOCKBLINK || style==TERMCURSOR_UNDERLINEBLINK || style==TERMCURSOR_BARBLINK);
      if(!blinkstyle || priv->blinkon){
        dc.setForeground(priv->cursorcolor);
        if(style==TERMCURSOR_BAR || style==TERMCURSOR_BARBLINK){
          dc.fillRectangle(x,y,FXMAX(1,priv->cellw/8),priv->cellh);
          }
        else if(style==TERMCURSOR_UNDERLINE || style==TERMCURSOR_UNDERLINEBLINK){
          dc.fillRectangle(x,y+priv->cellh-2,priv->cellw,2);
          }
        else{
          dc.fillRectangle(x,y,priv->cellw,priv->cellh);
          if(c<(FXint)row.cells.size()){
            const FXTerminalCell& cell=row.cells[c];
            text=cellTextAt(priv,cursor,c);
            if(!text.empty()){
              bg=resolveColor(priv,cell.bg,priv->defaultbg);
              dc.setForeground(bg);
              dc.drawText(x,y+priv->ascent,text);
              }
            }
          }
        }
      }
    }
  if(bufferdc){
    bufferdc.reset();
    windowdc.reset(new FXDCWindow(this,event));
    getApp()->syncPresent();
    windowdc->drawArea(priv->backbuffer,event->rect.x,event->rect.y,event->rect.w,event->rect.h,event->rect.x,event->rect.y);
    }
  return 1;
  }


// Handle a key press
long FXTerminal::onKeyPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXWindow *shell;
  FXString text;
  FXchar control;
  FXint page;
  if(!priv) return 0;

  // Shortcuts of the owning window come first; otherwise Ctrl+Shift+W would
  // reach the child as 0x17 and the tab and quit accelerators never act.
  // A Ctrl+Shift+letter carries the unshifted keysym on Wayland while the
  // menu label parses to the shifted code, so both forms are tried.
  shell=getShell();
  if(shell && shell->getAccelTable()){
    FXEvent hotkey=*event;
    if(shell->getAccelTable()->handle(this,FXSEL(SEL_KEYPRESS,0),&hotkey)) return 1;
    if((hotkey.state&SHIFTMASK) && hotkey.code>='a' && hotkey.code<='z'){
      hotkey.code=hotkey.code-'a'+'A';
      if(shell->getAccelTable()->handle(this,FXSEL(SEL_KEYPRESS,0),&hotkey)) return 1;
      }
    }

  if((event->state&CONTROLMASK) && (event->state&SHIFTMASK)){
    if(event->code==KEY_c){ copySelection(); return 1; }
    if(event->code==KEY_v){ pasteClipboard(); return 1; }
    if(event->code==KEY_a){ selectAll(); return 1; }
    }
  if((event->code==KEY_Page_Up || event->code==KEY_Page_Down) && (event->state&SHIFTMASK)){
    page=FXMAX(1,(getVisibleHeight()-priv->margintop-priv->marginbottom)/FXMAX(1,priv->cellh));
    // moveContents() decides whether the view still follows: paging back to the
    // end resumes it, paging away from the end stops it
    setPosition(pos_x,pos_y+(event->code==KEY_Page_Up ? page*priv->cellh : -page*priv->cellh));
    update();
    return 1;
    }
  if(event->state&CONTROLMASK){
    if(event->code>='a' && event->code<='z') control=(FXchar)(event->code-'a'+1);
    else if(event->code>='A' && event->code<='Z') control=(FXchar)(event->code-'A'+1);
    else if(event->code==KEY_space) control=0;
    else if(event->code==KEY_bracketleft) control=0x1B;
    else if(event->code==KEY_backslash) control=0x1C;
    else if(event->code==KEY_bracketright) control=0x1D;
    else control=0;
    if(control){
      if(!priv->follow) scrollToEnd();
      return send(FXString(control,1)) ? 1 : 0;
      }
    }
  if(event->code==KEY_Return || event->code==KEY_KP_Enter){
    if(!priv->follow) scrollToEnd();
    FXint mods=1+((event->state&SHIFTMASK)?1:0)+((event->state&ALTMASK)?2:0)+((event->state&CONTROLMASK)?4:0);
    if(mods>1 && priv->screen.getModifyOtherKeys()>=1){
      FXString sequence;
      sequence.format("\x1b[27;%d;13~",mods);
      send(sequence);
      }
    else{
      send(FXString("\r"));
      }
    return 1;
    }
  if(event->code==KEY_Tab){
    if(!priv->follow) scrollToEnd();
    return send(FXString((event->state&SHIFTMASK) ? "\x1b[Z" : "\t")) ? 1 : 0;
    }
  if(event->code==KEY_BackSpace){
    if(!priv->follow) scrollToEnd();
    return send(FXString("\x7f")) ? 1 : 0;
    }
  if(event->code==KEY_Escape){
    if(!priv->follow) scrollToEnd();
    return send(FXString("\x1b")) ? 1 : 0;
    }
  if(sendKeySequence(priv,this,event)){
    if(!priv->follow) scrollToEnd();
    return 1;
    }
  text=event->text;
  if(!text.empty()){
    if((event->state&ALTMASK) && !(event->state&CONTROLMASK)){
      FXString prefix="\x1b";
      text=prefix+text;
      }
    if(!priv->follow) scrollToEnd();
    return sendText(text) ? 1 : 0;
    }
  return 0;
  }


// Handle left mouse press
long FXTerminal::onLeftBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint row;
  FXint col;
  if(!priv) return 0;
  handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr);
  cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
  if((event->state&CONTROLMASK)){
    FXString url;
    if(urlAtCell(priv,row,col,url)){
      if(priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_COMMAND,ID_OPEN_URL),&url);
      return 1;
      }
    }
  if(priv->screen.getMouseMode() && !(event->state&SHIFTMASK)){
    sendMouseReport(priv,this,0,row,col,false);
    priv->mousereport=true;
    return 1;
    }
  grab();
  if(event->click_count>=3){
    priv->mousemode=3;
    setLineSelection(priv,row);
    }
  else if(event->click_count==2){
    priv->mousemode=2;
    setWordSelection(priv,row,col);
    }
  else{
    priv->mousemode=1;
    setSelection(priv,row,col,(event->state&SHIFTMASK)!=0);
    }
  claimPrimarySelection(this,priv);
  update();
  return 1;
  }


// Handle left mouse release
long FXTerminal::onLeftBtnRelease(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint row;
  FXint col;
  if(!priv) return 0;
  if(priv->mousereport){
    cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
    sendMouseReport(priv,this,0,row,col,true);
    priv->mousereport=false;
    }
  else{
    ungrab();
    }
  priv->mousemode=0;
  claimPrimarySelection(this,priv);
  return 1;
  }


// Handle middle mouse press: reports to the child or pastes the primary
// selection
long FXTerminal::onMiddleBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint row;
  FXint col;
  if(!priv) return 0;
  handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr);
  if(priv->screen.getMouseMode() && !(event->state&SHIFTMASK)){
    cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
    sendMouseReport(priv,this,1,row,col,false);
    priv->middlereport=true;
    return 1;
    }
  pasteSelection();
  return 1;
  }


// Handle middle mouse release
long FXTerminal::onMiddleBtnRelease(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint row;
  FXint col;
  if(!priv) return 0;
  if(priv->middlereport){
    cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
    sendMouseReport(priv,this,1,row,col,true);
    priv->middlereport=false;
    }
  return 1;
  }


// Handle right mouse press.  With mouse reporting active the child owns the
// button, and Shift is the escape hatch that still opens the menu; without it
// the press is forwarded to the target as SEL_RIGHTBUTTONPRESS, so the
// application posts the menu (with the event's root position) and the widget
// itself never displays UI.  A selector of the widget's own enum is not used
// here: FXScrollArea::ID_LAST and FXMainWindow::ID_LAST differ, so such an id
// collides with one of the window's own (ID_CONTEXTMENU landed on ID_EXITED).
long FXTerminal::onRightBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint row;
  FXint col;
  if(!priv) return 0;
  handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr);
  cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
  if(priv->screen.getMouseMode() && !(event->state&SHIFTMASK)){
    sendMouseReport(priv,this,2,row,col,false);
    priv->rightreport=true;
    return 1;
    }
  if(priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_RIGHTBUTTONPRESS,0),ptr);
  return 1;
  }


// Handle right mouse release
long FXTerminal::onRightBtnRelease(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint row;
  FXint col;
  if(!priv) return 0;
  if(priv->rightreport){
    cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
    sendMouseReport(priv,this,2,row,col,true);
    priv->rightreport=false;
    }
  return 1;
  }


// Handle mouse motion
long FXTerminal::onMotion(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint row;
  FXint col;
  if(!priv) return 0;
  cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
  if(priv->mousemode==0){
    FXString url;
    FXbool over=(event->state&CONTROLMASK) && urlAtCell(priv,row,col,url);
    FXCursor *cursor=getApp()->getDefaultCursor(over ? DEF_HAND_CURSOR : DEF_ARROW_CURSOR);
    if(getDefaultCursor()!=cursor) setDefaultCursor(cursor);
    return 0;
    }
  if(priv->screen.getMouseMode() && priv->mousereport){
    sendMouseReport(priv,this,32,row,col,false);
    return 1;
    }
  if(priv->mousemode==1 || priv->mousemode==2) setSelection(priv,row,col,true);
  claimPrimarySelection(this,priv);
  update();
  return 1;
  }


// Restore the arrow cursor when the pointer leaves the terminal
long FXTerminal::onLeave(FXObject* sender,FXSelector sel,void* ptr){
  if(priv){
    FXCursor *cursor=getApp()->getDefaultCursor(DEF_ARROW_CURSOR);
    if(getDefaultCursor()!=cursor) setDefaultCursor(cursor);
    }
  return FXScrollArea::onLeave(sender,sel,ptr);
  }


// Handle mouse wheel
long FXTerminal::onMouseWheel(FXObject* sender,FXSelector sel,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXint row;
  FXint col;
  if(priv && (event->state&CONTROLMASK) && event->code!=0){
    setFontZoom(priv->fontzoom+(event->code>0 ? 1 : -1));
    return 1;
    }
  if(priv && priv->screen.getMouseMode() && !(event->state&SHIFTMASK)){
    cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
    sendMouseReport(priv,this,event->code>0 ? 64 : 65,row,col,false);
    return 1;
    }
#if defined(WIN32)
  // ConPTY drops mouse-tracking DECSET sequences when a child writes them
  // before switching its console input to VT mode (pi agent does this while
  // starting its full-screen UI).  In the alternate screen the raw wheel would
  // otherwise scroll the primary scrollback, so forward a SGR wheel report;
  // Shift+wheel keeps scrolling the local scrollback.
  if(priv && !(event->state&SHIFTMASK) && priv->screen.isAlternateScreen() && event->code!=0){
    cellAtPoint(this,priv,event->win_x,event->win_y,row,col);
    row-=priv->screen.getScrollbackCount();
    if(0<=row && row<priv->screen.getRows()){
      FXString report;
      report.format("\x1b[<%d;%d;%dM",event->code>0 ? 64 : 65,col+1,row+1);
      send(report);
      return 1;
      }
    }
#endif
  // moveContents() keeps follow in step with the position, so a wheel that
  // returns to the end follows new output again
  return FXScrollArea::onMouseWheel(sender,sel,ptr);
  }


// Scrollbar changed
long FXTerminal::onVScrollerChanged(FXObject* sender,FXSelector sel,void* ptr){
  long result=FXScrollArea::onVScrollerChanged(sender,sel,ptr);
  if(priv) priv->follow=(pos_y<=-FXMAX(0,priv->contentheight-getVisibleHeight()));
  update();
  return result;
  }


// Scrollbar dragged
long FXTerminal::onVScrollerDragged(FXObject* sender,FXSelector sel,void* ptr){
  long result=FXScrollArea::onVScrollerDragged(sender,sel,ptr);
  if(priv) priv->follow=(pos_y<=-FXMAX(0,priv->contentheight-getVisibleHeight()));
  update();
  return result;
  }


// Focus in
long FXTerminal::onFocusIn(FXObject* sender,FXSelector sel,void* ptr){
  // The base handler sets FLAG_FOCUSED and passes the focus down the chain;
  // without it hasFocus() stays false and the cursor is never drawn
  FXScrollArea::onFocusIn(sender,sel,ptr);
  if(priv){
    priv->blinkon=true;
    getApp()->addTimeout(this,ID_BLINK,getApp()->getBlinkSpeed());
    update();
    }
  if(priv && priv->screen.getPrivateMode(1004)) send(FXString("\x1b[I"));
  if(getComposeContext()) getComposeContext()->focusIn();
  return 1;
  }


// Focus out
long FXTerminal::onFocusOut(FXObject* sender,FXSelector sel,void* ptr){
  FXScrollArea::onFocusOut(sender,sel,ptr);
  if(priv){
    getApp()->removeTimeout(this,ID_BLINK);
    priv->blinkon=true;
    update();
    }
  if(priv && priv->screen.getPrivateMode(1004)) send(FXString("\x1b[O"));
  if(getComposeContext()) getComposeContext()->focusOut();
  return 1;
  }


// Cursor blink
long FXTerminal::onBlink(FXObject*,FXSelector,void*){
  if(priv){
    priv->blinkon=!priv->blinkon;
    getApp()->addTimeout(this,ID_BLINK,getApp()->getBlinkSpeed());
    update();
    }
  return 1;
  }


// Position the IME spot
long FXTerminal::onIMEStart(FXObject*,FXSelector,void*){
  FXint hist;
  FXint firstrow;
  FXint visible;
  FXint row;
  FXint x;
  FXint y;
  if(!priv || !getComposeContext()) return 0;
  hist=priv->screen.getScrollbackCount();
  firstrow=firstVisibleRow(this,priv);
  visible=FXMAX(1,(getVisibleHeight()-priv->margintop-priv->marginbottom)/FXMAX(1,priv->cellh));
  row=hist+priv->screen.getCursorRow();
  if(row>=firstrow && row<firstrow+visible){
    x=priv->marginleft+priv->screen.getCursorColumn()*priv->cellw;
    y=priv->margintop+(row+1-firstrow)*priv->cellh;
    getComposeContext()->setSpot(x,y);
    }
  return 1;
  }


// Clipboard lost
long FXTerminal::onClipboardLost(FXObject* sender,FXSelector sel,void* ptr){
  FXScrollArea::onClipboardLost(sender,sel,ptr);
  if(priv) priv->clipped.clear();
  return 1;
  }


// Selection lost
long FXTerminal::onSelectionLost(FXObject* sender,FXSelector sel,void* ptr){
  FXScrollArea::onSelectionLost(sender,sel,ptr);
  if(priv){
    priv->selstartrow=priv->selstartcol=priv->selendrow=priv->selendcol=-1;
    update();
    }
  return 1;
  }


// Clipboard request
long FXTerminal::onClipboardRequest(FXObject* sender,FXSelector sel,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(FXScrollArea::onClipboardRequest(sender,sel,ptr)) return 1;
  if(event->target==stringType || event->target==textType || event->target==utf8Type || event->target==utf16Type){
    setDNDData(FROM_CLIPBOARD,event->target,priv ? priv->clipped : FXString());
    return 1;
    }
  return 0;
  }


// Primary selection request
long FXTerminal::onSelectionRequest(FXObject* sender,FXSelector sel,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(FXScrollArea::onSelectionRequest(sender,sel,ptr)) return 1;
  if(event->target==stringType || event->target==textType || event->target==utf8Type || event->target==utf16Type){
    setDNDData(FROM_SELECTION,event->target,getSelectedText());
    return 1;
    }
  return 0;
  }


// Read child output
long FXTerminal::onRead(FXObject*,FXSelector,void*){
  FXchar buffer[16384];
  FXival count;
  FXbool output=false;
  FXbool hadselection;
  FXulong selectionbefore;
  if(!priv) return 0;
  hadselection=priv->selstartrow>=0 && priv->selendrow>=0;
  selectionbefore=hadselection ? selectionFingerprint(priv) : 0;
  priv->screen.setClock(FXThread::time());
  while((count=priv->pty.read(buffer,sizeof(buffer)))>0){
    FXString reply;
    output=true;
    priv->parser.feed(buffer,(FXint)count);
    while(priv->screen.takeResponse(reply)) send(reply);
    }
  applyScrollOps(priv);
  verifySelectionUnchanged(this,priv,hadselection,selectionbefore);
  if(count<0){
    FXInputHandle handle=priv->pty.getWakeHandle();
    if(priv->readwatch && handle){ getApp()->removeInput(handle,INPUT_READ); priv->readwatch=false; }
    }
  updateNotifications();
  if(output && priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_CHANGED,ID_ACTIVITY),nullptr);
  updateContentSize();
  if(!priv->exitnotified && !priv->pty.isRunning()){
    priv->exitnotified=true;
    if(priv->notify) priv->notify->tryHandle(this,FXSEL(SEL_COMMAND,ID_EXITED),nullptr);
    }
  recalc();
  update();
  return 1;
  }


// Flush queued input
long FXTerminal::onWrite(FXObject*,FXSelector,void*){
  if(!priv) return 0;
  priv->pty.flushWrites();
  if(!priv->pty.hasPendingWrites() && priv->writewatch){
    FXInputHandle handle=priv->pty.getWakeHandle();
    if(handle) getApp()->removeInput(handle,INPUT_WRITE);
    priv->writewatch=false;
    }
  return 1;
  }

}

/*******************************************************************************/
