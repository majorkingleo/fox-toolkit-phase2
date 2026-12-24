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
#ifndef HISTORYVIEW_H
#define HISTORYVIEW_H

#include "fx.h"
#include "FXTerminalLog.h"
#include <vector>

/// Virtual read-only view over the blocks of one session log
class HistoryView : public FXScrollArea {
  FXDECLARE(HistoryView)
protected:
  struct CacheBlock {
    FXint block;
    std::vector<FXTerminalLogLine> lines;
    std::vector<FXint> rowline;
    FXint maxwidth;
    CacheBlock():block(-1),maxwidth(0){}
    };
  FXTerminalLogReader *reader;
  FXbool showtimestamps;
  FXFont *font;
  std::vector<CacheBlock> cache;
  FXint rowheight;
  FXint fontascent;
  FXint charwidth;
  FXint gutterwidth;
  FXint contentwidth;
  FXint contentheight;
  FXint maxwidth;
  FXlong selstart;
  FXlong selend;
  FXString clipped;
protected:
  HistoryView(){}
  void recomputeMetrics();
  CacheBlock* ensureBlock(FXint block);
  const FXTerminalLogLine* getRowLine(FXlong row);
  FXString rowText(FXlong row,FXbool withtime);
public:
  HistoryView(FXComposite* p,FXuint opts=0,FXint x=0,FXint y=0,FXint w=0,FXint h=0);
  static FXString formatLogLine(const FXTerminalLogLine& line,FXbool withtime);
  void selectRow(FXlong row);
  void setReader(FXTerminalLogReader* r);
  FXTerminalLogReader* getReader() const { return reader; }
  void setShowTimestamps(FXbool on);
  FXbool getShowTimestamps() const { return showtimestamps; }
  void recalcLayout();
  void scrollToRow(FXlong row);
  void scrollToEnd();
  FXlong getTopRow() const;
  FXbool isAtEnd() const;
  virtual FXint getContentWidth() override;
  virtual FXint getContentHeight() override;
  virtual void layout() override;
  virtual void moveContents(FXint x,FXint y) override;
  FXString getSelectedText();
  FXbool copySelection();
  void selectAll();
  void clearSelection();
  long onPaint(FXObject*,FXSelector,void*);
  long onLeftBtnPress(FXObject*,FXSelector,void*);
  long onLeftBtnRelease(FXObject*,FXSelector,void*);
  long onMotion(FXObject*,FXSelector,void*);
  long onKeyPress(FXObject*,FXSelector,void*);
  long onClipboardLost(FXObject*,FXSelector,void*);
  long onClipboardRequest(FXObject*,FXSelector,void*);
  enum {
    ID_LAST=FXScrollArea::ID_LAST
    };
  virtual ~HistoryView();
  };

#endif
