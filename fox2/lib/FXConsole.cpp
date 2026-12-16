/********************************************************************************
*                                                                               *
*                         C o n s o l e   W i d g e t                           *
*                                                                               *
*********************************************************************************
* Copyright (C) 2006,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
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
#include <new>
#include <algorithm>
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
#include "FXRex.h"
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
#include "FXConsole.h"


/*
  To do:
*/

#define TOPIC_CONSTRUCT 1000
#define TOPIC_CREATION  1001
#define TOPIC_DETAIL    1002

using namespace FX;

/*******************************************************************************/

namespace FX {

static FXbool isConsoleWordByte(FXuchar ch){
  return (ch>='0' && ch<='9') || (ch>='A' && ch<='Z') || (ch>='a' && ch<='z') || ch=='_';
  }


FXDEFMAP(FXConsole) FXConsoleMap[]={
  FXMAPFUNC(SEL_PAINT,0,FXConsole::onPaint),
  FXMAPFUNC(SEL_MOTION,0,FXConsole::onMotion),
  FXMAPFUNC(SEL_LEFTBUTTONPRESS,0,FXConsole::onLeftBtnPress),
  FXMAPFUNC(SEL_LEFTBUTTONRELEASE,0,FXConsole::onLeftBtnRelease),
  FXMAPFUNC(SEL_KEYPRESS,0,FXConsole::onKeyPress),
  FXMAPFUNC(SEL_SELECTION_REQUEST,0,FXConsole::onSelectionRequest),
  FXMAPFUNC(SEL_SELECTION_LOST,0,FXConsole::onSelectionLost),
  FXMAPFUNC(SEL_CLIPBOARD_LOST,0,FXConsole::onClipboardLost),
  FXMAPFUNC(SEL_CLIPBOARD_REQUEST,0,FXConsole::onClipboardRequest),
  FXMAPFUNC(SEL_COMMAND,FXConsole::ID_XXX,FXConsole::onXXX),
  FXMAPFUNC(SEL_COMMAND,FXScrollArea::ID_VSCROLLED,FXConsole::onVScrollerChanged),
  FXMAPFUNC(SEL_CHANGED,FXScrollArea::ID_VSCROLLED,FXConsole::onVScrollerDragged),
  FXMAPFUNC(SEL_MOUSEWHEEL,0,FXConsole::onMouseWheel),
  };


// Object implementation
FXIMPLEMENT(FXConsole,FXScrollArea,FXConsoleMap,ARRAYNUMBER(FXConsoleMap))


// Construct empty bounded console storage
FXConsoleBuffer::FXConsoleBuffer():contents(10000),styles(10000),capacity(10000),first(0),count(0),lineopen(false){
  }


// Start a new line, evicting the oldest line when the buffer is full
FXint FXConsoleBuffer::beginLine(){
  FXint index;
  if(count<capacity){
    index=(first+count)%capacity;
    count++;
    }
  else{
    index=first;
    first=(first+1)%capacity;
    }
  contents[index].length(0);
  styles[index].length(0);
  lineopen=true;
  return index;
  }


// Change maximum number of retained lines, preserving the newest lines
void FXConsoleBuffer::setHistoryLines(FXint lines){
  if(lines<1) lines=1;
  if(capacity==lines) return;
  FXint keep=FXMIN(count,lines);
  FXStringBuffer newcontents(lines);
  FXStringBuffer newstyles(lines);
  FXint skip=count-keep;
  for(FXint i=0; i<keep; i++){
    FXint index=(first+skip+i)%capacity;
    newcontents[i]=contents[index];
    newstyles[i]=styles[index];
    }
  contents=newcontents;
  styles=newstyles;
  capacity=lines;
  first=0;
  count=keep;
  }


// Append text and split it into logical lines
void FXConsoleBuffer::appendText(const FXString& text,FXuint style){
  FXuint value=style&0xFF;
  for(FXint i=0; i<text.length(); i++){
    FXchar ch=text[i];
    if(ch=='\n'){
      if(!lineopen) beginLine();
      lineopen=false;
      continue;
      }
    FXint index=lineopen ? (first+count-1)%capacity : beginLine();
    contents[index]+=ch;
    styles[index]+=(FXchar)value;
    }
  }


// Append a line and close it without creating an empty trailing line
void FXConsoleBuffer::appendLine(const FXString& text,FXuint style){
  if(text.empty()){
    if(!lineopen) beginLine();
    lineopen=false;
    return;
    }
  appendText(text,style);
  lineopen=false;
  }


// Append text with a per-byte style index
void FXConsoleBuffer::appendStyled(const FXString& text,const FXuint* values){
  for(FXint i=0; i<text.length(); i++){
    FXchar ch=text[i];
    if(ch=='\n'){
      if(!lineopen) beginLine();
      lineopen=false;
      continue;
      }
    FXint index=lineopen ? (first+count-1)%capacity : beginLine();
    contents[index]+=ch;
    styles[index]+=(FXchar)(values ? values[i]&0xFF : 0);
    }
  }


// Clear all retained lines
void FXConsoleBuffer::clear(){
  for(FXint i=0; i<capacity; i++){
    contents[i].length(0);
    styles[i].length(0);
    }
  first=0;
  count=0;
  lineopen=false;
  }


// Return logical line by index
const FXString& FXConsoleBuffer::line(FXint lineindex) const {
  static const FXString empty;
  if(lineindex<0 || lineindex>=count) return empty;
  return contents[(first+lineindex)%capacity];
  }


// Return logical line by index
FXString FXConsoleBuffer::getLineText(FXint lineindex) const {
  return line(lineindex);
  }


// Extract a half-open range over logical lines
FXString FXConsoleBuffer::getRange(FXint startline,FXint startbyte,FXint endline,FXint endbyte) const {
  if(startline<0) startline=0;
  if(endline>=count) endline=count-1;
  if(startline>=count || endline<0) return FXString::null;
  if(startline>endline || (startline==endline && startbyte>endbyte)){
    FXint line=startline;
    FXint byte=startbyte;
    startline=endline;
    startbyte=endbyte;
    endline=line;
    endbyte=byte;
    }
  FXString result;
  for(FXint i=startline; i<=endline; i++){
    const FXString& text=this->line(i);
    FXint begin=i==startline ? FXCLAMP(startbyte,0,text.length()) : 0;
    FXint finish=i==endline ? FXCLAMP(endbyte,0,text.length()) : text.length();
    if(begin<finish) result+=text.mid(begin,finish-begin);
    if(i<endline) result+='\n';
    }
  return result;
  }


// Find all non-empty matches in the flattened retained text
void FXConsoleBuffer::findAll(const FXString& pattern,FXuint flags,std::vector<FXConsoleMatch>& matches) const {
  matches.clear();
  if(pattern.empty() || count==0) return;
  FXString text;
  std::vector<FXint> linestarts;
  linestarts.reserve(count);
  for(FXint i=0; i<count; i++){
    linestarts.push_back(text.length());
    text+=line(i);
    if(i+1<count) text+='\n';
    }
  FXint mode=FXRex::Normal;
  if(flags&SEARCH_WORDS) mode|=FXRex::Words;
  if(flags&SEARCH_PREFIX) mode|=FXRex::WordBeg;
  if(flags&SEARCH_SUFFIX) mode|=FXRex::WordEnd;
  if(flags&SEARCH_IGNORECASE) mode|=FXRex::IgnoreCase;
  if(!(flags&SEARCH_REGEX)) mode|=FXRex::Verbatim;
  FXRex expression;
  if(expression.parse(pattern,mode)!=FXRex::ErrOK) return;
  FXint from=0;
  FXint beg[1];
  FXint end[1];
  while(from<=text.length()){
    FXint found=expression.search(text,from,text.length(),FXRex::Normal,beg,end,1);
    if(found<0) break;
    if(end[0]>beg[0]){
      auto locate=[&](FXint pos,FXint& lineindex,FXint& byte){
        pos=FXCLAMP(pos,0,text.length());
        lineindex=0;
        while(lineindex+1<count && linestarts[lineindex+1]<=pos) lineindex++;
        byte=FXCLAMP(pos-linestarts[lineindex],0,line(lineindex).length());
        };
      FXConsoleMatch match;
      match.startpos=beg[0];
      match.endpos=end[0];
      locate(match.startpos,match.startline,match.startbyte);
      locate(match.endpos,match.endline,match.endbyte);
      matches.push_back(match);
      }
    FXint next=end[0]>beg[0] ? end[0] : found+1;
    if(next<=from) next=from+1;
    from=next;
    }
  }


// Return style for byte in logical line
FXuint FXConsoleBuffer::getStyle(FXint lineindex,FXint byte) const {
  if(lineindex<0 || lineindex>=count) return 0;
  const FXString& text=contents[(first+lineindex)%capacity];
  if(byte<0 || byte>=text.length()) return 0;
  return (FXuchar)styles[(first+lineindex)%capacity][byte];
  }


// Deserialization
FXConsole::FXConsole(){
  flags|=FLAG_ENABLED|FLAG_DROPTARGET;
  font=nullptr;
  backbuffer=nullptr;
  margintop=0;
  marginbottom=0;
  marginleft=0;
  marginright=0;
  historylines=10000;
  visiblelines=0;
  topline=0;
  vrows=0;
  vcols=0;
  textColor=0;
  selbackColor=0;
  seltextColor=0;
  cursorColor=0;
  contentwidth=1;
  contentheight=0;
  layoutwidth=0;
  selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
  anchorline=anchorbyte=-1;
  mousemode=0;
  findindex=-1;
  findbackColor=FXRGB(255,255,0);
  findtextColor=FXRGB(0,0,0);
  findflags=0;
  clipped.clear();
  autoscroll=true;
  scrollpending=false;
  }


// Construct and init
FXConsole::FXConsole(FXComposite *p,FXObject* tgt,FXSelector sel,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb):FXScrollArea(p,opts,x,y,w,h){
  flags|=FLAG_ENABLED|FLAG_DROPTARGET;
  defaultCursor=getApp()->getDefaultCursor(DEF_TEXT_CURSOR);
  dragCursor=getApp()->getDefaultCursor(DEF_TEXT_CURSOR);
  font=getApp()->getRoleFont(FONT_MONO);
  backbuffer=nullptr;
  textColor=getApp()->getForeColor();
  selbackColor=getApp()->getSelbackColor();
  seltextColor=getApp()->getSelforeColor();
  cursorColor=getApp()->getForeColor();
  target=tgt;
  message=sel;
  margintop=pt;
  marginbottom=pb;
  marginleft=pl;
  marginright=pr;
  historylines=10000;
  visiblelines=1;
  topline=0;
  contentwidth=marginleft+marginright+1;
  contentheight=margintop+marginbottom;
  layoutwidth=0;
  selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
  anchorline=anchorbyte=-1;
  mousemode=0;
  findindex=-1;
  findbackColor=FXRGB(255,255,0);
  findtextColor=FXRGB(0,0,0);
  findflags=0;
  clipped.clear();
  vrows=0;
  vcols=0;
  autoscroll=true;
  scrollpending=false;
  }


// Create window
void FXConsole::create(){
  FXScrollArea::create();
  font->create();
  recalc();
  }


// Detach window
void FXConsole::detach(){
  FXScrollArea::detach();
  font->detach();
  if(backbuffer) backbuffer->detach();
  }


// If window can have focus
FXbool FXConsole::canFocus() const {
  return true;
  }


// Get default width
FXint FXConsole::getDefaultWidth(){
  return 0<vcols ? marginleft+marginright+vcols*font->getTextWidth("8",1) : FXScrollArea::getDefaultWidth();
  }


// Get default height
FXint FXConsole::getDefaultHeight(){
  return 0<vrows ? margintop+marginbottom+vrows*font->getFontHeight() : FXScrollArea::getDefaultHeight();
  }


// Move content
void FXConsole::moveContents(FXint x,FXint y){
  pos_x=x;
  pos_y=y;
  // The viewport is composed off-screen on every paint, so repainting it entirely
  // is simpler and safer than blitting window pixels and patching the exposed strip
  update(0,0,getVisibleWidth(),getVisibleHeight());
  }


// Determine minimum content width of scroll area
FXint FXConsole::getContentWidth(){
  return contentwidth;
  }


// Determine minimum content height of scroll area
FXint FXConsole::getContentHeight(){
  return contentheight;
  }


// Recalculate layout
void FXConsole::layout(){
  FXint hh=font->getFontHeight();

  // Number of visible lines has changed
  visiblelines=(height-margintop-marginbottom+hh-1)/hh;
  if(visiblelines<1) visiblelines=1;

  FXTRACE(TOPIC_DETAIL,"visiblelines=%d historylines=%d lines=%d hh=%d space=%d\n",visiblelines,historylines,buffer.getNumLines(),hh,height-margintop-marginbottom);

  // Build row layout using the current viewport, then converge after scrollbar placement
  for(FXint pass=0; pass<3; pass++){
    FXint available=0;
    if(options&CONSOLE_WRAPLINES) available=FXMAX(1,getVisibleWidth()-marginleft-marginright);
    rebuildRows(available);
    placeScrollBars(width,height);
    vertical->setLine(hh);
    horizontal->setLine(font->getTextWidth("8",1));
    if(!(options&CONSOLE_WRAPLINES)) break;
    FXint actual=FXMAX(1,getVisibleWidth()-marginleft-marginright);
    if(actual==layoutwidth) break;
    }

  // Keep the viewport at the end when following is enabled
  if(scrollpending || autoscroll){
    FXint bottom=FXMAX(0,getContentHeight()-getVisibleHeight());
    setPosition(pos_x,-bottom);
    }
  scrollpending=false;

  // The rows may have changed without the scroll position moving, and a repaint
  // requested before this layout would have drawn the old rows
  update(0,0,getVisibleWidth(),getVisibleHeight());

  // No more dirty
  flags&=~FLAG_DIRTY;
  }


// Character width
FXint FXConsole::charWidth(FXwchar ch,FXint col) const {
  if(ch<' '){
    if(ch!='\t'){
      return font->getCharWidth('#');
      }
    return font->getCharWidth(' ')*(8-col%8);
    }
  return font->getCharWidth(ch);
  }


// Measure a complete logical line
FXint FXConsole::lineWidth(const FXString& text) const {
  FXint totalwidth=0;
  FXint col=0;
  for(FXint pos=0; pos<text.length(); pos=text.inc(pos),col++) totalwidth+=charWidth(text.wc(pos),col);
  return totalwidth;
  }


// Rebuild the visual row map and content dimensions
void FXConsole::rebuildRows(FXint availableWidth){
  rows.clear();
  contentwidth=marginleft+marginright+1;
  layoutwidth=availableWidth;
  FXint maxwidth=0;
  for(FXint lineindex=0; lineindex<buffer.getNumLines(); lineindex++){
    const FXString& text=buffer.line(lineindex);
    if(!(options&CONSOLE_WRAPLINES)){
      FXint w=lineWidth(text);
      rows.push_back({lineindex,0,text.length(),w});
      maxwidth=FXMAX(maxwidth,w);
      continue;
      }
    FXint start=0;
    FXint pos=0;
    FXint col=0;
    FXint rowwidth=0;
    if(text.empty()) rows.push_back({lineindex,0,0,0});
    while(pos<text.length()){
      FXint cw=charWidth(text.wc(pos),col);
      if(rowwidth>0 && rowwidth+cw>availableWidth){
        rows.push_back({lineindex,start,pos,rowwidth});
        maxwidth=FXMAX(maxwidth,rowwidth);
        start=pos;
        rowwidth=0;
        col=0;
        continue;
        }
      rowwidth+=cw;
      pos=text.inc(pos);
      col++;
      }
    if(start<text.length()){
      rows.push_back({lineindex,start,text.length(),rowwidth});
      maxwidth=FXMAX(maxwidth,rowwidth);
      }
    }
  if(!(options&CONSOLE_WRAPLINES)) contentwidth=marginleft+marginright+maxwidth;
  // Content is exactly its rows; the scroll area pads it to the viewport size, so
  // following the end of a short text keeps it at the top instead of shifted up
  contentheight=margintop+marginbottom+font->getFontHeight()*(FXint)rows.size();
  }


// Re-evaluate auto-scroll after user scrolling
void FXConsole::updateAutoScrollFromPosition(){
  FXint bottom=FXMAX(0,getContentHeight()-getVisibleHeight());
  autoscroll=(-getContentY()>=bottom);
  }


// Test whether a byte lies in the current half-open selection
FXbool FXConsole::isSelected(FXint lineindex,FXint byte) const {
  if(selectstartline<0 || selectendline<0) return false;
  FXint sl=selectstartline, sb=selectstartbyte, el=selectendline, eb=selectendbyte;
  if(sl>el || (sl==el && sb>eb)){ swap(sl,el); swap(sb,eb); }
  return (lineindex>sl || (lineindex==sl && byte>=sb)) &&
         (lineindex<el || (lineindex==el && byte<eb));
  }


// Rebuild all cached search matches after text or pattern changes
void FXConsole::refreshFindMatches(){
  findmatches.clear();
  findlineoffsets.clear();
  findindex=-1;
  if(findpattern.empty()) return;
  findlineoffsets.reserve(buffer.getNumLines());
  FXint offset=0;
  for(FXint lineindex=0; lineindex<buffer.getNumLines(); lineindex++){
    findlineoffsets.push_back(offset);
    offset+=buffer.line(lineindex).length();
    if(lineindex+1<buffer.getNumLines()) offset++;
    }
  buffer.findAll(findpattern,findflags,findmatches);
  }


// Test if a byte is within any search match
FXbool FXConsole::isFindHighlighted(FXint lineindex,FXint byte) const {
  if(lineindex<0 || lineindex>=(FXint)findlineoffsets.size() || findmatches.empty()) return false;
  FXint pos=findlineoffsets[lineindex]+byte;
  auto match=std::upper_bound(findmatches.begin(),findmatches.end(),pos,
    [](FXint value,const FXConsoleMatch& item){ return value<item.startpos; });
  if(match==findmatches.begin()) return false;
  --match;
  return match->startpos<=pos && pos<match->endpos;
  }


// Scroll the selected match into the visible viewport
void FXConsole::revealFindMatch(FXint index){
  if(index<0 || index>=(FXint)findmatches.size()) return;
  const FXConsoleMatch& match=findmatches[index];
  FXint rowindex=-1;
  for(FXint i=0; i<(FXint)rows.size(); i++){
    const VisualRow& row=rows[i];
    if(row.line==match.startline && match.startbyte>=row.start && match.startbyte<=row.end){
      rowindex=i;
      break;
      }
    }
  if(rowindex<0) return;
  autoscroll=false;
  FXint rowheight=FXMAX(1,font->getFontHeight());
  FXint top=-getContentY();
  FXint rowtop=margintop+rowindex*rowheight;
  FXint visible=getVisibleHeight()-margintop-marginbottom;
  if(rowtop<top) top=rowtop;
  else if(rowtop+rowheight>top+visible) top=rowtop+rowheight-visible;
  FXint bottom=FXMAX(0,getContentHeight()-getVisibleHeight());
  top=FXCLAMP(top,0,bottom);
  setPosition(pos_x,-top);
  update();
  }


// Set or extend selection endpoint
void FXConsole::setSelection(FXint lineindex,FXint byte,FXbool extend){
  if(buffer.getNumLines()==0){
    selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
    if(hasSelection()) releaseSelection();
    update();
    return;
    }
  lineindex=FXCLAMP(lineindex,0,buffer.getNumLines()-1);
  byte=FXCLAMP(byte,0,buffer.line(lineindex).length());
  if(!extend || selectstartline<0){
    selectstartline=lineindex;
    selectstartbyte=byte;
    }
  selectendline=lineindex;
  selectendbyte=byte;
  if(selectstartline!=selectendline || selectstartbyte!=selectendbyte){
    FXDragType types[4]={stringType,textType,utf8Type,utf16Type};
    if(!hasSelection()) acquireSelection(types,ARRAYNUMBER(types));
    }
  else if(hasSelection()) releaseSelection();
  update();
  }


// Select the word around a byte position
void FXConsole::setWordSelection(FXint lineindex,FXint byte){
  if(lineindex<0 || lineindex>=buffer.getNumLines()) return;
  const FXString& text=buffer.line(lineindex);
  byte=FXCLAMP(byte,0,FXMAX(0,text.length()-1));
  FXint start=byte;
  FXint end=byte;
  FXbool word=text.length()>0 && isConsoleWordByte((FXuchar)text[byte]);
  while(start>0){
    FXuchar ch=(FXuchar)text[start-1];
    FXbool same=word ? isConsoleWordByte(ch) : ch==' ';
    if(!same) break;
    start--;
    }
  while(end<text.length()){
    FXuchar ch=(FXuchar)text[end];
    FXbool same=word ? isConsoleWordByte(ch) : ch==' ';
    if(!same) break;
    end++;
    }
  if(!word && start==end && end<text.length()) end=text.inc(end);
  selectstartline=selectendline=lineindex;
  selectstartbyte=start;
  selectendbyte=end;
  if(selectstartbyte!=selectendbyte){
    FXDragType types[4]={stringType,textType,utf8Type,utf16Type};
    if(!hasSelection()) acquireSelection(types,ARRAYNUMBER(types));
    }
  else if(hasSelection()) releaseSelection();
  anchorline=lineindex;
  anchorbyte=start;
  update();
  }


// Select a complete logical line
void FXConsole::setLineSelection(FXint lineindex){
  if(lineindex<0 || lineindex>=buffer.getNumLines()) return;
  selectstartline=selectendline=lineindex;
  selectstartbyte=0;
  selectendbyte=buffer.line(lineindex).length();
  if(selectstartline!=selectendline || selectstartbyte!=selectendbyte){
    FXDragType types[4]={stringType,textType,utf8Type,utf16Type};
    if(!hasSelection()) acquireSelection(types,ARRAYNUMBER(types));
    }
  else if(hasSelection()) releaseSelection();
  anchorline=lineindex;
  anchorbyte=0;
  update();
  }


// Map window coordinates to a logical line and byte offset
FXint FXConsole::positionAt(FXint x,FXint y,FXint& lineindex) const {
  if(rows.empty()){
    lineindex=-1;
    return 0;
    }
  FXint row=(y-pos_y-margintop)/FXMAX(1,font->getFontHeight());
  row=FXCLAMP(row,0,(FXint)rows.size()-1);
  const VisualRow& visualrow=rows[row];
  lineindex=visualrow.line;
  const FXString& text=buffer.line(lineindex);
  FXint col=0;
  FXint pixeloffset=x-(pos_x+marginleft);
  FXint pixelwidth=0;
  if(pixeloffset<=0) return visualrow.start;
  for(FXint pos=visualrow.start; pos<visualrow.end; pos=text.inc(pos),col++){
    FXint cw=charWidth(text.wc(pos),col);
    if(pixeloffset<pixelwidth+cw/2) return pos;
    pixelwidth+=cw;
    if(pixeloffset<pixelwidth) return text.inc(pos);
    }
  return visualrow.end;
  }


// Return currently selected text
FXString FXConsole::getSelectedText() const {
  if(selectstartline<0 || selectendline<0) return FXString::null;
  return buffer.getRange(selectstartline,selectstartbyte,selectendline,selectendbyte);
  }


// Select all buffered text
void FXConsole::selectAll(){
  if(buffer.getNumLines()==0){
    selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
    if(hasSelection()) releaseSelection();
    update();
    return;
    }
  selectstartline=0;
  selectstartbyte=0;
  selectendline=buffer.getNumLines()-1;
  selectendbyte=buffer.line(selectendline).length();
  if(!getSelectedText().empty()){
    FXDragType types[4]={stringType,textType,utf8Type,utf16Type};
    if(!hasSelection()) acquireSelection(types,ARRAYNUMBER(types));
    }
  update();
  }


// Acquire clipboard ownership for selected text
FXbool FXConsole::copySelection(){
  FXString text=getSelectedText();
  if(text.empty()) return false;
  FXDragType types[4]={stringType,textType,utf8Type,utf16Type};
  if(!acquireClipboard(types,ARRAYNUMBER(types))) return false;
  clipped=text;
  return true;
  }


// Public copy command
FXbool FXConsole::copy(){
  return copySelection();
  }


// Set search pattern and update highlights throughout retained text
void FXConsole::setFindPattern(const FXString& pattern,FXuint searchflags){
  findpattern=pattern;
  findflags=searchflags;
  refreshFindMatches();
  update();
  }


// Navigate to the next search match
FXbool FXConsole::findNext(){
  if(findmatches.empty()) return false;
  findindex=(findindex+1)%(FXint)findmatches.size();
  revealFindMatch(findindex);
  return true;
  }


// Navigate to the previous search match
FXbool FXConsole::findPrev(){
  if(findmatches.empty()) return false;
  findindex=findindex<0 ? (FXint)findmatches.size()-1 : (findindex+(FXint)findmatches.size()-1)%(FXint)findmatches.size();
  revealFindMatch(findindex);
  return true;
  }


// Pressed left mouse button
long FXConsole::onLeftBtnPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(!isEnabled()) return 0;
  handle(this,FXSEL(SEL_FOCUS_SELF,0),ptr);
  grab();
  FXint lineindex=-1;
  FXint byte=positionAt(event->win_x,event->win_y,lineindex);
  if(lineindex<0){ ungrab(); return 1; }
  if(event->click_count>=3){
    mousemode=3;
    setLineSelection(lineindex);
    }
  else if(event->click_count==2){
    mousemode=2;
    setWordSelection(lineindex,byte);
    }
  else{
    mousemode=1;
    anchorline=lineindex;
    anchorbyte=byte;
    if(event->state&SHIFTMASK) setSelection(lineindex,byte,true);
    else setSelection(lineindex,byte,false);
    }
  return 1;
  }


// Released left mouse button
long FXConsole::onLeftBtnRelease(FXObject*,FXSelector,void*){
  if(!isEnabled()) return 0;
  ungrab();
  mousemode=0;
  return 1;
  }


// Drag selection with the mouse
long FXConsole::onMotion(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(mousemode==0) return 0;
  FXint lineindex=-1;
  FXint byte=positionAt(event->win_x,event->win_y,lineindex);
  if(lineindex<0){ ungrab(); return 1; }
  if(mousemode==1) setSelection(lineindex,byte,true);
  else if(mousemode==2){
    const FXString& text=buffer.line(lineindex);
    FXint start=FXCLAMP(byte,0,FXMAX(0,text.length()-1));
    FXint end=start;
    FXuchar ch=text.empty() ? 0 : (FXuchar)text[start];
    FXbool word=isConsoleWordByte(ch);
    while(start>0){
      FXuchar before=(FXuchar)text[start-1];
      FXbool same=word ? isConsoleWordByte(before) : before==' ';
      if(!same) break;
      start--;
      }
    while(end<text.length()){
      FXuchar after=(FXuchar)text[end];
      FXbool same=word ? isConsoleWordByte(after) : after==' ';
      if(!same) break;
      end++;
      }
    if(!word && start==end && end<text.length()) end=text.inc(end);
    selectstartline=anchorline;
    selectstartbyte=anchorbyte;
    selectendline=lineindex;
    selectendbyte=end;
    if(selectstartline!=selectendline || selectstartbyte!=selectendbyte){
      FXDragType types[4]={stringType,textType,utf8Type,utf16Type};
      if(!hasSelection()) acquireSelection(types,ARRAYNUMBER(types));
      }
    update();
    }
  else{
    selectstartline=anchorline;
    selectstartbyte=0;
    selectendline=lineindex;
    selectendbyte=buffer.line(lineindex).length();
    if(selectstartline!=selectendline || selectstartbyte!=selectendbyte){
      FXDragType types[4]={stringType,textType,utf8Type,utf16Type};
      if(!hasSelection()) acquireSelection(types,ARRAYNUMBER(types));
      }
    update();
    }
  return 1;
  }


// Keyboard shortcuts for selection and copy
long FXConsole::onKeyPress(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(target && target->tryHandle(this,FXSEL(SEL_KEYPRESS,message),ptr)) return 1;
  if((event->state&CONTROLMASK) && event->code==KEY_a){
    selectAll();
    return 1;
    }
  if((event->state&CONTROLMASK) && event->code==KEY_c){
    copySelection();
    return 1;
    }
  return 0;
  }


// Clipboard ownership lost
long FXConsole::onClipboardLost(FXObject* sender,FXSelector sel,void* ptr){
  FXScrollArea::onClipboardLost(sender,sel,ptr);
  clipped.clear();
  return 1;
  }


// Clear the primary selection when another window takes ownership
long FXConsole::onSelectionLost(FXObject* sender,FXSelector sel,void* ptr){
  FXScrollArea::onSelectionLost(sender,sel,ptr);
  selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
  update();
  return 1;
  }


// Provide primary-selection text on request
long FXConsole::onSelectionRequest(FXObject* sender,FXSelector sel,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(FXScrollArea::onSelectionRequest(sender,sel,ptr)) return 1;
  if(event->target==stringType || event->target==textType || event->target==utf8Type || event->target==utf16Type){
    setDNDData(FROM_SELECTION,event->target,getSelectedText());
    return 1;
    }
  return 0;
  }


// Provide clipboard text on request
long FXConsole::onClipboardRequest(FXObject* sender,FXSelector sel,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(FXScrollArea::onClipboardRequest(sender,sel,ptr)) return 1;
  if(event->target==stringType || event->target==textType || event->target==utf8Type || event->target==utf16Type){
    FXString text=clipped;
#if defined(WIN32)
    unixToDos(text);
#endif
    setDNDData(FROM_CLIPBOARD,event->target,text);
    return 1;
    }
  return 0;
  }


// Determine style
FXuint FXConsole::styleOf(FXint line,FXint p) const {
  FXuint s=0;
  FXchar ch;

  // Selected part of text
  if(isSelected(line,p)) s|=STYLE_SELECTED;

  // Search matches; the one navigated to is drawn like a selection
  if(isFindHighlighted(line,p)){
    s|=STYLE_HILITE;
    if(0<=findindex && findindex<(FXint)findmatches.size() && line<(FXint)findlineoffsets.size()){
      FXint pos=findlineoffsets[line]+p;
      if(findmatches[findindex].startpos<=pos && pos<findmatches[findindex].endpos) s|=STYLE_SELECTED;
      }
    }

  // Current active line
//  if((row==cursorrow)&&(options&TEXT_SHOWACTIVE)) s|=STYLE_ACTIVE;

  // Blank part of line
  const FXString& text=buffer.line(line);
  if(p>=text.length()) return s;

  // Special style for control characters
  ch=text[p];

  // Get value from style buffer
  s|=buffer.getStyle(line,p);

  // Whitespace has no glyph but still fills a styled background
  if(ch=='\t' || ch==' ') return s|STYLE_TEXT;

  // Newlines are stored as line boundaries, not as characters
  if(ch=='\n') return s;

  // Get special style for control codes
  if((FXuchar)ch < ' ') return s|STYLE_CONTROL|STYLE_TEXT;

  return s|STYLE_TEXT;
  }


// Draw fragment of text in given style
void FXConsole::drawTextFragment(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,const FXchar *text,FXint n,FXuint sty) const {
  FXuint index=sty&STYLE_MASK;
  FXuint usedstyle=sty;
  FXColor fore=0;
  FXColor back=0;
  if(index && index<=styletable.no()){
    const FXHiliteStyle& entry=styletable[index-1];
    usedstyle=entry.style;
    if(sty&STYLE_SELECTED){ back=entry.selectBackColor; fore=entry.selectForeColor; }
    else if(sty&STYLE_HILITE){ back=entry.hiliteBackColor; fore=entry.hiliteForeColor; }
    else if(sty&STYLE_ACTIVE) back=entry.activeBackColor;
    else back=entry.normalBackColor;
    if(!fore) fore=entry.normalForeColor;
    }
  if(!back){
    if(sty&STYLE_SELECTED) back=selbackColor;
    else if(sty&STYLE_HILITE) back=findbackColor;
    else back=backColor;
    }
  if(!fore){
    if(sty&STYLE_SELECTED) fore=seltextColor;
    else if(sty&STYLE_HILITE) fore=findtextColor;
    if(!fore) fore=textColor;
    }
  dc.setForeground(back);
  if(0<w && 0<h) dc.fillRectangle(x,y,w,h);
  dc.setForeground(fore);
  y+=font->getFontAscent();
  dc.drawText(x,y,text,n);
  if(usedstyle&FXText::STYLE_BOLD) dc.drawText(x+1,y,text,n);
  if(usedstyle&FXText::STYLE_UNDERLINE) dc.fillRectangle(x,y+1,w,1);
  if(usedstyle&FXText::STYLE_STRIKEOUT) dc.fillRectangle(x,y-font->getFontAscent()/2,w,1);
  }


// Draw text line with correct style
void FXConsole::drawTextLine(FXDCWindow& dc,FXint line,FXint left,FXint right) const {
  if(line<0 || line>=(FXint)rows.size()) return;
  const VisualRow& row=rows[line];
  const FXString& text=buffer.line(row.line);
  FXint edge=pos_x+marginleft;
  FXint h=font->getFontHeight();
  FXint y=pos_y+margintop+line*h;
  FXint x=0;
  FXint w=0;
  FXint start=row.start;
  FXint end=row.end;
  FXuint curstyle;
  FXuint newstyle;
  FXint cw,sp,ep,sc,ec;

  // Skip columns left of the viewport when horizontal scrolling is enabled
  for(sp=sc=start; sp<end; sp=text.inc(sp),sc++){
    cw=charWidth(text.wc(sp),sc-start);
    if(x+edge+cw>=left) break;
    x+=cw;
    }

  // First style to display
  curstyle=styleOf(row.line,sp);

  // Draw until we hit the end or the right edge
  for(ep=sp,ec=sc; ep<end; ep=text.inc(ep),ec++){
    newstyle=styleOf(row.line,ep);
    if(newstyle!=curstyle){
      if(curstyle&STYLE_TEXT) drawTextFragment(dc,edge+x,y,w,h,&text[sp],ep-sp,curstyle);
      curstyle=newstyle;
      sp=ep;
      x+=w;
      w=0;
      }
    cw=charWidth(text.wc(ep),ec-start);
    if(x+edge+w>=right) break;
    w+=cw;
    }

  // Draw unfinished fragment
  if(curstyle&STYLE_TEXT) drawTextFragment(dc,edge+x,y,w,h,&text[sp],ep-sp,curstyle);
  x+=w;

  // Fill any left-overs outside of text
  if(x+edge<right){
    curstyle=styleOf(row.line,ep);
    }
  }


// Repaint lines of text
void FXConsole::drawContents(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h) const {
  FXint hh=font->getFontHeight();
  FXint yy=pos_y+margintop;
  FXint tl=(y-yy)/hh;
  FXint bl=(y+h-yy)/hh;
  FXint ln;
  if(tl<0) tl=0;
  if(bl>=(FXint)rows.size()) bl=(FXint)rows.size()-1;
  FXTRACE(TOPIC_DETAIL,"tl=%d bl=%d\n",tl,bl);
  for(ln=tl; ln<=bl; ln++){
    drawTextLine(dc,ln,x,x+w);
    }
  }


// Draw the text
long FXConsole::onPaint(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;

  // Rows still describe the text before the latest appends; once the history is full
  // each append drops the oldest line, so painting them would show every line one
  // row off for a frame. Bring them up to date first.
  if(flags&FLAG_DIRTY) layout();

  // Viewport
  FXint vw=getVisibleWidth();
  FXint vh=getVisibleHeight();

  // Nothing to compose
  if(vw<=0 || vh<=0){
    FXDCWindow dc(this,event);
    dc.setForeground(backColor);
    dc.fillRectangle(event->rect.x,event->rect.y,event->rect.w,event->rect.h);
    return 1;
    }

  // Off-screen image covering the viewport
  if(!backbuffer){
    backbuffer=new FXImage(getApp(),nullptr,IMAGE_OPAQUE,vw,vh);
    backbuffer->create();
    }
  else if(backbuffer->getWidth()!=vw || backbuffer->getHeight()!=vh){
    backbuffer->resize(vw,vh);
    }

  // Compose the whole viewport off-screen so the window never shows a cleared state
  {
    FXDCWindow bdc(backbuffer);
    bdc.setFont(font);
    bdc.setForeground(backColor);
    bdc.fillRectangle(0,0,vw,vh);
    bdc.setClipRectangle(marginleft,margintop,vw-marginright-marginleft,vh-margintop-marginbottom);
    drawContents(bdc,0,0,vw,vh);
    }

  // Copy to the window in one step
  FXDCWindow dc(this,event);
  getApp()->syncPresent();
  dc.drawImage(backbuffer,0,0);
  return 1;
  }


// Draw the text
long FXConsole::onXXX(FXObject*,FXSelector,void*){
  return 1;
  }


// Vertical scrollbar moved
long FXConsole::onVScrollerChanged(FXObject* sender,FXSelector sel,void* ptr){
  FXScrollArea::onVScrollerChanged(sender,sel,ptr);
  updateAutoScrollFromPosition();
  return 1;
  }


// Vertical scrollbar dragged
long FXConsole::onVScrollerDragged(FXObject* sender,FXSelector sel,void* ptr){
  FXScrollArea::onVScrollerDragged(sender,sel,ptr);
  updateAutoScrollFromPosition();
  return 1;
  }


// Mouse wheel moved the viewport
long FXConsole::onMouseWheel(FXObject* sender,FXSelector sel,void* ptr){
  long result=FXScrollArea::onMouseWheel(sender,sel,ptr);
  updateAutoScrollFromPosition();
  return result;
  }


// Change top margin
void FXConsole::setMarginTop(FXint mt){
  if(margintop!=mt){
    margintop=mt;
    recalc();
    update();
    }
  }


// Change bottom margin
void FXConsole::setMarginBottom(FXint mb){
  if(marginbottom!=mb){
    marginbottom=mb;
    recalc();
    update();
    }
  }


// Change left margin
void FXConsole::setMarginLeft(FXint ml){
  if(marginleft!=ml){
    marginleft=ml;
    recalc();
    update();
    }
  }


// Change right margin
void FXConsole::setMarginRight(FXint mr){
  if(marginright!=mr){
    marginright=mr;
    recalc();
    update();
    }
  }


// Change history lines
void FXConsole::setHistoryLines(FXint hl){
  if(hl<1) hl=1;
  if(historylines!=hl){
    selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
    if(hasSelection()) releaseSelection();
    historylines=hl;
    buffer.setHistoryLines(hl);
    refreshFindMatches();
    recalc();
    update();
    }
  }


// Append text
void FXConsole::appendText(const FXString& text,FXuint sty){
  FXint oldcount=buffer.getNumLines();
  buffer.appendText(text,sty);
  if(oldcount>=historylines && !text.empty()){
    selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
    if(hasSelection()) releaseSelection();
    }
  refreshFindMatches();
  recalc();
  update();
  }


// Append line
void FXConsole::appendLine(const FXString& text,FXuint sty){
  FXint oldcount=buffer.getNumLines();
  buffer.appendLine(text,sty);
  if(oldcount>=historylines){
    selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
    if(hasSelection()) releaseSelection();
    }
  refreshFindMatches();
  recalc();
  update();
  }


// Append styled text
void FXConsole::appendStyled(const FXString& text,const FXuint* styles){
  FXint oldcount=buffer.getNumLines();
  buffer.appendStyled(text,styles);
  if(oldcount>=historylines && !text.empty()){
    selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
    if(hasSelection()) releaseSelection();
    }
  refreshFindMatches();
  recalc();
  update();
  }


// Clear text
void FXConsole::clearText(){
  selectstartline=selectstartbyte=selectendline=selectendbyte=-1;
  if(hasSelection()) releaseSelection();
  buffer.clear();
  refreshFindMatches();
  setPosition(0,0);
  recalc();
  update();
  }


// Set style table; style id zero remains the default style
void FXConsole::setStyleTable(const FXHiliteStyle* styles,FXuint count){
  if(count>255) count=255;
  if(!styles) count=0;
  styletable.no(count);
  for(FXuint i=0; i<count; i++) styletable[i]=styles[i];
  update();
  }


// Enable or disable following new text
void FXConsole::setAutoScroll(FXbool on){
  if(on) scrollToEnd();
  else autoscroll=false;
  }


// Scroll to the end and resume following
void FXConsole::scrollToEnd(){
  autoscroll=true;
  scrollpending=true;
  recalc();
  update();
  }


// Change number of visible rows
void FXConsole::setVisibleRows(FXint rowcount){
  if(rowcount<0) rowcount=0;
  if(vrows!=rowcount){
    vrows=rowcount;
    recalc();
    }
  }


// Change number of visible columns
void FXConsole::setVisibleColumns(FXint cols){
  if(cols<0) cols=0;
  if(vcols!=cols){
    vcols=cols;
    recalc();
    }
  }


// Re-resolve the normal font for the window's monitor
void FXConsole::applyTheme(FXTheme* theme){
  FXScrollArea::applyTheme(theme);

  // The console is a view onto a log, so its page takes the window background
  if(!backColorOverride && 0<theme->metric(METRIC_CORNER_RADIUS)){
    backColor=theme->color(ROLE_WINDOW_BG);
    }
  textColor=theme->color(ROLE_TEXT);
  selbackColor=theme->color(ROLE_SELECTION_BG);
  seltextColor=theme->color(ROLE_SELECTION_TEXT);
  cursorColor=theme->color(ROLE_TEXT);
  setFont(getApp()->retargetRoleFont(font,FONT_MONO,getWindowDPI()));
  update();
  }


// Change the font
void FXConsole::setFont(FXFont* fnt){
  if(!fnt){ fxerror("%s::setFont: NULL font specified.\n",getClassName()); }
  if(font!=fnt){
    font=fnt;
    recalc();
    update();
    }
  }


// Save object to stream
void FXConsole::save(FXStream& store) const {
  FXScrollArea::save(store);
  store << margintop;
  store << marginbottom;
  store << marginleft;
  store << marginright;
  store << font;
  store << textColor;
  store << selbackColor;
  store << seltextColor;
  store << cursorColor;
  store << help;
  store << tip;
  }


// Load object from stream
void FXConsole::load(FXStream& store){
  FXScrollArea::load(store);
  store >> margintop;
  store >> marginbottom;
  store >> marginleft;
  store >> marginright;
  store >> font;
  store >> textColor;
  store >> selbackColor;
  store >> seltextColor;
  store >> cursorColor;
  store >> help;
  store >> tip;
  }


// Clean up
FXConsole::~FXConsole(){
  delete backbuffer;
  backbuffer=nullptr;
  font=(FXFont*)-1L;
  }

}
