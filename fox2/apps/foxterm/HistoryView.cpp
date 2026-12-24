/********************************************************************************
*                                                                               *
*                     H i s t o r y   V i e w                                   *
*                                                                               *
*********************************************************************************
* Copyright (C) 2026 by Jeroen van der Zijp.   All Rights Reserved.             *
*********************************************************************************
* This program is free software: you can redistribute it and/or modify          *
* it under the terms of the GNU General Public License as published by          *
* the Free Software Foundation, either version 3 of the License, or             *
* (at your option) any later version.                                           *
*                                                                               *
* This program is distributed in the hope that it will be useful,               *
* but WITHOUT ANY WARRANTY; without even the implied warranty of                *
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the                 *
* GNU General Public License for more details.                                  *
*                                                                               *
* You should have received a copy of the GNU General Public License             *
* along with this program.  If not, see <http://www.gnu.org/licenses/>.         *
********************************************************************************/
#include "fx.h"
#include "HistoryView.h"

using namespace FX;

/*******************************************************************************/

FXDEFMAP(HistoryView) HistoryViewMap[]={
  FXMAPFUNC(SEL_PAINT,0,HistoryView::onPaint),
  FXMAPFUNC(SEL_LEFTBUTTONPRESS,0,HistoryView::onLeftBtnPress),
  FXMAPFUNC(SEL_LEFTBUTTONRELEASE,0,HistoryView::onLeftBtnRelease),
  FXMAPFUNC(SEL_MOTION,0,HistoryView::onMotion),
  FXMAPFUNC(SEL_KEYPRESS,0,HistoryView::onKeyPress),
  FXMAPFUNC(SEL_CLIPBOARD_LOST,0,HistoryView::onClipboardLost),
  FXMAPFUNC(SEL_CLIPBOARD_REQUEST,0,HistoryView::onClipboardRequest),
  };

FXIMPLEMENT(HistoryView,FXScrollArea,HistoryViewMap,ARRAYNUMBER(HistoryViewMap))


static FXbool isRowKind(FXint kind){
  return kind==FXLOG_LINE || kind==FXLOG_CONTINUED || kind==FXLOG_ALT_ENTER || kind==FXLOG_ALT_EXIT ||
         kind==FXLOG_GAP || kind==FXLOG_END || kind==FXLOG_PAUSED;
  }


HistoryView::HistoryView(FXComposite* p,FXuint opts,FXint x,FXint y,FXint w,FXint h):FXScrollArea(p,opts|HSCROLLER_ALWAYS|VSCROLLER_ALWAYS,x,y,w,h),reader(nullptr),showtimestamps(true),font(nullptr),rowheight(16),fontascent(12),charwidth(8),contentwidth(800),contentheight(0),maxwidth(0),selstart(-1),selend(-1){
  font=getApp()->getRoleFont(FONT_MONO);
  recomputeMetrics();
  }


HistoryView::~HistoryView(){
  }


void HistoryView::recomputeMetrics(){
  if(!font) font=getApp()->getRoleFont(FONT_MONO);
  if(font){
    rowheight=FXMAX(8,font->getFontHeight()+2);
    fontascent=font->getFontAscent()+1;
    charwidth=FXMAX(1,font->getTextWidth("M"));
    }
  }


void HistoryView::setReader(FXTerminalLogReader* r){
  reader=r;
  cache.clear();
  maxwidth=0;
  selstart=selend=-1;
  recalcLayout();
  update();
  }


void HistoryView::setShowTimestamps(FXbool on){
  if(showtimestamps!=on){
    showtimestamps=on;
    update();
    }
  }


void HistoryView::recalcLayout(){
  recomputeMetrics();
  contentheight=reader ? (FXint)FXMIN((FXlong)0x3FFFFFFF,(FXlong)reader->getRowCount()*rowheight) : 0;
  contentwidth=FXMAX(800,maxwidth);
  recalc();
  layout();
  update();
  }


FXint HistoryView::getContentWidth(){
  return contentwidth;
  }


FXint HistoryView::getContentHeight(){
  return contentheight;
  }


void HistoryView::layout(){
  FXScrollArea::layout();
  }


void HistoryView::moveContents(FXint x,FXint y){
  pos_x=x;
  pos_y=y;
  update();
  }


FXlong HistoryView::getTopRow() const {
  return rowheight>0 ? (FXlong)(-pos_y)/rowheight : 0;
  }


FXbool HistoryView::isAtEnd() const {
  FXint visible=getVisibleHeight();
  return pos_y<=-FXMAX(0,contentheight-visible);
  }


void HistoryView::scrollToEnd(){
  setPosition(pos_x,-FXMAX(0,contentheight-getVisibleHeight()));
  }


void HistoryView::scrollToRow(FXlong row){
  FXint y=(FXint)(row*rowheight);
  FXint visible=getVisibleHeight();
  if(y<0) y=0;
  if(y>contentheight-visible) y=contentheight-visible;
  if(y<0) y=0;
  setPosition(pos_x,-y);
  }


FXString HistoryView::formatLogLine(const FXTerminalLogLine& line,FXbool withtime){
  FXString text;
  if(withtime){
    text=FXSystem::localTime(line.time,"%H:%M:%S")+"  ";
    }
  switch(line.kind){
    case FXLOG_LINE:
    case FXLOG_CONTINUED:
      text+=line.text;
      break;
    case FXLOG_ALT_ENTER:
      text+="[full-screen program";
      if(!line.text.empty()) text+=": "+line.text;
      text+="]";
      break;
    case FXLOG_ALT_EXIT:
      text+="[full-screen program ended]";
      break;
    case FXLOG_GAP:
      text+="["+line.text+" lines not logged]";
      break;
    case FXLOG_END:
      text+="[session ended";
      if(!line.text.empty()) text+=", status "+line.text;
      text+="]";
      break;
    case FXLOG_PAUSED:
      text+=(line.text=="on") ? "[logging resumed]" : "[logging paused]";
      break;
    default:
      text+=line.text;
      break;
    }
  return text;
  }


HistoryView::CacheBlock* HistoryView::ensureBlock(FXint block){
  for(size_t i=0; i<cache.size(); i++){
    if(cache[i].block==block) return &cache[i];
    }
  if(!reader || block<0 || block>=reader->blockCount()) return nullptr;
  {
    CacheBlock entry;
    entry.block=block;
    if(!reader->readBlock(block,entry.lines)) return nullptr;
    for(size_t i=0; i<entry.lines.size(); i++){
      const FXTerminalLogLine& line=entry.lines[i];
      if(isRowKind(line.kind)) entry.rowline.push_back((FXint)i);
      FXString text=formatLogLine(line,showtimestamps);
      FXint textwidth=font ? font->getTextWidth(text) : (FXint)text.length()*charwidth;
      if(textwidth>entry.maxwidth) entry.maxwidth=textwidth;
      }
    if(entry.maxwidth>maxwidth){
      maxwidth=entry.maxwidth;
      contentwidth=FXMAX(800,maxwidth+8);
      }
    if(cache.size()>=8) cache.erase(cache.begin());
    cache.push_back(entry);
    return &cache.back();
    }
  }


const FXTerminalLogLine* HistoryView::getRowLine(FXlong row){
  FXint block;
  FXlong blockstart;
  FXlong local;
  CacheBlock *entry;
  if(!reader || row<0 || row>=reader->getRowCount()) return nullptr;
  block=reader->findBlockOfRow(row);
  if(block<0) return nullptr;
  blockstart=reader->blockFirstRow(block);
  local=row-blockstart;
  entry=ensureBlock(block);
  if(!entry || local<0 || local>=(FXlong)entry->rowline.size()) return nullptr;
  return &entry->lines[entry->rowline[(size_t)local]];
  }


FXString HistoryView::rowText(FXlong row,FXbool withtime){
  const FXTerminalLogLine* line=getRowLine(row);
  if(!line) return FXString::null;
  return formatLogLine(*line,withtime);
  }


FXString HistoryView::getSelectedText(){
  FXString text;
  FXlong selFirst=selstart;
  FXlong selLast=selend;
  if(selFirst<0 || selLast<0 || !reader) return text;
  if(selFirst>selLast){ FXlong t=selFirst; selFirst=selLast; selLast=t; }
  if(selFirst<0) selFirst=0;
  if(selLast>=reader->getRowCount()) selLast=reader->getRowCount()-1;
  for(FXlong row=selFirst; row<=selLast; row++){
    if(row>selFirst) text+='\n';
    text+=rowText(row,showtimestamps);
    }
  return text;
  }


FXbool HistoryView::copySelection(){
  FXString text=getSelectedText();
  FXDragType types[4];
  if(text.empty()) return false;
  types[0]=stringType;
  types[1]=textType;
  types[2]=utf8Type;
  types[3]=utf16Type;
  if(!acquireClipboard(types,ARRAYNUMBER(types))) return false;
  clipped=text;
  return true;
  }


void HistoryView::selectAll(){
  if(reader && reader->getRowCount()>0){
    selstart=0;
    selend=reader->getRowCount()-1;
    update();
    }
  }


void HistoryView::clearSelection(){
  selstart=selend=-1;
  update();
  }


void HistoryView::selectRow(FXlong row){
  selstart=selend=row;
  scrollToRow(row);
  update();
  }


long HistoryView::onPaint(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXDCWindow dc(this,event);
  FXColor textcolor=getApp()->getTheme()->color(ROLE_TEXT);
  FXColor bgcolor=getApp()->getTheme()->color(ROLE_SURFACE);
  FXColor selbg=getApp()->getTheme()->color(ROLE_SELECTION_BG);
  FXColor seltext=getApp()->getTheme()->color(ROLE_SELECTION_TEXT);
  FXlong total=reader ? reader->getRowCount() : 0;
  FXlong rowFirst;
  FXlong rowLast;
  FXlong lowrow=selstart;
  FXlong highrow=selend;
  recomputeMetrics();
  dc.setFont(font);
  dc.setForeground(bgcolor);
  dc.fillRectangle(event->rect.x,event->rect.y,event->rect.w,event->rect.h);
  if(!reader || total<=0){
    dc.setForeground(textcolor);
    dc.drawText(8,fontascent+4,"No session log");
    return 1;
    }
  if(lowrow>highrow && lowrow>=0 && highrow>=0){ FXlong t=lowrow; lowrow=highrow; highrow=t; }
  rowFirst=(-pos_y)/FXMAX(1,rowheight);
  rowLast=(event->rect.y+event->rect.h-pos_y+rowheight-1)/FXMAX(1,rowheight);
  if(rowFirst<0) rowFirst=0;
  if(rowLast>total) rowLast=total;
  for(FXlong row=rowFirst; row<rowLast; row++){
    FXint y=(FXint)(row*rowheight+pos_y);
    FXString text=rowText(row,showtimestamps);
    FXbool selected=(lowrow>=0 && highrow>=0 && row>=lowrow && row<=highrow);
    if(selected){
      dc.setForeground(selbg);
      dc.fillRectangle(0,y,getVisibleWidth(),rowheight);
      dc.setForeground(seltext);
      }
    else{
      dc.setForeground(textcolor);
      }
    if(!text.empty()) dc.drawText(pos_x+4,y+fontascent,text);
    }
  return 1;
  }


long HistoryView::onLeftBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXlong row;
  if(!reader) return 1;
  row=(event->win_y-pos_y)/FXMAX(1,rowheight);
  if(row<0) row=0;
  if(row>=reader->getRowCount()) row=reader->getRowCount()-1;
  selstart=selend=row;
  setFocus();
  update();
  return 1;
  }


long HistoryView::onLeftBtnRelease(FXObject*,FXSelector,void*){
  return 1;
  }


long HistoryView::onMotion(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXlong row;
  if(!reader || !(event->state&LEFTBUTTONMASK)) return 0;
  row=(event->win_y-pos_y)/FXMAX(1,rowheight);
  if(row<0) row=0;
  if(row>=reader->getRowCount()) row=reader->getRowCount()-1;
  if(row!=selend){
    selend=row;
    update();
    }
  return 1;
  }


long HistoryView::onKeyPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if((event->state&CONTROLMASK) && event->code==KEY_c){
    copySelection();
    return 1;
    }
  if((event->state&CONTROLMASK) && event->code==KEY_a){
    selectAll();
    return 1;
    }
  return 0;
  }


long HistoryView::onClipboardLost(FXObject*,FXSelector,void*){
  clipped.clear();
  return 1;
  }


long HistoryView::onClipboardRequest(FXObject* sender,FXSelector sel,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(FXScrollArea::onClipboardRequest(sender,sel,ptr)) return 1;
  if(event->target==stringType || event->target==textType || event->target==utf8Type || event->target==utf16Type){
    setDNDData(FROM_CLIPBOARD,event->target,clipped);
    return 1;
    }
  return 0;
  }

/*******************************************************************************/
