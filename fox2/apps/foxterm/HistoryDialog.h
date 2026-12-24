/********************************************************************************
*                                                                               *
*                  S e s s i o n   H i s t o r y   D i a l o g                  *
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
#ifndef HISTORYDIALOG_H
#define HISTORYDIALOG_H

#include "fx.h"
#include "FXTerminalLog.h"
#include "HistoryView.h"
#include <vector>

class HistoryDialog : public FXDialogBox {
  FXDECLARE(HistoryDialog)
protected:
  FXTerminalLogOptions options;
  FXbool showtimestamps;
  FXint idleGap;
  FXTerminalLogReader reader;
  std::vector<FXTerminalLogInfo> infos;
  FXString currentid;
  FXint currentrow;
  FXlong lastmatchrow;
  FXTable *table;
  HistoryView *view;
  FXTextField *findfield;
  FXTextField *gotofield;
  FXCheckButton *timestampcheck;
  FXLabel *status;
  FXbool sized;
protected:
  HistoryDialog(){}
  void refreshSessions();
  void loadSession(const FXString& id);
  void updateStatus();
  void scheduleRefresh();
  FXbool parseTime(const FXString& text,FXTime& result);
  FXbool findNext(FXbool backward);
public:
  HistoryDialog(FXWindow* owner,const FXTerminalLogOptions& opts,FXbool timestamps,FXint idle,FXString initial=FXString::null);
  void showHistory();
  long onCmdSession(FXObject*,FXSelector,void*);
  long onCmdFind(FXObject*,FXSelector,void*);
  long onCmdFindNext(FXObject*,FXSelector,void*);
  long onCmdFindPrev(FXObject*,FXSelector,void*);
  long onCmdGo(FXObject*,FXSelector,void*);
  long onCmdTimestamps(FXObject*,FXSelector,void*);
  long onCmdSave(FXObject*,FXSelector,void*);
  long onCmdDelete(FXObject*,FXSelector,void*);
  long onCmdDeleteAll(FXObject*,FXSelector,void*);
  long onCmdCopy(FXObject*,FXSelector,void*);
  long onTimeout(FXObject*,FXSelector,void*);
  enum {
    ID_SESSION=FXDialogBox::ID_LAST,
    ID_FIND,
    ID_FIND_NEXT,
    ID_FIND_PREV,
    ID_GO,
    ID_TIMESTAMPS,
    ID_SAVE,
    ID_DELETE,
    ID_DELETE_ALL,
    ID_COPY,
    ID_REFRESH,
    ID_LAST
    };
  virtual ~HistoryDialog();
  };

#endif
