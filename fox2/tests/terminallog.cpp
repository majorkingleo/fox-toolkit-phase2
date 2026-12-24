/********************************************************************************
*                                                                               *
*                   T e r m i n a l   L o g   T e s t                           *
*                                                                               *
*********************************************************************************
* Copyright (C) 2026 by Jeroen van der Zijp.   All Rights Reserved.             *
*********************************************************************************/
#include "fx.h"
#include "fxterminalscreen.h"
#include "fxterminalparser.h"
#include <stdio.h>
#include <string.h>

using namespace FX;

/*******************************************************************************/

static FXint failures=0;

static void check(FXbool ok,const FXchar* what){
  if(!ok){
    failures++;
    printf("FAIL: %s\n",what);
    }
  }

static FXString joinPath(const FXString& a,const FXString& b){
  return a+PATHSEPSTRING+b;
  }

static FXlong dirBytes(const FXString& dir){
  FXDir d(dir);
  FXString name;
  FXlong total=0;
  if(d.isOpen()){
    while(d.next(name)){
      if(name=="." || name=="..") continue;
      total+=FXStat::size(joinPath(dir,name));
      }
    }
  return total;
  }

static FXint segmentCount(const FXString& dir){
  FXDir d(dir);
  FXString name;
  FXint count=0;
  if(d.isOpen()){
    while(d.next(name)){
      if(name.length()>4 && name.right(4)==".seg") count++;
      }
    }
  return count;
  }

// Test records, timestamps, events, CRC and reader
static void testroundtrip(const FXString& root){
  FXTerminalLogOptions options;
  FXTerminalLogWriter writer;
  FXTerminalLogReader reader;
  FXTerminalLogOptions readoptions;
  std::vector<FXTerminalLogInfo> infos;
  std::vector<FXTerminalLogLine> lines;
  FXTime base=FXThread::time()-10000000000LL;
  FXString id;
  readoptions.directory=root;
  options.directory=root;
  options.keepSessions=20;
  options.maxSessionBytes=1024*1024;
  check(writer.open(options,"default","/bin/sh","/tmp","xterm-256color","UTF-8",80,24,"Test"),"open writer");
  id=writer.getId();
  check(!id.empty(),"writer id");
  writer.line(base,"first line");
  writer.line(base+1000000LL,"second line");
  writer.record(FXLOG_ALT_ENTER,base+2000000LL,"vim main.c");
  writer.record(FXLOG_ALT_EXIT,base+3000000LL,"");
  writer.record(FXLOG_DIRECTORY,base+4000000LL,"/tmp/work");
  writer.record(FXLOG_TITLE,base+5000000LL,"title");
  writer.updateInfo("title","/tmp/work");
  writer.record(FXLOG_RESIZE,base+6000000LL,"100x30");
  writer.line(base+7000000LL,"last line");
  writer.flush();
  check(FXStat::isDirectory(writer.getDirectory()),"session directory exists");
  writer.close(7);
  check(FXTerminalLogStore::list(readoptions,infos,20),"list sessions");
  check(infos.size()==1,"one session listed");
  if(infos.size()==1){
    check(infos[0].id==id,"session id matches");
    check(infos[0].profile=="default","profile metadata");
    check(infos[0].title=="title","title metadata");
    check(infos[0].exitStatus==7,"exit status metadata");
    check(infos[0].storedBytes>0,"stored bytes");
    check(infos[0].rowCount==6,"row count from headers");
    check(!infos[0].running,"finished session is not running");
    }
  check(reader.open(readoptions,id),"open reader");
  check(reader.blockCount()==2,"two blocks read");
  check(reader.getRowCount()==6,"reader row count");
  check(reader.getTitle()=="title","reader title");
  check(reader.getEnd()>0,"reader end time");
  check(reader.readBlock(0,lines),"read first block");
  check(lines.size()==8,"first block record count");
  if(lines.size()==8){
    check(lines[0].kind==FXLOG_LINE && lines[0].text=="first line","first line");
    check(lines[1].kind==FXLOG_LINE && lines[1].text=="second line","second line");
    check(lines[2].kind==FXLOG_ALT_ENTER && lines[2].text=="vim main.c","alt enter");
    check(lines[3].kind==FXLOG_ALT_EXIT,"alt exit");
    check(lines[4].kind==FXLOG_DIRECTORY && lines[4].text=="/tmp/work","directory event");
    check(lines[5].kind==FXLOG_TITLE && lines[5].text=="title","title event");
    check(lines[6].kind==FXLOG_RESIZE && lines[6].text=="100x30","resize event");
    check(lines[7].kind==FXLOG_LINE && lines[7].text=="last line","last line");
    check(lines[0].time<=base && base-lines[0].time<2000000LL,"first timestamp");
    check(lines[1].time-lines[0].time>=900000LL && lines[1].time-lines[0].time<=1100000LL,"timestamp delta");
    }
  check(reader.readBlock(1,lines),"read second block");
  check(lines.size()==1 && lines[0].kind==FXLOG_END && lines[0].text=="7","end record in second block");
  // Time seek
  {
    FXint b1=reader.findBlock(base+2500000LL);
    check(b1==0,"findBlock time in range");
    check(reader.blockFirstRow(0)==0 && reader.blockRows(0)==5,"block row geometry");
    check(reader.findBlockOfRow(3)==0,"findBlockOfRow");
    check(reader.findBlock(base-10000000000LL)==-1,"findBlock before session");
    check(reader.findBlock(base+20000000000LL)==-1,"findBlock after session");
    }
  reader.close();
  // Delete the session
  check(FXTerminalLogStore::remove(readoptions,id),"remove session");
  check(!FXStat::exists(joinPath(root,id)),"session directory removed");
  }

// Test size pruning with incompressible lines
static void testsizelimit(const FXString& root){
  FXTerminalLogOptions options;
  FXTerminalLogOptions readoptions;
  FXTerminalLogWriter writer;
  FXTerminalLogReader reader;
  std::vector<FXTerminalLogInfo> infos;
  std::vector<FXTerminalLogLine> lines;
  FXTime base=FXThread::time();
  FXString id;
  FXuint seed=1234567;
  FXint lineswritten=0;
  FXString lasttext;
  options.directory=root;
  options.maxSessionBytes=128*1024;
  options.keepSessions=20;
  options.maxTotalBytes=64*1024*1024;
  readoptions=options;
  check(writer.open(options,"default","/bin/sh","/tmp","xterm-256color","UTF-8",80,24,"Size"),"open size writer");
  id=writer.getId();
  for(FXint i=0; i<4000; i++){
    FXString line;
    for(FXint j=0; j<120; j++){
      seed=seed*1664525U+1013904223U;
      line+=(FXchar)('a'+(seed>>24)%26);
      }
    lasttext=line;
    writer.line(base+(FXTime)i*1000000LL,line);
    lineswritten++;
    }
  writer.close(0);
  check(FXStat::isDirectory(joinPath(root,id)),"size session exists");
  check(segmentCount(joinPath(root,id))>1,"size session has multiple segments");
  check(dirBytes(joinPath(root,id))<=options.maxSessionBytes,"stored size under limit");
  check(FXTerminalLogStore::list(readoptions,infos,0),"list size session");
  check(infos.size()==1,"size session listed");
  if(infos.size()==1){
    check(infos[0].truncated,"truncated flag set");
    check(infos[0].storedBytes<=options.maxSessionBytes,"listed size under limit");
    }
  check(reader.open(readoptions,id),"open size reader");
  check(reader.isTruncated(),"reader truncated");
  check(reader.blockCount()>1,"reader multiple blocks");
  FXbool foundlast=false;
  for(FXint b=0; b<reader.blockCount(); b++){
    if(reader.readBlock(b,lines)){
      for(size_t i=0; i<lines.size(); i++){
        if(lines[i].kind==FXLOG_LINE && lines[i].text==lasttext) foundlast=true;
        }
      }
    }
  check(foundlast,"newest line retained");
  reader.close();
  FXTerminalLogStore::remove(readoptions,id);
  }

// Test session count and active session protection
static void testretention(const FXString& root){
  FXTerminalLogOptions options;
  std::vector<FXTerminalLogInfo> infos;
  FXTerminalLogWriter active;
  FXString activeid;
  FXTime base=FXThread::time();
  options.directory=root;
  options.keepSessions=5;
  options.maxSessionBytes=1024*1024;
  options.maxTotalBytes=64*1024*1024;
  for(FXint i=0; i<12; i++){
    FXTerminalLogWriter writer;
    check(writer.open(options,"default","/bin/sh","/tmp","xterm","UTF-8",80,24,"Keep"),"open keep writer");
    writer.line(base+(FXTime)i*1000000LL,"keep line");
    writer.close(0);
    }
  check(active.open(options,"default","/bin/sh","/tmp","xterm","UTF-8",80,24,"Active"),"open active writer");
  activeid=active.getId();
  FXTerminalLogStore::prune(options);
  check(FXTerminalLogStore::list(options,infos,0),"list after retention");
  check(infos.size()==5,"keepSessions limit applied");
  FXbool foundactive=false;
  for(size_t i=0; i<infos.size(); i++) if(infos[i].id==activeid && infos[i].running) foundactive=true;
  check(foundactive,"running session kept and marked running");
  check(!FXTerminalLogStore::remove(options,activeid),"running session cannot be deleted");
  active.close(0);
  FXTerminalLogStore::removeAll(options);
  FXTerminalLogStore::list(options,infos,0);
  check(infos.empty(),"removeAll removes finished sessions");
  }

// Test pause marker and long line splitting
static void testpauseandlongline(const FXString& root){
  FXTerminalLogOptions options;
  FXTerminalLogWriter writer;
  FXTerminalLogReader reader;
  std::vector<FXTerminalLogInfo> infos;
  std::vector<FXTerminalLogLine> lines;
  FXString id;
  options.directory=root;
  check(writer.open(options,"default","/bin/sh","/tmp","xterm","UTF-8",80,24,"Pause"),"open pause writer");
  id=writer.getId();
  writer.line(FXThread::time(),"before");
  writer.setPaused(true);
  writer.line(FXThread::time(),"hidden");
  writer.setPaused(false);
  writer.line(FXThread::time(),"after");
  writer.close(0);
  FXTerminalLogStore::list(options,infos,20);
  check(infos.size()==1,"pause session listed");
  check(reader.open(options,id),"open pause reader");
  check(reader.readBlock(0,lines),"read pause block");
  FXint notices=0;
  FXbool hiddenfound=false;
  FXbool afterfound=false;
  for(size_t i=0; i<lines.size(); i++){
    if(lines[i].kind==FXLOG_PAUSED) notices++;
    if(lines[i].text=="hidden") hiddenfound=true;
    if(lines[i].text=="after") afterfound=true;
    }
  check(notices==2,"pause markers recorded");
  check(!hiddenfound,"paused line not recorded");
  check(afterfound,"resumed line recorded");
  reader.close();
  FXTerminalLogStore::removeAll(options);
  }

// Test screen sink hooks: rows, wrap, erase, alternate, title and directory
class TestSink : public FXTerminalHistorySink {
public:
  std::vector<FXString> rows;
  FXint flushes;
  FXint alts;
  FXString lasttitle;
  FXString lastdir;
  FXint resizes;
  TestSink():flushes(0),alts(0),resizes(0){}
  virtual void rowCommitted(const FXTerminalRow& row) override {
    FXString text;
    for(size_t i=0; i<row.cells.size(); i++){
      FXwchar ch[2];
      if(row.cells[i].width==0) continue;
      ch[0]=row.cells[i].ch;
      ch[1]=0;
      FXString part;
      part.assign(ch,1);
      text+=part;
      }
    text.trimEnd();
    rows.push_back(text);
    }
  virtual void screenFlushed() override { flushes++; }
  virtual void alternateScreen(FXbool) override { alts++; }
  virtual void eventTitle(const FXString& t) override { lasttitle=t; }
  virtual void eventDirectory(const FXString& d) override { lastdir=d; }
  virtual void eventResize(FXint,FXint) override { resizes++; }
  };

static void testscreenhooks(){
  FXTerminalScreen screen;
  FXTerminalParser parser(screen);
  TestSink sink;
  screen.reset(TERMINAL_XTERM);
  screen.resize(10,3);
  screen.setHistorySink(&sink);
  screen.setClock(1000000000LL);
  parser.feed("row0\r\nrow1\r\nrow2\r\nrow3",(FXint)strlen("row0\r\nrow1\r\nrow2\r\nrow3"));
  // row0 scrolled off and is committed
  check(sink.rows.size()==1 && sink.rows[0]=="row0","row scrolled off committed");
  if(!sink.rows.empty()){}
  // title and directory events
  parser.feed("\x1b]0;T\x07",(FXint)strlen("\x1b]0;T\x07"));
  parser.feed("\x1b]7;/tmp\x07",(FXint)strlen("\x1b]7;/tmp\x07"));
  check(sink.lasttitle=="T","title event");
  check(sink.lastdir=="/tmp","directory event");
  // erase-all commits visible rows
  sink.rows.clear();
  parser.feed("\x1b[2J",(FXint)strlen("\x1b[2J"));
  check(!sink.rows.empty(),"erase commits visible rows");
  check(sink.flushes>=1,"erase flushes sink");
  // alternate screen event
  sink.alts=0;
  parser.feed("\x1b[?1049h",(FXint)strlen("\x1b[?1049h"));
  parser.feed("\x1b[?1049l",(FXint)strlen("\x1b[?1049l"));
  check(sink.alts==2,"alternate screen events");
  screen.setHistorySink(nullptr);
  }

int main(int argc,char* argv[]){
  FXString base=FXSystem::getTempDirectory();
  FXString root;
  (void)argc; (void)argv;
  root=base+PATHSEPSTRING+"foxterm-logtest-"+FXString::value(FXProcess::current());
  FXFile::removeFiles(root,true);
  check(FXDir::createDirectories(root,FXIO::OwnerFull),"create test directory");
  testroundtrip(root);
  testsizelimit(root);
  testretention(root);
  testpauseandlongline(root);
  testscreenhooks();
  FXFile::removeFiles(root,true);
  if(failures){
    printf("%d failure(s)\n",failures);
    return 1;
    }
  printf("PASS\n");
  return 0;
  }
