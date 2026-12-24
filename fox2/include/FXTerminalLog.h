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
#ifndef FXTERMINALLOG_H
#define FXTERMINALLOG_H

#ifndef FXDEFS_H
#include "fxdefs.h"
#endif

#ifndef FXSTRING_H
#include "FXString.h"
#endif

#include <vector>


namespace FX {


class FXTerminalLogWriterPrivate;
class FXTerminalLogReaderPrivate;


/// Session log record kinds
enum FXTerminalLogKind {
  FXLOG_LINE       = 0,        /// Logical line
  FXLOG_CONTINUED  = 1,        /// Continuation of an over-long line
  FXLOG_ALT_ENTER  = 2,        /// Alternate screen entered; text is the title
  FXLOG_ALT_EXIT   = 3,        /// Alternate screen left
  FXLOG_TITLE      = 4,        /// Window title
  FXLOG_DIRECTORY  = 5,        /// Working directory
  FXLOG_RESIZE     = 6,        /// Resize, text is COLSxROWS
  FXLOG_GAP        = 7,        /// Some lines were not logged
  FXLOG_END        = 8,        /// Session ended; text is exit status
  FXLOG_PAUSED     = 9         /// Logging paused or resumed; text is off or on
  };


/// Settings describing where and how session logs are kept
struct FXAPI FXTerminalLogOptions {
  FXString directory;        /// Root of the sessions, empty means the state directory
  FXlong   maxSessionBytes;  /// Per-session limit in stored bytes
  FXint    keepSessions;     /// Number of sessions kept
  FXlong   maxTotalBytes;    /// Total size guard in stored bytes
  FXbool   enabled;          /// Master switch
  FXTerminalLogOptions():maxSessionBytes(1024*1024),keepSessions(20),maxTotalBytes(64*1024*1024),enabled(true){}
  };


/// One row of the session list
struct FXAPI FXTerminalLogInfo {
  FXString id;
  FXTime   start;
  FXTime   end;              // 0 while running or after a crash
  FXTime   firstRetained;    // Start of the content still on disk
  FXString profile;
  FXString title;
  FXlong   storedBytes;
  FXlong   rowCount;         // Sum of the block headers, without inflating
  FXint    exitStatus;       // -1 unknown
  FXbool   running;          // Open in this process
  FXbool   truncated;
  };


/// One decoded log record
struct FXAPI FXTerminalLogLine {
  FXint    kind;
  FXTime   time;
  FXString text;
  };


/**
* Writes one session transcript. The UI thread only queues records; a writer
* thread packs blocks, compresses them and writes the segment files. One
* writer may be attached to a terminal view; detaching the tab keeps it.
*/
class FXAPI FXTerminalLogWriter {
private:
  FXTerminalLogWriterPrivate *priv;
private:
  FXTerminalLogWriter(const FXTerminalLogWriter&);
  FXTerminalLogWriter& operator=(const FXTerminalLogWriter&);
public:

  /// Construct a writer
  FXTerminalLogWriter();

  /// Open the session directory; returns false when logging cannot start
  FXbool open(const FXTerminalLogOptions& options,const FXString& profile,const FXString& shell,const FXString& cwd,const FXString& term,const FXString& encoding,FXint columns,FXint rows,const FXString& title);

  /// Flush and finish the session with the given child exit status (-1 unknown)
  void close(FXint exitStatus=-1);

  /// Return true while the session is open
  FXbool isOpen() const;

  /// Return true when logging of this session is paused
  FXbool isPaused() const;

  /// Pause or resume logging, adding a marker record
  void setPaused(FXbool paused);

  /// Return the session id, or empty when not open
  FXString getId() const;

  /// Return the session directory, or empty when not open
  FXString getDirectory() const;

  /// Append one record; time is in nanoseconds since the Unix epoch
  void record(FXint kind,FXTime time,const FXString& text);

  /// Append one logical line
  void line(FXTime time,const FXString& text,FXbool continued=false);

  /// Update the last title and working directory stored in session.meta
  void updateInfo(const FXString& title,const FXString& cwd);

  /// Flush queued records to disk
  void flush();

  /// Return true when a write error stopped logging
  FXbool hasError() const;

  /// Return the last write error
  FXString getError() const;

  /// Destructor
  ~FXTerminalLogWriter();
  };


/// Session directory store: list, prune and delete
class FXAPI FXTerminalLogStore {
public:

  /// Return the directory holding sessions for these options
  static FXString directory(const FXTerminalLogOptions& o);

  /// List sessions, newest first; limit <= 0 lists all
  static FXbool list(const FXTerminalLogOptions& o,std::vector<FXTerminalLogInfo>& out,FXint limit=20);

  /// Apply the count and total-size retention limits
  static void prune(const FXTerminalLogOptions& o);

  /// Delete one finished session
  static FXbool remove(const FXTerminalLogOptions& o,const FXString& id);

  /// Delete every finished session, keeping running ones
  static void removeAll(const FXTerminalLogOptions& o);

  /// Return true when a session is open in this process
  static FXbool isActive(const FXString& id);
  };


/// Read one session
class FXAPI FXTerminalLogReader {
private:
  FXTerminalLogReaderPrivate *priv;
private:
  FXTerminalLogReader(const FXTerminalLogReader&);
  FXTerminalLogReader& operator=(const FXTerminalLogReader&);
public:

  /// Construct a reader
  FXTerminalLogReader();

  /// Open a session by id
  FXbool open(const FXTerminalLogOptions& o,const FXString& id);

  /// Close the reader
  void close();

  /// Return true when a session is open
  FXbool isOpen() const;

  /// Return number of readable blocks
  FXint blockCount() const;

  /// Return the session id
  FXString getId() const;

  /// Return the session title from session.meta
  FXString getTitle() const;

  /// Return the session profile from session.meta
  FXString getProfile() const;

  /// Return the session start time in nanoseconds, or 0
  FXTime getStart() const;

  /// Return the session end time in nanoseconds, or 0 while running/crashed
  FXTime getEnd() const;

  /// Return true when session.meta records old content being dropped
  FXbool isTruncated() const;

  /// Return true when session.meta has no end record
  FXbool isRunningOrCrashed() const;

  /// Total rows over all blocks
  FXlong getRowCount() const;

  /// First timestamp of block, from headers only
  FXTime blockFirst(FXint block) const;

  /// Last timestamp of block, from headers only
  FXTime blockLast(FXint block) const;

  /// Number of rows in block
  FXint blockRows(FXint block) const;

  /// Total rows before block
  FXlong blockFirstRow(FXint block) const;

  /// Find block containing or following time; -1 when out of range
  FXint findBlock(FXTime t) const;

  /// Find block containing row; -1 when out of range
  FXint findBlockOfRow(FXlong row) const;

  /// Read and decompress one block; verifies CRC and record bounds
  FXbool readBlock(FXint block,std::vector<FXTerminalLogLine>& lines);

  /// Destructor
  ~FXTerminalLogReader();
  };

}

#endif
