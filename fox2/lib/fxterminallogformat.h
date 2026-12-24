/********************************************************************************
*                                                                               *
*        T e r m i n a l   L o g   F o r m a t                                *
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
#ifndef FXTERMINALLOGFORMAT_H
#define FXTERMINALLOGFORMAT_H

#ifndef FXDEFS_H
#include "fxdefs.h"
#endif

#ifndef FXSTRING_H
#include "FXString.h"
#endif

#ifndef FXTERMINALLOG_H
#include "FXTerminalLog.h"
#endif

#include <vector>


namespace FX {


/// Header of a segment file
struct FXTerminalLogSegmentHeader {
  FXushort version;
  FXushort flags;
  FXuint   sequence;
  FXlong   firstMs;
  FXTerminalLogSegmentHeader():version(1),flags(0),sequence(0),firstMs(0){}
  };


/// Header of one compressed block
struct FXTerminalLogBlockHeader {
  FXint    fileIndex;
  FXlong   fileOffset;
  FXlong   fileLength;
  FXuchar  method;
  FXuint   storedLength;
  FXuint   rawLength;
  FXuint   crc;
  FXlong   firstMs;
  FXlong   lastMs;
  FXuint   recordCount;
  FXuint   rowCount;
  FXTerminalLogBlockHeader():fileIndex(-1),fileOffset(0),fileLength(0),method(0),storedLength(0),rawLength(0),crc(0),firstMs(0),lastMs(0),recordCount(0),rowCount(0){}
  };


/// One decoded record
struct FXTerminalLogRecord {
  FXuchar  kind;
  FXlong   timeMs;
  FXString text;
  };


// Little endian encoding helpers
extern void fxlogPutU16(std::vector<FXuchar>& out,FXuint value);
extern void fxlogPutU32(std::vector<FXuchar>& out,FXuint value);
extern void fxlogPutU64(std::vector<FXuchar>& out,FXulong value);
extern void fxlogPutVarint(std::vector<FXuchar>& out,FXulong value);

// Little endian decoding helpers; return false when out of data
extern FXbool fxlogGetU8(const FXuchar* data,FXival length,FXival& offset,FXuint& value);
extern FXbool fxlogGetU16(const FXuchar* data,FXival length,FXival& offset,FXuint& value);
extern FXbool fxlogGetU32(const FXuchar* data,FXival length,FXival& offset,FXuint& value);
extern FXbool fxlogGetU64(const FXuchar* data,FXival length,FXival& offset,FXulong& value);
extern FXbool fxlogGetVarint(const FXuchar* data,FXival length,FXival& offset,FXulong& value);

// Serialize a segment header
extern void fxlogEncodeSegmentHeader(std::vector<FXuchar>& out,const FXTerminalLogSegmentHeader& header);

// Parse a segment header; returns false when invalid
extern FXbool fxlogDecodeSegmentHeader(const FXuchar* data,FXival length,FXTerminalLogSegmentHeader& header);

// Serialize a block header
extern void fxlogEncodeBlockHeader(std::vector<FXuchar>& out,const FXTerminalLogBlockHeader& header);

// Parse a block header; returns false when invalid
extern FXbool fxlogDecodeBlockHeader(const FXuchar* data,FXival length,FXTerminalLogBlockHeader& header);

// Append one record to a raw block payload; deltaMs is relative to the previous record
extern void fxlogEncodeRecord(std::vector<FXuchar>& out,FXuchar kind,FXulong deltaMs,const FXString& text);

// Decode all records of a raw block payload; firstMs is the block base time
extern FXbool fxlogDecodeRecords(const std::vector<FXuchar>& raw,FXlong firstMs,std::vector<FXTerminalLogRecord>& records);

// Compute the CRC32 of a byte buffer
extern FXuint fxlogCRC32(const FXuchar* data,FXuval length);

}

#endif
