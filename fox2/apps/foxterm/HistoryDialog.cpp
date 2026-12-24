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
#include "fx.h"
#include "HistoryDialog.h"

using namespace FX;

/*******************************************************************************/

FXDEFMAP(HistoryDialog) HistoryDialogMap[]={
  FXMAPFUNC(SEL_CHANGED,HistoryDialog::ID_SESSION,HistoryDialog::onCmdSession),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_SESSION,HistoryDialog::onCmdSession),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_FIND,HistoryDialog::onCmdFind),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_FIND_NEXT,HistoryDialog::onCmdFindNext),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_FIND_PREV,HistoryDialog::onCmdFindPrev),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_GO,HistoryDialog::onCmdGo),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_TIMESTAMPS,HistoryDialog::onCmdTimestamps),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_SAVE,HistoryDialog::onCmdSave),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_DELETE,HistoryDialog::onCmdDelete),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_DELETE_ALL,HistoryDialog::onCmdDeleteAll),
  FXMAPFUNC(SEL_COMMAND,HistoryDialog::ID_COPY,HistoryDialog::onCmdCopy),
  FXMAPFUNC(SEL_TIMEOUT,HistoryDialog::ID_REFRESH,HistoryDialog::onTimeout),
  };

FXIMPLEMENT(HistoryDialog,FXDialogBox,HistoryDialogMap,ARRAYNUMBER(HistoryDialogMap))


static FXString formatDuration(FXTime nsec){
  FXlong sec=nsec/1000000000LL;
  FXString text;
  if(sec<0) sec=0;
  if(sec>=3600) text.format("%ldh%02ldm%02lds",sec/3600,(sec/60)%60,sec%60);
  else if(sec>=60) text.format("%ldm%02lds",sec/60,sec%60);
  else text.format("%lds",sec);
  return text;
  }


static FXString sessionState(const FXTerminalLogInfo& info){
  if(info.running) return "running";
  if(info.end==0) return "crashed";
  if(info.truncated) return "truncated";
  return "ended";
  }


HistoryDialog::HistoryDialog(FXWindow* own,const FXTerminalLogOptions& opts,FXbool timestamps,FXint idlegap,FXString initial):FXDialogBox(own,"Session History",DECOR_TITLE|DECOR_BORDER|DECOR_RESIZE|DECOR_CLOSE,0,0,980,620),options(opts),showtimestamps(timestamps),idleGap(idlegap),currentrow(-1),lastmatchrow(-1),table(nullptr),view(nullptr),findfield(nullptr),gotofield(nullptr),timestampcheck(nullptr),status(nullptr),sized(false){
  FXVerticalFrame *body=new FXVerticalFrame(this,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y)|FXuint(FRAME_NONE),0,0,0,0,6,6,6,6,4,4);
  FXHorizontalFrame *toolbar=new FXHorizontalFrame(body,FXuint(LAYOUT_FILL_X)|FXuint(FRAME_NONE),0,0,0,0,0,0,0,0,2,2);
  new FXLabel(toolbar,"Find:",nullptr,LAYOUT_CENTER_Y);
  findfield=new FXTextField(toolbar,20,this,ID_FIND,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(toolbar,"Prev",nullptr,this,ID_FIND_PREV,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(toolbar,"Next",nullptr,this,ID_FIND_NEXT,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXVerticalSeparator(toolbar,FXuint(SEPARATOR_GROOVE)|FXuint(LAYOUT_CENTER_Y));
  new FXLabel(toolbar,"Go to:",nullptr,LAYOUT_CENTER_Y);
  gotofield=new FXTextField(toolbar,14,this,ID_GO,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(toolbar,"Go",nullptr,this,ID_GO,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  timestampcheck=new FXCheckButton(toolbar,"Timestamps",this,ID_TIMESTAMPS,FXuint(CHECKBUTTON_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  timestampcheck->setCheck(showtimestamps);
  new FXButton(toolbar,"Copy",nullptr,this,ID_COPY,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(toolbar,"Save As...",nullptr,this,ID_SAVE,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(toolbar,"Delete",nullptr,this,ID_DELETE,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(toolbar,"Delete All",nullptr,this,ID_DELETE_ALL,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(toolbar,"Close",nullptr,this,FXDialogBox::ID_CANCEL,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT)|FXuint(LAYOUT_CENTER_Y));

  FXHorizontalFrame *split=new FXHorizontalFrame(body,LAYOUT_FILL_X|LAYOUT_FILL_Y|FRAME_NONE,0,0,0,0,0,0,0,0,4,4);
  table=new FXTable(split,this,ID_SESSION,FXuint(TABLE_READONLY)|FXuint(TABLE_COL_SIZABLE)|FXuint(TABLE_NO_COLSELECT)|FXuint(LAYOUT_FILL_Y),0,0,360,0,2,2,2,2);
  table->setVisibleRows(18);
  table->setVisibleColumns(6);
  FXVerticalFrame *right=new FXVerticalFrame(split,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y)|FXuint(FRAME_NONE),0,0,0,0,0,0,0,0,2,2);
  view=new HistoryView(right,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y));
  view->setShowTimestamps(showtimestamps);
  status=new FXLabel(right,"",nullptr,FXuint(JUSTIFY_LEFT)|FXuint(LAYOUT_FILL_X));
  refreshSessions();
  if(!initial.empty()){
    for(size_t i=0; i<infos.size(); i++){
      if(infos[i].id==initial){
        currentrow=(FXint)i;
        break;
        }
      }
    }
  if(currentrow<0 && !infos.empty()) currentrow=0;
  if(currentrow>=0 && currentrow<(FXint)infos.size()){
    table->setCurrentItem(currentrow,0,false);
    table->selectRow(currentrow,false);
    loadSession(infos[currentrow].id);
    }
  else{
    updateStatus();
    }
  }


HistoryDialog::~HistoryDialog(){
  getApp()->removeTimeout(this);
  }


void HistoryDialog::showHistory(){
  if(!id()) create();
  if(!sized){
    resize(getDefaultWidth(),getDefaultHeight());
    sized=true;
    }
  if(shown()) raise();
  else show(PLACEMENT_OWNER);
  refreshSessions();
  if(!currentid.empty()) loadSession(currentid);
  }


void HistoryDialog::refreshSessions(){
  FXString keep=currentid;
  FXFont *cellfont=table->getFont();
  FXint padding=table->getMarginLeft()+table->getMarginRight()+16;
  FXint widths[6];
  FXint startedwidth=0;
  FXTerminalLogStore::list(options,infos,options.keepSessions>0 ? options.keepSessions : 20);
  table->setTableSize((FXint)infos.size(),6);
  table->setColumnText(0,"Duration");
  table->setColumnText(1,"Profile");
  table->setColumnText(2,"Title");
  table->setColumnText(3,"Rows");
  table->setColumnText(4,"Size");
  table->setColumnText(5,"State");
  // The start time is the row header, so it stays put when the table scrolls
  table->getCornerButton()->setText("Started");
  for(FXint i=0; i<6; i++) widths[i]=80;
  for(size_t i=0; i<infos.size(); i++){
    const FXTerminalLogInfo& info=infos[i];
    FXString started=FXSystem::localTime(info.start,"%Y-%m-%d %H:%M:%S");
    FXTime end=info.end>0 ? info.end : (info.running ? FXThread::time() : info.start);
    FXString duration=formatDuration(end-info.start);
    FXString profile=info.profile;
    FXString sesstitle=info.title;
    FXString rows=FXString::value(info.rowCount);
    FXString size;
    size.format("%.1f KiB",info.storedBytes/1024.0);
    FXString state=sessionState(info);
    table->setRowText((FXint)i,started);
    table->setItemText((FXint)i,0,duration);
    table->setItemText((FXint)i,1,profile);
    table->setItemText((FXint)i,2,sesstitle);
    table->setItemText((FXint)i,3,rows);
    table->setItemText((FXint)i,4,size);
    table->setItemText((FXint)i,5,state);
    FXString cols[6]={duration,profile,sesstitle,rows,size,state};
    if(cellfont){
      FXint w=cellfont->getTextWidth(started)+padding;
      if(w>startedwidth) startedwidth=w;
      for(FXint c=0; c<6; c++){
        w=cellfont->getTextWidth(cols[c])+padding;
        if(w>widths[c]) widths[c]=w;
        }
      }
    if(!keep.empty() && info.id==keep) currentrow=(FXint)i;
    }
  if(startedwidth>0) table->setRowHeaderWidth(startedwidth);
  for(FXint c=0; c<6; c++) table->setColumnWidth(c,widths[c]);
  if(currentrow>=0 && currentrow<(FXint)infos.size()){
    table->setCurrentItem(currentrow,0,false);
    table->selectRow(currentrow,false);
    }
  else if(!infos.empty()){
    currentrow=0;
    table->setCurrentItem(0,0,false);
    table->selectRow(0,false);
    loadSession(infos[0].id);
    }
  else{
    currentrow=-1;
    currentid.clear();
    reader.close();
    view->setReader(nullptr);
    updateStatus();
    }
  }


void HistoryDialog::loadSession(const FXString& id){
  FXbool atend=view->isAtEnd();
  currentid=id;
  reader.close();
  if(id.empty() || !reader.open(options,id)){
    view->setReader(nullptr);
    updateStatus();
    return;
    }
  view->setReader(&reader);
  view->clearSelection();
  view->scrollToEnd();
  (void)atend;
  updateStatus();
  scheduleRefresh();
  }


void HistoryDialog::scheduleRefresh(){
  getApp()->removeTimeout(this,ID_REFRESH);
  if(!currentid.empty() && reader.isRunningOrCrashed() && FXTerminalLogStore::isActive(currentid)){
    getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_REFRESH),FXTime(1000000000LL));
    }
  }


void HistoryDialog::updateStatus(){
  FXString text;
  if(!reader.isOpen()){
    status->setText("No session selected");
    return;
    }
  FXString starttext=FXSystem::localTime(reader.getStart(),"%Y-%m-%d %H:%M:%S");
  FXString endtext;
  if(reader.getEnd()>0) endtext=FXSystem::localTime(reader.getEnd(),"%Y-%m-%d %H:%M:%S");
  else endtext="running";
  text.format("%s to %s, %ld rows",starttext.text(),endtext.text(),reader.getRowCount());
  if(reader.isTruncated()){
    text+=", older content removed";
    }
  if(reader.isRunningOrCrashed()){
    text+=", running session may lag up to 5 s";
    }
  status->setText(text);
  }


FXbool HistoryDialog::parseTime(const FXString& text,FXTime& result){
  FXString value=text;
  FXTime end=reader.isOpen() ? (reader.getEnd()>0 ? reader.getEnd() : FXThread::time()) : FXThread::time();
  value.trim();
  if(value.empty()) return false;
  if(value.find('-')>=0 || value.find('/')>=0){
    const FXchar* formats[]={"%Y-%m-%d %H:%M:%S","%Y-%m-%d %H:%M","%Y-%m-%dT%H:%M:%S",nullptr};
    for(FXint i=0; formats[i]; i++){
      FXSystem::Time st={0,0,0,0,0,0,0,0,0,0};
      if(FXSystem::systemTimeParse(st,value,formats[i])==value.length()){
        FXTime parsed=FXSystem::timeFromSystemTime(st);
        parsed-=FXSystem::localTimeZoneOffset();
        if(FXSystem::daylightSavingsActive(parsed)) parsed-=FXSystem::daylightSavingsOffset();
        result=parsed;
        return true;
        }
      }
    return false;
    }
  // Bare time means the latest such time in the session
  FXString day=FXSystem::localTime(end,"%Y-%m-%d");
  FXString full=day+" "+value;
  if(value.length()==5) full+=":00";
  if(value.length()!=8 && value.length()!=5) return false;
  FXSystem::Time st={0,0,0,0,0,0,0,0,0,0};
  if(FXSystem::systemTimeParse(st,full,"%Y-%m-%d %H:%M:%S")!=full.length()) return false;
  FXTime candidate=FXSystem::timeFromSystemTime(st);
  candidate-=FXSystem::localTimeZoneOffset();
  if(FXSystem::daylightSavingsActive(candidate)) candidate-=FXSystem::daylightSavingsOffset();
  if(candidate>end) candidate-=24LL*3600*1000000000LL;
  result=candidate;
  return true;
  }


FXbool HistoryDialog::findNext(FXbool backward){
  FXString pattern=findfield->getText();
  FXString lowered;
  FXlong startrow;
  FXlong found=-1;
  if(pattern.empty() || !reader.isOpen()) return false;
  lowered=pattern.lower();
  startrow=lastmatchrow>=0 ? lastmatchrow : view->getTopRow();
  if(backward) startrow--;
  else startrow++;
  if(startrow<0) startrow=backward ? reader.getRowCount()-1 : 0;
  if(startrow>=reader.getRowCount()) startrow=backward ? reader.getRowCount()-1 : 0;
  {
    std::vector<FXTerminalLogLine> lines;
    FXint count=reader.blockCount();
    for(FXint pass=0; pass<count && found<0; pass++){
      FXint b=backward ? count-1-pass : pass;
      FXlong base=reader.blockFirstRow(b);
      std::vector<FXlong> rows;
      std::vector<FXint> lineidx;
      if(!reader.readBlock(b,lines)) continue;
      FXlong localrow=0;
      for(size_t i=0; i<lines.size(); i++){
        const FXTerminalLogLine& line=lines[i];
        if(line.kind==FXLOG_LINE || line.kind==FXLOG_CONTINUED || line.kind==FXLOG_ALT_ENTER || line.kind==FXLOG_ALT_EXIT || line.kind==FXLOG_GAP || line.kind==FXLOG_END || line.kind==FXLOG_PAUSED){
          rows.push_back(base+localrow);
          lineidx.push_back((FXint)i);
          localrow++;
          }
        }
      for(FXint n=0; n<(FXint)rows.size(); n++){
        FXint idx=backward ? (FXint)rows.size()-1-n : n;
        FXlong row=rows[idx];
        FXString hay;
        if((!backward && row<startrow) || (backward && row>startrow)) continue;
        hay=lines[lineidx[idx]].text;
        hay.lower();
        if(hay.find(lowered)>=0){
          found=row;
          break;
          }
        }
      }
    }
  if(found>=0){
    lastmatchrow=found;
    view->selectRow(found);
    updateStatus();
    return true;
    }
  lastmatchrow=-1;
  return false;
  }


long HistoryDialog::onCmdSession(FXObject*,FXSelector,void*){
  FXint row=table->getCurrentRow();
  if(row>=0 && row<(FXint)infos.size()){
    currentrow=row;
    loadSession(infos[row].id);
    }
  return 1;
  }


long HistoryDialog::onCmdFind(FXObject*,FXSelector,void*){
  lastmatchrow=-1;
  findNext(false);
  return 1;
  }


long HistoryDialog::onCmdFindNext(FXObject*,FXSelector,void*){
  if(!findNext(false)) status->setText("No match");
  return 1;
  }


long HistoryDialog::onCmdFindPrev(FXObject*,FXSelector,void*){
  if(!findNext(true)) status->setText("No match");
  return 1;
  }


long HistoryDialog::onCmdGo(FXObject*,FXSelector,void*){
  FXTime when;
  if(!reader.isOpen()) return 1;
  if(!parseTime(gotofield->getText(),when)){
    status->setText("Enter HH:MM, HH:MM:SS or YYYY-MM-DD HH:MM");
    return 1;
    }
  if(reader.blockCount()<=0){
    status->setText("Session has no log content");
    return 1;
    }
  if(when<reader.blockFirst(0) || when>reader.blockLast(reader.blockCount()-1)){
    status->setText("Time is outside this session");
    return 1;
    }
  {
    FXint block=reader.findBlock(when);
    std::vector<FXTerminalLogLine> lines;
    FXlong base;
    FXlong row=0;
    FXbool found=false;
    if(block<0) block=reader.blockCount()-1;
    base=reader.blockFirstRow(block);
    if(!reader.readBlock(block,lines)){
      status->setText("Could not read session block");
      return 1;
      }
    FXlong localrow=0;
    for(size_t i=0; i<lines.size(); i++){
      const FXTerminalLogLine& line=lines[i];
      if(line.kind==FXLOG_LINE || line.kind==FXLOG_CONTINUED || line.kind==FXLOG_ALT_ENTER || line.kind==FXLOG_ALT_EXIT || line.kind==FXLOG_GAP || line.kind==FXLOG_END || line.kind==FXLOG_PAUSED){
        if(line.time>=when){
          row=base+localrow;
          found=true;
          break;
          }
        localrow++;
        }
      }
    if(!found) row=base;
    view->selectRow(row);
    lastmatchrow=row;
    updateStatus();
    }
  return 1;
  }


long HistoryDialog::onCmdTimestamps(FXObject*,FXSelector,void*){
  showtimestamps=timestampcheck->getCheck()!=0;
  view->setShowTimestamps(showtimestamps);
  return 1;
  }


long HistoryDialog::onCmdSave(FXObject*,FXSelector,void*){
  FXString suggestion;
  if(!reader.isOpen()){
    status->setText("No session selected");
    return 1;
    }
  suggestion=FXSystem::getHomeDirectory()+PATHSEPSTRING+"foxterm-session.txt";
  if(!currentid.empty()) suggestion=FXSystem::getHomeDirectory()+PATHSEPSTRING+currentid+".txt";
  {
    FXString filename=FXFileDialog::getSaveFilename(this,"Save Session Log",suggestion,"Text Files (*.txt)\nAll Files (*)");
    FXFile file;
    std::vector<FXTerminalLogLine> lines;
    FXString text;
    FXbool ok;
    if(filename.empty()) return 1;
    if(FXStat::exists(filename) && FXMessageBox::question(this,MBOX_YES_NO,"Overwrite File","%s already exists.\nDo you want to overwrite it?",filename.text())!=MBOX_CLICKED_YES) return 1;
    file.open(filename,FXIO::Writing,FXIO::OwnerReadWrite);
    if(!file.isOpen()){
      FXMessageBox::error(this,MBOX_OK,"Save Session Log","Could not write %s",filename.text());
      return 1;
      }
    ok=true;
    for(FXint b=0; b<reader.blockCount() && ok; b++){
      if(!reader.readBlock(b,lines)) continue;
      for(size_t i=0; i<lines.size(); i++){
        const FXTerminalLogLine& line=lines[i];
        if(line.kind==FXLOG_LINE || line.kind==FXLOG_CONTINUED || line.kind==FXLOG_ALT_ENTER || line.kind==FXLOG_ALT_EXIT || line.kind==FXLOG_GAP || line.kind==FXLOG_END || line.kind==FXLOG_PAUSED){
          text=HistoryView::formatLogLine(line,showtimestamps);
          text+='\n';
          if(file.writeBlock(text.text(),text.length())!=text.length()){
            ok=false;
            break;
            }
          }
        }
      }
    file.close();
    status->setText(ok ? FXString("Saved ")+filename : FXString("Save failed"));
    }
  return 1;
  }


long HistoryDialog::onCmdDelete(FXObject*,FXSelector,void*){
  if(currentrow<0 || currentrow>=(FXint)infos.size()) return 1;
  {
    const FXTerminalLogInfo& info=infos[currentrow];
    if(info.running){
      status->setText("A running session cannot be deleted");
      return 1;
      }
    if(FXMessageBox::question(this,MBOX_YES_NO,"Delete Session","Delete session %s?",info.id.text())!=MBOX_CLICKED_YES) return 1;
    FXTerminalLogStore::remove(options,info.id);
    currentid.clear();
    currentrow=-1;
    reader.close();
    view->setReader(nullptr);
    refreshSessions();
    updateStatus();
    }
  return 1;
  }


long HistoryDialog::onCmdDeleteAll(FXObject*,FXSelector,void*){
  if(FXMessageBox::question(this,MBOX_YES_NO,"Delete All Sessions","Delete every finished session log?\nRunning sessions are kept.")!=MBOX_CLICKED_YES) return 1;
  FXTerminalLogStore::removeAll(options);
  currentid.clear();
  currentrow=-1;
  reader.close();
  view->setReader(nullptr);
  refreshSessions();
  updateStatus();
  return 1;
  }


long HistoryDialog::onCmdCopy(FXObject*,FXSelector,void*){
  if(!view->copySelection()) status->setText("Select rows in the log to copy");
  else status->setText("Copied");
  return 1;
  }


long HistoryDialog::onTimeout(FXObject*,FXSelector,void*){
  if(!currentid.empty() && reader.isRunningOrCrashed() && FXTerminalLogStore::isActive(currentid)){
    FXbool atend=view->isAtEnd();
    reader.close();
    if(reader.open(options,currentid)){
      view->setReader(&reader);
      if(atend) view->scrollToEnd();
      updateStatus();
      }
    scheduleRefresh();
    }
  return 1;
  }

/*******************************************************************************/
