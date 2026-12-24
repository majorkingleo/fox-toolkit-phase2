/********************************************************************************
*                                                                               *
*                    T e r m i n a l   L o g                                    *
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
#include "FXString.h"
#include "FXMutex.h"
#include "FXSemaphore.h"
#include "FXAutoThreadStorageKey.h"
#include "FXThread.h"
#include "FXIO.h"
#include "FXFile.h"
#include "FXStat.h"
#include "FXDir.h"
#include "FXPath.h"
#include "FXProcess.h"
#include "FXSystem.h"
#include "FXTerminalLog.h"
#include "fxdeflate.h"
#include "fxterminallogformat.h"

#include <vector>
#include <deque>
#include <algorithm>
#include <set>

using namespace FX;

/*******************************************************************************/

namespace FX {

// Maximum queued bytes on the UI side
static const FXuval FXLOG_QUEUE_LIMIT=2*1024*1024;
// Block raw payload target
static const FXuval FXLOG_BLOCK_TARGET=64*1024;
// Maximum bytes of one logical line
static const FXuval FXLOG_LINE_LIMIT=64*1024;
// Maximum raw block accepted by the reader
static const FXlong FXLOG_MAXRAW=16*1024*1024;


// Active session ids, protected by a mutex
static FXMutex& logActiveMutex(){
  static FXMutex *mutex=new FXMutex;
  return *mutex;
  }

static std::set<FXString>& logActiveSessions(){
  static std::set<FXString> *active=new std::set<FXString>;
  return *active;
  }

static FXbool logSessionActive(const FXString& id){
  FXbool found;
  logActiveMutex().lock();
  found=logActiveSessions().find(id)!=logActiveSessions().end();
  logActiveMutex().unlock();
  return found;
  }

static void logRegisterActive(const FXString& id){
  logActiveMutex().lock();
  logActiveSessions().insert(id);
  logActiveMutex().unlock();
  }

static void logUnregisterActive(const FXString& id){
  logActiveMutex().lock();
  logActiveSessions().erase(id);
  logActiveMutex().unlock();
  }


// Metadata of one session
struct LogMeta {
  FXString id;
  FXString profile;
  FXString shell;
  FXString cwd;
  FXString term;
  FXString encoding;
  FXString title;
  FXString host;
  FXlong   startMs;
  FXlong   endMs;
  FXlong   exitStatus;
  FXlong   dropped;
  FXlong   truncatedMs;
  FXint    columns;
  FXint    rows;
  FXbool   hasEnd;
  FXbool   hasExit;
  LogMeta():startMs(0),endMs(0),exitStatus(-1),dropped(0),truncatedMs(0),columns(0),rows(0),hasEnd(false),hasExit(false){}
  };


// Sanitize a metadata value to one line
static FXString metaValue(const FXString& text){
  FXString result;
  for(FXint i=0; i<text.length() && i<4096; i++){
    FXchar c=text[i];
    if(c=='\n' || c=='\r') c=' ';
    result+=c;
    }
  return result;
  }


// Read a small file completely
static FXbool logReadFile(const FXString& path,FXString& out){
  FXFile file(path,FXIO::Reading);
  FXchar buffer[8192];
  FXival count;
  out.clear();
  if(!file.isOpen()) return false;
  while((count=file.readBlock(buffer,sizeof(buffer)))>0){
    out.append(buffer,(FXint)count);
    if(out.length()>16*1024*1024) return false;
    }
  return count==0;
  }


// Write a small file completely
static FXbool logWriteFile(const FXString& path,const FXString& content,FXuint perm){
  FXFile file(path,FXIO::Writing,perm);
  FXival written;
  if(!file.isOpen()) return false;
  if(content.length()>0){
    written=file.writeBlock(content.text(),content.length());
    if(written!=content.length()) return false;
    }
  return file.flush();
  }


// Parse session.meta
static FXbool logParseMeta(const FXString& text,LogMeta& meta){
  FXint start=0;
  FXint end;
  while(start<=text.length()){
    FXString line;
    end=text.find('\n',start);
    if(end<0) end=text.length();
    line=text.mid(start,end-start);
    line.trim();
    if(!line.empty()){
      FXint split=line.find('=');
      if(split>0){
        FXString key=line.left(split);
        FXString value=line.mid(split+1,line.length()-split-1);
        FXbool ok=false;
        if(key=="version"){}
        else if(key=="id") meta.id=value;
        else if(key=="start") meta.startMs=value.toLong(10,&ok);
        else if(key=="end"){ meta.endMs=value.toLong(10,&ok); meta.hasEnd=ok; }
        else if(key=="exit"){ meta.exitStatus=value.toLong(10,&ok); meta.hasExit=ok; }
        else if(key=="profile") meta.profile=value;
        else if(key=="shell") meta.shell=value;
        else if(key=="cwd") meta.cwd=value;
        else if(key=="term") meta.term=value;
        else if(key=="encoding") meta.encoding=value;
        else if(key=="title") meta.title=value;
        else if(key=="host") meta.host=value;
        else if(key=="dropped") meta.dropped=value.toLong(10,&ok);
        else if(key=="truncated") meta.truncatedMs=value.toLong(10,&ok);
        else if(key=="columns") meta.columns=value.toInt(10,&ok);
        else if(key=="rows") meta.rows=value.toInt(10,&ok);
        }
      }
    if(end>=text.length()) break;
    start=end+1;
    }
  return true;
  }


// Write session.meta atomically
static FXbool logWriteMeta(const FXString& sessiondir,const LogMeta& meta){
  FXString text;
  FXString temp=sessiondir+PATHSEPSTRING+"session.meta."+FXString::value(FXProcess::current())+".tmp";
  FXString final=sessiondir+PATHSEPSTRING+"session.meta";
  text+="version=1\n";
  text+="id="+metaValue(meta.id)+"\n";
  text+="start="+FXString::value(meta.startMs)+"\n";
  if(meta.hasEnd) text+="end="+FXString::value(meta.endMs)+"\n";
  if(meta.hasExit) text+="exit="+FXString::value(meta.exitStatus)+"\n";
  text+="profile="+metaValue(meta.profile)+"\n";
  text+="shell="+metaValue(meta.shell)+"\n";
  text+="cwd="+metaValue(meta.cwd)+"\n";
  text+="term="+metaValue(meta.term)+"\n";
  text+="encoding="+metaValue(meta.encoding)+"\n";
  text+="columns="+FXString::value(meta.columns)+"\n";
  text+="rows="+FXString::value(meta.rows)+"\n";
  text+="title="+metaValue(meta.title)+"\n";
  text+="host="+metaValue(meta.host)+"\n";
  text+="dropped="+FXString::value(meta.dropped)+"\n";
  text+="truncated="+FXString::value(meta.truncatedMs)+"\n";
  if(logWriteFile(temp,text,FXIO::OwnerReadWrite) && FXFile::move(temp,final,true)) return true;
  FXFile::remove(temp);
  return false;
  }


// Enumerate segment files of a session directory, sorted
static void logListSegments(const FXString& sessiondir,std::vector<FXString>& names){
  FXDir dir(sessiondir);
  FXString name;
  names.clear();
  if(dir.isOpen()){
    while(dir.next(name)){
      if(name.length()>4 && name.right(4)==".seg") names.push_back(name);
      }
    }
  std::sort(names.begin(),names.end());
  }


// Return the root directory for session logs
FXString FXTerminalLogStore::directory(const FXTerminalLogOptions& o){
  if(!o.directory.empty()) return o.directory;
  FXString statedir=FXSystem::getStateDirectory();
  if(statedir.empty()) statedir=FXSystem::getHomeDirectory()+PATHSEPSTRING+".local"+PATHSEPSTRING+"state";
  return statedir+PATHSEPSTRING+"FoxTerm"+PATHSEPSTRING+"sessions";
  }


// Validate a session id: no path separators
static FXbool logValidId(const FXString& id){
  if(id.empty() || id=="." || id=="..") return false;
  if(id.find('/')>=0 || id.find('\\')>=0) return false;
  return true;
  }


// Read one session directory into an info row
static FXbool logReadSessionInfo(const FXString& sessionsdir,const FXString& id,FXTerminalLogInfo& info){
  FXString sessiondir=sessionsdir+PATHSEPSTRING+id;
  FXString metatext;
  LogMeta meta;
  std::vector<FXString> segments;
  FXlong stored=0;
  FXlong rows=0;
  FXTime firstRetained=0;
  FXbool sawblock=false;
  if(!FXStat::isDirectory(sessiondir)) return false;
  if(!logReadFile(sessiondir+PATHSEPSTRING+"session.meta",metatext)) return false;
  if(!logParseMeta(metatext,meta)) return false;
  info.id=id;
  info.start=meta.startMs*1000000LL;
  info.end=meta.hasEnd ? meta.endMs*1000000LL : 0;
  info.profile=meta.profile;
  info.title=meta.title;
  info.exitStatus=meta.hasExit ? (FXint)meta.exitStatus : -1;
  info.truncated=meta.dropped>0;
  info.running=logSessionActive(id);
  logListSegments(sessiondir,segments);
  for(size_t s=0; s<segments.size(); s++){
    FXString path=sessiondir+PATHSEPSTRING+segments[s];
    FXlong size=FXStat::size(path);
    if(size>0) stored+=size;
    FXFile file(path,FXIO::Reading);
    if(file.isOpen()){
      FXuchar header[64];
      FXival got=file.readBlock(header,20);
      FXTerminalLogSegmentHeader seg;
      if(got==20 && fxlogDecodeSegmentHeader(header,20,seg)){
        FXlong offset=20;
        while(offset+44<=size){
          FXTerminalLogBlockHeader block;
          FXchar bh[64];
          if(file.position(offset,FXIO::Begin)<0) break;
          if(file.readBlock(bh,44)!=44) break;
          if(!fxlogDecodeBlockHeader((const FXuchar*)bh,44,block)) break;
          if(offset+44+(FXlong)block.storedLength>size) break;
          if(!sawblock){
            firstRetained=(FXTime)block.firstMs*1000000LL;
            sawblock=true;
            }
          rows+=block.rowCount;
          offset+=44+(FXlong)block.storedLength;
          }
        }
      }
    }
  if(meta.truncatedMs>0) firstRetained=meta.truncatedMs*1000000LL;
  if(!sawblock) firstRetained=info.start;
  info.firstRetained=firstRetained;
  info.storedBytes=stored;
  info.rowCount=rows;
  return true;
  }


// Compare sessions newest first
static FXbool logInfoNewer(const FXTerminalLogInfo& a,const FXTerminalLogInfo& b){
  if(a.start!=b.start) return a.start>b.start;
  return a.id>b.id;
  }


// List sessions
FXbool FXTerminalLogStore::list(const FXTerminalLogOptions& o,std::vector<FXTerminalLogInfo>& out,FXint limit){
  FXString root=FXTerminalLogStore::directory(o);
  FXDir dir(root);
  FXString name;
  FXTerminalLogInfo info;
  out.clear();
  if(!dir.isOpen()) return false;
  while(dir.next(name)){
    if(name[0]=='.') continue;
    if(logReadSessionInfo(root,name,info)){
      out.push_back(info);
      }
    }
  std::sort(out.begin(),out.end(),logInfoNewer);
  if(limit>0 && (FXint)out.size()>limit) out.resize((size_t)limit);
  return true;
  }


// Prune old sessions
void FXTerminalLogStore::prune(const FXTerminalLogOptions& o){
  FXString root=FXTerminalLogStore::directory(o);
  std::vector<FXTerminalLogInfo> all;
  FXint keep=FXMAX(1,o.keepSessions);
  FXlong maxTotal=FXMAX(1024LL,o.maxTotalBytes);
  FXlong total=0;
  FXTime now=FXThread::time();
  if(!FXTerminalLogStore::list(o,all,0)) return;
  for(size_t i=0; i<all.size(); i++){
    FXbool drop=false;
    if((FXint)i>=keep) drop=true;
    if(drop){
      if(all[i].running) drop=false;
      else if(all[i].end==0){
        FXTime modified=FXStat::modified(root+PATHSEPSTRING+all[i].id);
        if(modified==0 || now-modified<7*24*3600*1000000000LL) drop=false;
        }
      }
    if(drop){
      FXFile::removeFiles(root+PATHSEPSTRING+all[i].id,true);
      all[i].storedBytes=0;
      }
    else{
      total+=all[i].storedBytes;
      }
    }
  // Total size guard removes the oldest finished sessions first
  if(total>maxTotal){
    for(size_t i=all.size(); i>0 && total>maxTotal; i--){
      FXTerminalLogInfo& info=all[i-1];
      if(info.running || info.storedBytes<=0) continue;
      if(info.end==0){
        FXTime modified=FXStat::modified(root+PATHSEPSTRING+info.id);
        if(modified==0 || now-modified<7*24*3600*1000000000LL) continue;
        }
      if(FXFile::removeFiles(root+PATHSEPSTRING+info.id,true)){
        total-=info.storedBytes;
        info.storedBytes=0;
        }
      }
    }
  }


// Delete one session
FXbool FXTerminalLogStore::remove(const FXTerminalLogOptions& o,const FXString& id){
  FXString root=FXTerminalLogStore::directory(o);
  if(!logValidId(id) || logSessionActive(id)) return false;
  return FXFile::removeFiles(root+PATHSEPSTRING+id,true);
  }


// Return true when a session is open in this process
FXbool FXTerminalLogStore::isActive(const FXString& id){
  return logSessionActive(id);
  }


// Delete all finished sessions
void FXTerminalLogStore::removeAll(const FXTerminalLogOptions& o){
  FXString root=FXTerminalLogStore::directory(o);
  FXDir dir(root);
  FXString name;
  if(!dir.isOpen()) return;
  while(dir.next(name)){
    if(name[0]=='.') continue;
    if(logSessionActive(name)) continue;
    FXFile::removeFiles(root+PATHSEPSTRING+name,true);
    }
  }


/*******************************************************************************/

// One queued record on the UI side
struct LogQueuedRecord {
  FXuchar  kind;
  FXlong   timeMs;
  FXString text;
  };


// One segment on disk
struct LogSegmentInfo {
  FXString name;
  FXlong   size;
  FXlong   firstMs;
  };


// Reader block entry
struct LogReadBlock {
  FXTerminalLogBlockHeader header;
  FXString path;
  };


// Worker thread calling back into the writer private state
class LogWriterWorker : public FXThread {
public:
  struct FXTerminalLogWriterPrivate *state;
  LogWriterWorker(FXTerminalLogWriterPrivate *s):state(s){}
  virtual FXint run() override;
  };


// Private state of a writer
struct FXTerminalLogWriterPrivate {
  FXMutex              mutex;
  FXSemaphore          wake;
  FXSemaphore          done;
  FXSemaphore          flushack;
  LogWriterWorker     *worker;
  FXTerminalLogOptions options;
  FXString             id;
  FXString             sessiondir;
  FXString             error;
  FXbool               stopRequested;
  FXbool               finished;
  FXbool               paused;
  FXbool               failed;
  FXbool               hasErrorFlag;
  FXuint               flushSerial;
  FXuint               flushDone;
  FXlong               queuedBytes;
  FXlong               droppedLines;
  std::deque<LogQueuedRecord> queue;
  LogMeta              meta;
  // Worker-only state
  std::vector<FXTerminalLogRecord> pending;
  FXulong              pendingRawBytes;
  FXFile               segfile;
  FXint                segSequence;
  FXlong               segSize;
  FXbool               segOpen;
  std::vector<LogSegmentInfo> segments;
  FXlong               totalStored;
  FXTerminalLogWriterPrivate():wake(0),done(0),flushack(0),worker(nullptr),stopRequested(false),finished(false),paused(false),failed(false),hasErrorFlag(false),flushSerial(0),flushDone(0),queuedBytes(0),droppedLines(0),pendingRawBytes(0),segSequence(0),segSize(0),segOpen(false),totalStored(0){}
  FXbool fail(const FXString& text);
  FXbool writeMetaSnapshot();
  FXbool openSegment(FXlong firstMs);
  FXbool writeBlockFile(const FXuchar* data,FXival length);
  FXbool flushPending(FXbool force);
  void drainQueue();
  void pruneSegments();
  FXint workerRun();
  };


// Record a write error; only the first one is kept
FXbool FXTerminalLogWriterPrivate::fail(const FXString& text){
  if(!hasErrorFlag){
    hasErrorFlag=true;
    failed=true;
    error=text;
    }
  return false;
  }


// Write all bytes to the current segment
FXbool FXTerminalLogWriterPrivate::writeBlockFile(const FXuchar* data,FXival length){
  FXival written;
  if(!segOpen) return fail("log segment is not open");
  written=segfile.writeBlock(data,length);
  if(written!=length || written<0) return fail("could not write session log");
  segSize+=length;
  return true;
  }


// Write the metadata file from a snapshot
FXbool FXTerminalLogWriterPrivate::writeMetaSnapshot(){
  LogMeta copy;
  mutex.lock();
  copy=meta;
  mutex.unlock();
  return logWriteMeta(sessiondir,copy);
  }


// Open the next segment file
FXbool FXTerminalLogWriterPrivate::openSegment(FXlong firstMs){
  FXString name;
  FXString path;
  FXTerminalLogSegmentHeader header;
  std::vector<FXuchar> bytes;
  LogSegmentInfo info;
  if(segfile.isOpen()){
    segfile.flush();
    segfile.close();
    }
  segSequence++;
  name.format("%04d.seg",segSequence);
  path=sessiondir+PATHSEPSTRING+name;
  if(!segfile.open(path,FXIO::Writing,FXIO::OwnerReadWrite)) return fail("could not create session segment");
  header.version=1;
  header.flags=0;
  header.sequence=(FXuint)segSequence;
  header.firstMs=firstMs;
  fxlogEncodeSegmentHeader(bytes,header);
  segSize=0;
  segOpen=true;
  if(!writeBlockFile(bytes.data(),(FXival)bytes.size())) return false;
  info.name=name;
  info.size=0;
  info.firstMs=firstMs;
  segments.push_back(info);
  return true;
  }


// Remove old segments beyond the per-session limit
void FXTerminalLogWriterPrivate::pruneSegments(){
  FXlong limit=FXMAX(64*1024,options.maxSessionBytes);
  while(totalStored>limit && segments.size()>1){
    LogSegmentInfo oldest=segments.front();
    FXString path=sessiondir+PATHSEPSTRING+oldest.name;
    FXlong size=FXStat::size(path);
    if(size<0) size=oldest.size;
    FXFile::remove(path);
    segments.erase(segments.begin());
    totalStored-=size;
    if(totalStored<0) totalStored=0;
    mutex.lock();
    meta.dropped+=size;
    if(!segments.empty()){
      meta.truncatedMs=segments.front().firstMs;
      if(meta.truncatedMs<=0) meta.truncatedMs=meta.startMs;
      }
    mutex.unlock();
    }
  }


// Flush pending records into compressed blocks
FXbool FXTerminalLogWriterPrivate::flushPending(FXbool force){
  if(!force && pendingRawBytes<FXLOG_BLOCK_TARGET) return true;
  while(!pending.empty()){
    std::vector<FXuchar> raw;
    std::vector<FXuchar> stored;
    std::vector<FXuchar> blockbytes;
    FXTerminalLogBlockHeader header;
    FXlong previous;
    FXuint rowcount=0;
    FXulong chunkbytes=0;
    size_t take=0;
    while(take<pending.size()){
      FXulong recsize=(FXulong)pending[take].text.length()+16;
      if(take>0 && chunkbytes+recsize>FXLOG_BLOCK_TARGET) break;
      chunkbytes+=recsize;
      take++;
      }
    header.firstMs=pending.front().timeMs;
    header.lastMs=pending.front().timeMs;
    previous=header.firstMs;
    for(size_t i=0; i<take; i++){
      const FXTerminalLogRecord& rec=pending[i];
      FXlong t=rec.timeMs;
      FXulong delta;
      if(t<previous) t=previous;
      delta=(FXulong)(t-previous);
      previous=t;
      header.lastMs=t;
      fxlogEncodeRecord(raw,rec.kind,delta,rec.text);
      if(rec.kind==FXLOG_LINE || rec.kind==FXLOG_CONTINUED || rec.kind==FXLOG_ALT_ENTER || rec.kind==FXLOG_ALT_EXIT || rec.kind==FXLOG_GAP || rec.kind==FXLOG_END || rec.kind==FXLOG_PAUSED) rowcount++;
      }
    header.recordCount=(FXuint)take;
    header.rowCount=rowcount;
    header.rawLength=(FXuint)raw.size();
    header.crc=fxlogCRC32(raw.data(),raw.size());
    if(fxHasDeflate() && fxDeflate(raw.data(),raw.size(),stored,6)){
      header.method=1;
      header.storedLength=(FXuint)stored.size();
      }
    else{
      header.method=0;
      header.storedLength=header.rawLength;
      stored=raw;
      }
    if(!segOpen){
      if(!openSegment(header.firstMs)){ pending.clear(); pendingRawBytes=0; return false; }
      }
    fxlogEncodeBlockHeader(blockbytes,header);
    if(!writeBlockFile(blockbytes.data(),(FXival)blockbytes.size()) ||
       !writeBlockFile(stored.data(),(FXival)stored.size())){
      pending.clear();
      pendingRawBytes=0;
      return false;
      }
    totalStored+=blockbytes.size()+stored.size();
    if(!segments.empty()){
      segments.back().size=segSize;
      segments.back().firstMs=header.firstMs;
      }
    pending.erase(pending.begin(),pending.begin()+(FXival)take);
    pendingRawBytes = (pendingRawBytes>chunkbytes) ? pendingRawBytes-chunkbytes : 0;
    // Move to the next segment when the current one reaches one eighth of the limit
    FXlong threshold=FXMAX(4096,options.maxSessionBytes/8);
    if(segSize>=threshold){
      segfile.flush();
      segfile.close();
      segOpen=false;
      pruneSegments();
      writeMetaSnapshot();
      }
    else if(!segments.empty() && totalStored>options.maxSessionBytes){
      pruneSegments();
      }
    if(!force && pendingRawBytes<FXLOG_BLOCK_TARGET) break;
    }
  return true;
  }

// Move queued records from the UI queue into the worker pending list
void FXTerminalLogWriterPrivate::drainQueue(){
  std::deque<LogQueuedRecord> batch;
  mutex.lock();
  batch.swap(queue);
  queuedBytes=0;
  mutex.unlock();
  for(size_t i=0; i<batch.size(); i++){
    FXTerminalLogRecord rec;
    FXlong t=batch[i].timeMs;
    if(!pending.empty() && t<pending.back().timeMs) t=pending.back().timeMs;
    rec.kind=batch[i].kind;
    rec.timeMs=t;
    rec.text=batch[i].text;
    pendingRawBytes+=(FXulong)batch[i].text.length()+16;
    pending.push_back(rec);
    }
  }


// Worker thread main loop
FXint FXTerminalLogWriterPrivate::workerRun(){
  FXbool stop=false;
  while(true){
    FXbool needflush=false;
    FXbool hasrecords=false;
    FXlong oldest=0;
    wake.wait((FXTime)100000000LL);
    drainQueue();
    if(!pending.empty()){
      hasrecords=true;
      oldest=pending.front().timeMs;
      if(pendingRawBytes>=FXLOG_BLOCK_TARGET) needflush=true;
      }
    mutex.lock();
    stop=stopRequested;
    if(flushSerial>flushDone) needflush=true;
    if(hasrecords && !stop){
      FXlong now=FXThread::time()/1000000LL;
      if(now-oldest>=5000) needflush=true;
      }
    mutex.unlock();
    if(stop) needflush=true;
    if(needflush){
      if(!failed) flushPending(true);
      }
    mutex.lock();
    if(flushSerial>flushDone){
      flushDone=flushSerial;
      mutex.unlock();
      if(!failed) writeMetaSnapshot();
      flushack.post();
      }
    else{
      mutex.unlock();
      }
    if(stop && queue.empty() && pending.empty()) break;
    if(failed && stop && queue.empty()) break;
    }
  // Close the current segment and finish the session
  if(!failed){
    flushPending(true);
    if(segOpen){
      segfile.flush();
      segfile.close();
      segOpen=false;
      }
    mutex.lock();
    meta.endMs=FXThread::time()/1000000LL;
    meta.hasEnd=true;
    if(meta.exitStatus>=-1){
      meta.hasExit=true;
      }
    mutex.unlock();
    writeMetaSnapshot();
    }
  logUnregisterActive(id);
  done.post();
  return 0;
  }


FXint LogWriterWorker::run(){
  return state->workerRun();
  }


/*******************************************************************************/

// Construct writer
FXTerminalLogWriter::FXTerminalLogWriter():priv(new FXTerminalLogWriterPrivate()){
  }


// Open a session
FXbool FXTerminalLogWriter::open(const FXTerminalLogOptions& options,const FXString& profile,const FXString& shell,const FXString& cwd,const FXString& term,const FXString& encoding,FXint columns,FXint rows,const FXString& title){
  FXlong now=FXThread::time()/1000000LL;
  FXString root=FXTerminalLogStore::directory(options);
  FXString id;
  FXString sessiondir;
  FXint tries;
  if(!options.enabled) return false;
  if(!FXDir::createDirectories(root,FXIO::OwnerFull)){
    priv->hasErrorFlag=true;
    priv->failed=true;
    priv->error="could not create session log directory";
    return false;
    }
  priv->options=options;
  priv->options.maxSessionBytes=FXMAX(64*1024,options.maxSessionBytes);
  priv->options.keepSessions=FXCLAMP(1,options.keepSessions,200);
  priv->options.maxTotalBytes=FXMAX(1024*1024,options.maxTotalBytes);
  id=FXSystem::universalTime(now*1000000LL,"%Y%m%dT%H%M%SZ");
  for(tries=0; tries<256; tries++){
    FXString suffix;
    suffix.format("-%04x",(FXuint)((now+tries*7919)^(FXProcess::current()*2654435761U))&0xFFFF);
    sessiondir=root+PATHSEPSTRING+id+suffix;
    if(!FXStat::exists(sessiondir)){
      id+=suffix;
      break;
      }
    }
  if(tries>=256){
    priv->hasErrorFlag=true;
    priv->failed=true;
    priv->error="could not allocate a session directory";
    return false;
    }
  if(!FXDir::create(sessiondir,FXIO::OwnerFull)){
    priv->hasErrorFlag=true;
    priv->failed=true;
    priv->error="could not create session directory";
    return false;
    }
  priv->id=id;
  priv->sessiondir=sessiondir;
  priv->meta.id=id;
  priv->meta.profile=profile;
  priv->meta.shell=shell;
  priv->meta.cwd=cwd;
  priv->meta.term=term;
  priv->meta.encoding=encoding;
  priv->meta.title=title;
  priv->meta.host=FXSystem::getHostName();
  priv->meta.startMs=now;
  priv->meta.columns=columns;
  priv->meta.rows=rows;
  priv->meta.truncatedMs=0;
  priv->meta.dropped=0;
  if(!logWriteMeta(sessiondir,priv->meta)){
    priv->hasErrorFlag=true;
    priv->failed=true;
    priv->error="could not write session metadata";
    FXFile::removeFiles(sessiondir,true);
    return false;
    }
  logRegisterActive(id);
  priv->worker=new LogWriterWorker(priv);
  if(!priv->worker->start()){
    delete priv->worker;
    priv->worker=nullptr;
    logUnregisterActive(id);
    priv->hasErrorFlag=true;
    priv->failed=true;
    priv->error="could not start log writer";
    return false;
    }
  FXTerminalLogStore::prune(options);
  return true;
  }


// Flush and finish the session
void FXTerminalLogWriter::close(FXint exitStatus){
  FXTerminalLogWriterPrivate *p=priv;
  LogQueuedRecord rec;
  FXlong now=FXThread::time()/1000000LL;
  if(!p || p->finished) return;
  p->mutex.lock();
  if(p->finished){
    p->mutex.unlock();
    return;
    }
  p->finished=true;
  rec.kind=FXLOG_END;
  rec.timeMs=now;
  rec.text=FXString::value(exitStatus);
  p->queue.push_back(rec);
  p->queuedBytes+=(FXlong)rec.text.length()+16;
  p->meta.endMs=now;
  p->meta.hasEnd=true;
  p->meta.exitStatus=exitStatus;
  p->meta.hasExit=true;
  p->stopRequested=true;
  p->mutex.unlock();
  p->wake.post();
  if(p->worker){
    if(p->done.wait((FXTime)2000000000LL)){
      p->worker->join();
      delete p->worker;
      p->worker=nullptr;
      }
    else{
      p->worker->detach();
      p->worker=nullptr;
      }
    FXTerminalLogStore::prune(p->options);
    }
  }


// Return true while open
FXbool FXTerminalLogWriter::isOpen() const {
  return priv && !priv->id.empty() && !priv->finished;
  }


// Return true when paused
FXbool FXTerminalLogWriter::isPaused() const {
  return priv && priv->paused;
  }


// Pause or resume
void FXTerminalLogWriter::setPaused(FXbool paused){
  FXTerminalLogWriterPrivate *p=priv;
  LogQueuedRecord rec;
  FXbool changed=false;
  if(!p) return;
  p->mutex.lock();
  if(!p->finished && !p->stopRequested && p->paused!=paused){
    p->paused=paused;
    rec.kind=FXLOG_PAUSED;
    rec.timeMs=FXThread::time()/1000000LL;
    rec.text=paused ? "off" : "on";
    p->queue.push_back(rec);
    p->queuedBytes+=(FXlong)rec.text.length()+16;
    changed=true;
    }
  p->mutex.unlock();
  if(changed) p->wake.post();
  }


// Return session id
FXString FXTerminalLogWriter::getId() const {
  return priv ? priv->id : FXString::null;
  }


// Return session directory
FXString FXTerminalLogWriter::getDirectory() const {
  return priv ? priv->sessiondir : FXString::null;
  }


// Enqueue one record
void FXTerminalLogWriter::record(FXint kind,FXTime time,const FXString& text){
  FXTerminalLogWriterPrivate *p=priv;
  LogQueuedRecord rec;
  if(!p) return;
  p->mutex.lock();
  if(p->finished || p->stopRequested || p->paused || p->hasErrorFlag){
    p->mutex.unlock();
    return;
    }
  if(p->queuedBytes+(FXlong)text.length()+16>(FXlong)FXLOG_QUEUE_LIMIT){
    if(kind==FXLOG_LINE) p->droppedLines++;
    p->mutex.unlock();
    return;
    }
  if(p->droppedLines>0){
    LogQueuedRecord gap;
    gap.kind=FXLOG_GAP;
    gap.timeMs=time/1000000LL;
    gap.text=FXString::value(p->droppedLines);
    p->queue.push_back(gap);
    p->queuedBytes+=(FXlong)gap.text.length()+16;
    p->droppedLines=0;
    }
  rec.kind=(FXuchar)kind;
  rec.timeMs=time/1000000LL;
  rec.text=text;
  p->queue.push_back(rec);
  p->queuedBytes+=(FXlong)text.length()+16;
  p->mutex.unlock();
  p->wake.post();
  }


// Append one logical line
void FXTerminalLogWriter::line(FXTime time,const FXString& text,FXbool continued){
  if(text.length()>(FXint)FXLOG_LINE_LIMIT){
    FXint offset=0;
    FXbool first=!continued;
    while(offset<text.length()){
      FXint chunk=FXMIN((FXint)FXLOG_LINE_LIMIT,text.length()-offset);
      record(first ? FXLOG_LINE : FXLOG_CONTINUED,time,text.mid(offset,chunk));
      first=false;
      offset+=chunk;
      }
    }
  else{
    record(continued ? FXLOG_CONTINUED : FXLOG_LINE,time,text);
    }
  }


// Update last title and cwd
void FXTerminalLogWriter::updateInfo(const FXString& title,const FXString& cwd){
  FXTerminalLogWriterPrivate *p=priv;
  if(!p) return;
  p->mutex.lock();
  p->meta.title=title;
  p->meta.cwd=cwd;
  p->mutex.unlock();
  }


// Flush queued records
void FXTerminalLogWriter::flush(){
  FXTerminalLogWriterPrivate *p=priv;
  FXuint target;
  if(!p || !p->worker || p->finished) return;
  p->mutex.lock();
  p->flushSerial++;
  target=p->flushSerial;
  p->mutex.unlock();
  p->wake.post();
  while(true){
    FXbool done;
    if(!p->flushack.wait((FXTime)2000000000LL)) break;
    p->mutex.lock();
    done=p->flushDone>=target;
    p->mutex.unlock();
    if(done) break;
    }
  }


// Return true when logging failed
FXbool FXTerminalLogWriter::hasError() const {
  return priv && priv->hasErrorFlag;
  }


// Return last error
FXString FXTerminalLogWriter::getError() const {
  return priv ? priv->error : FXString::null;
  }


// Destructor
FXTerminalLogWriter::~FXTerminalLogWriter(){
  close(-1);
  delete priv;
  priv=nullptr;
  }


/*******************************************************************************/

// Private state of a reader
struct FXTerminalLogReaderPrivate {
  FXTerminalLogOptions options;
  FXString id;
  FXString sessiondir;
  LogMeta meta;
  std::vector<LogReadBlock> blocks;
  std::vector<FXlong> firstRows;
  FXlong totalRows;
  FXTerminalLogReaderPrivate():totalRows(0){}
  };


// Construct a reader
FXTerminalLogReader::FXTerminalLogReader():priv(new FXTerminalLogReaderPrivate()){
  }


// Close the reader
void FXTerminalLogReader::close(){
  if(priv){
    priv->id.clear();
    priv->sessiondir.clear();
    priv->blocks.clear();
    priv->firstRows.clear();
    priv->totalRows=0;
    }
  }


// Open a session
FXbool FXTerminalLogReader::open(const FXTerminalLogOptions& o,const FXString& id){
  FXString root=FXTerminalLogStore::directory(o);
  FXString sessiondir=root+PATHSEPSTRING+id;
  FXString metatext;
  std::vector<FXString> segments;
  LogMeta meta;
  if(!logValidId(id)) return false;
  if(!FXStat::isDirectory(sessiondir)) return false;
  if(!logReadFile(sessiondir+PATHSEPSTRING+"session.meta",metatext)) return false;
  if(!logParseMeta(metatext,meta)) return false;
  priv->options=o;
  priv->id=id;
  priv->sessiondir=sessiondir;
  priv->meta=meta;
  priv->blocks.clear();
  priv->firstRows.clear();
  priv->totalRows=0;
  logListSegments(sessiondir,segments);
  for(size_t s=0; s<segments.size(); s++){
    FXString path=sessiondir+PATHSEPSTRING+segments[s];
    FXlong size=FXStat::size(path);
    FXFile file(path,FXIO::Reading);
    FXuchar header[64];
    FXTerminalLogSegmentHeader seg;
    FXlong offset=20;
    if(size<20 || !file.isOpen()) continue;
    if(file.readBlock(header,20)!=20) continue;
    if(!fxlogDecodeSegmentHeader(header,20,seg)) continue;
    while(offset+44<=size){
      FXTerminalLogBlockHeader block;
      FXchar bh[64];
      LogReadBlock entry;
      if(file.position(offset,FXIO::Begin)<0) break;
      if(file.readBlock(bh,44)!=44) break;
      if(!fxlogDecodeBlockHeader((const FXuchar*)bh,44,block)) break;
      if(offset+44+(FXlong)block.storedLength>size) break;
      if(block.rawLength>FXLOG_MAXRAW) break;
      block.fileIndex=(FXint)s;
      block.fileOffset=offset;
      block.fileLength=size;
      entry.header=block;
      entry.path=path;
      priv->blocks.push_back(entry);
      priv->firstRows.push_back(priv->totalRows);
      priv->totalRows+=block.rowCount;
      offset+=44+(FXlong)block.storedLength;
      }
    }
  return true;
  }


// Return true when a session is open
FXbool FXTerminalLogReader::isOpen() const {
  return priv && !priv->id.empty();
  }


// Block count
FXint FXTerminalLogReader::blockCount() const {
  return priv ? (FXint)priv->blocks.size() : 0;
  }


// Session id
FXString FXTerminalLogReader::getId() const {
  return priv ? priv->id : FXString::null;
  }


// Session title
FXString FXTerminalLogReader::getTitle() const {
  return priv ? priv->meta.title : FXString::null;
  }


// Session profile
FXString FXTerminalLogReader::getProfile() const {
  return priv ? priv->meta.profile : FXString::null;
  }


// Session start
FXTime FXTerminalLogReader::getStart() const {
  return priv ? priv->meta.startMs*1000000LL : 0;
  }


// Session end
FXTime FXTerminalLogReader::getEnd() const {
  return priv ? priv->meta.endMs*1000000LL : 0;
  }


// Truncated flag
FXbool FXTerminalLogReader::isTruncated() const {
  return priv && (priv->meta.truncatedMs>0 || priv->meta.dropped>0);
  }


// No end record
FXbool FXTerminalLogReader::isRunningOrCrashed() const {
  return priv && !priv->meta.hasEnd;
  }


// Total rows
FXlong FXTerminalLogReader::getRowCount() const {
  return priv ? priv->totalRows : 0;
  }


// First timestamp of block
FXTime FXTerminalLogReader::blockFirst(FXint block) const {
  if(!priv || block<0 || block>=(FXint)priv->blocks.size()) return 0;
  return priv->blocks[block].header.firstMs*1000000LL;
  }


// Last timestamp of block
FXTime FXTerminalLogReader::blockLast(FXint block) const {
  if(!priv || block<0 || block>=(FXint)priv->blocks.size()) return 0;
  return priv->blocks[block].header.lastMs*1000000LL;
  }


// Rows in block
FXint FXTerminalLogReader::blockRows(FXint block) const {
  if(!priv || block<0 || block>=(FXint)priv->blocks.size()) return 0;
  return (FXint)priv->blocks[block].header.rowCount;
  }


// Rows before block
FXlong FXTerminalLogReader::blockFirstRow(FXint block) const {
  if(!priv || block<0 || block>=(FXint)priv->blocks.size()) return 0;
  return priv->firstRows[block];
  }


// Find block for time
FXint FXTerminalLogReader::findBlock(FXTime t) const {
  FXint low=0;
  FXint high;
  FXint last;
  if(!priv || priv->blocks.empty()) return -1;
  last=(FXint)priv->blocks.size()-1;
  high=last;
  if(t<blockFirst(0)) return -1;
  if(t>blockLast(last)) return -1;
  while(low<=high){
    FXint mid=(low+high)/2;
    if(blockLast(mid)<t) low=mid+1;
    else if(blockFirst(mid)>t) high=mid-1;
    else return mid;
    }
  if(low<0) low=0;
  if(low>last) low=last;
  return low;
  }


// Find block for row
FXint FXTerminalLogReader::findBlockOfRow(FXlong row) const {
  FXint low=0;
  FXint high;
  FXint result=-1;
  if(!priv || priv->blocks.empty() || row<0 || row>=priv->totalRows) return -1;
  high=(FXint)priv->blocks.size()-1;
  while(low<=high){
    FXint mid=(low+high)/2;
    FXlong first=priv->firstRows[mid];
    FXlong rows=priv->blocks[mid].header.rowCount;
    if(row<first) high=mid-1;
    else if(row>=first+rows) low=mid+1;
    else{
      result=mid;
      break;
      }
    }
  if(result<0 && low<(FXint)priv->blocks.size()) result=low;
  return result;
  }


// Read one block
FXbool FXTerminalLogReader::readBlock(FXint block,std::vector<FXTerminalLogLine>& lines){
  LogReadBlock *entry;
  FXFile file;
  std::vector<FXuchar> payload;
  std::vector<FXuchar> raw;
  FXival got;
  std::vector<FXTerminalLogRecord> records;
  lines.clear();
  if(!priv || block<0 || block>=(FXint)priv->blocks.size()) return false;
  entry=&priv->blocks[block];
  file.open(entry->path,FXIO::Reading);
  if(!file.isOpen()) return false;
  if(file.position(entry->header.fileOffset+44,FXIO::Begin)<0) return false;
  payload.resize(entry->header.storedLength);
  if(payload.size()>0){
    got=file.readBlock(payload.data(),(FXival)payload.size());
    if(got!=(FXival)payload.size()) return false;
    }
  if(entry->header.method==1){
    if(!fxInflate(payload.data(),payload.size(),entry->header.rawLength,raw,(FXuval)FXLOG_MAXRAW)) return false;
    }
  else{
    if(payload.size()!=entry->header.rawLength) return false;
    raw.swap(payload);
    }
  if(fxlogCRC32(raw.data(),raw.size())!=entry->header.crc) return false;
  if(!fxlogDecodeRecords(raw,entry->header.firstMs,records)) return false;
  for(size_t i=0; i<records.size(); i++){
    FXTerminalLogLine line;
    line.kind=records[i].kind;
    line.time=(FXTime)records[i].timeMs*1000000LL;
    line.text=records[i].text;
    lines.push_back(line);
    }
  return true;
  }


// Destructor
FXTerminalLogReader::~FXTerminalLogReader(){
  delete priv;
  priv=nullptr;
  }

}

/*******************************************************************************/
