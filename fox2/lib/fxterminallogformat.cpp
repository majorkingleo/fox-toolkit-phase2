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
#include "xincs.h"
#include "fxver.h"
#include "fxdefs.h"
#include "FXString.h"
#include "fxcrc.h"
#include "fxterminallogformat.h"

using namespace FX;

/*******************************************************************************/

namespace FX {

// Maximum raw block size accepted by the reader
static const FXuval FXLOG_MAXRAW=16*1024*1024;

// Segment magic
static const FXuchar FXLOG_SEGMAGIC[4]={'F','X','T','L'};
// Block magic
static const FXuchar FXLOG_BLKMAGIC[4]={'B','L','K','1'};

// Segment header size
static const FXival FXLOG_SEGHEADERSIZE=20;
// Block header size
static const FXival FXLOG_BLKHEADERSIZE=44;


// Write little endian 16 bit
void fxlogPutU16(std::vector<FXuchar>& out,FXuint value){
  out.push_back((FXuchar)(value&0xFF));
  out.push_back((FXuchar)((value>>8)&0xFF));
  }


// Write little endian 32 bit
void fxlogPutU32(std::vector<FXuchar>& out,FXuint value){
  out.push_back((FXuchar)(value&0xFF));
  out.push_back((FXuchar)((value>>8)&0xFF));
  out.push_back((FXuchar)((value>>16)&0xFF));
  out.push_back((FXuchar)((value>>24)&0xFF));
  }


// Write little endian 64 bit
void fxlogPutU64(std::vector<FXuchar>& out,FXulong value){
  for(FXint i=0; i<8; i++) out.push_back((FXuchar)((value>>(8*i))&0xFF));
  }


// Write unsigned varint
void fxlogPutVarint(std::vector<FXuchar>& out,FXulong value){
  while(value>=0x80){
    out.push_back((FXuchar)((value&0x7F)|0x80));
    value>>=7;
    }
  out.push_back((FXuchar)value);
  }


// Read one byte
FXbool fxlogGetU8(const FXuchar* data,FXival length,FXival& offset,FXuint& value){
  if(offset<0 || offset>=length) return false;
  value=data[offset++];
  return true;
  }


// Read little endian 16 bit
FXbool fxlogGetU16(const FXuchar* data,FXival length,FXival& offset,FXuint& value){
  if(offset<0 || offset+2>length) return false;
  value=(FXuint)data[offset] | ((FXuint)data[offset+1]<<8);
  offset+=2;
  return true;
  }


// Read little endian 32 bit
FXbool fxlogGetU32(const FXuchar* data,FXival length,FXival& offset,FXuint& value){
  if(offset<0 || offset+4>length) return false;
  value=(FXuint)data[offset] | ((FXuint)data[offset+1]<<8) | ((FXuint)data[offset+2]<<16) | ((FXuint)data[offset+3]<<24);
  offset+=4;
  return true;
  }


// Read little endian 64 bit
FXbool fxlogGetU64(const FXuchar* data,FXival length,FXival& offset,FXulong& value){
  value=0;
  if(offset<0 || offset+8>length) return false;
  for(FXint i=7; i>=0; i--) value=(value<<8) | data[offset+i];
  offset+=8;
  return true;
  }


// Read unsigned varint
FXbool fxlogGetVarint(const FXuchar* data,FXival length,FXival& offset,FXulong& value){
  FXuint byte;
  FXint shift=0;
  value=0;
  while(true){
    if(!fxlogGetU8(data,length,offset,byte)) return false;
    value |= ((FXulong)(byte&0x7F))<<shift;
    if((byte&0x80)==0) break;
    shift+=7;
    if(shift>63) return false;
    }
  return true;
  }


// Serialize segment header
void fxlogEncodeSegmentHeader(std::vector<FXuchar>& out,const FXTerminalLogSegmentHeader& header){
  out.insert(out.end(),FXLOG_SEGMAGIC,FXLOG_SEGMAGIC+4);
  fxlogPutU16(out,header.version);
  fxlogPutU16(out,header.flags);
  fxlogPutU32(out,header.sequence);
  fxlogPutU64(out,(FXulong)header.firstMs);
  }


// Parse segment header
FXbool fxlogDecodeSegmentHeader(const FXuchar* data,FXival length,FXTerminalLogSegmentHeader& header){
  FXival offset=0;
  FXuint version,flags,sequence;
  FXulong first;
  if(length<FXLOG_SEGHEADERSIZE) return false;
  if(memcmp(data,FXLOG_SEGMAGIC,4)!=0) return false;
  offset=4;
  if(!fxlogGetU16(data,length,offset,version)) return false;
  if(!fxlogGetU16(data,length,offset,flags)) return false;
  if(!fxlogGetU32(data,length,offset,sequence)) return false;
  if(!fxlogGetU64(data,length,offset,first)) return false;
  if(version!=1) return false;
  header.version=(FXushort)version;
  header.flags=(FXushort)flags;
  header.sequence=sequence;
  header.firstMs=(FXlong)first;
  return true;
  }


// Serialize block header
void fxlogEncodeBlockHeader(std::vector<FXuchar>& out,const FXTerminalLogBlockHeader& header){
  out.insert(out.end(),FXLOG_BLKMAGIC,FXLOG_BLKMAGIC+4);
  out.push_back(header.method);
  out.push_back(0);
  fxlogPutU16(out,0);
  fxlogPutU32(out,header.storedLength);
  fxlogPutU32(out,header.rawLength);
  fxlogPutU32(out,header.crc);
  fxlogPutU64(out,(FXulong)header.firstMs);
  fxlogPutU64(out,(FXulong)header.lastMs);
  fxlogPutU32(out,header.recordCount);
  fxlogPutU32(out,header.rowCount);
  }


// Parse block header
FXbool fxlogDecodeBlockHeader(const FXuchar* data,FXival length,FXTerminalLogBlockHeader& header){
  FXival offset=0;
  FXuint byte,reserved,stored,raw,crc,records,rows;
  FXulong first,last;
  if(length<FXLOG_BLKHEADERSIZE) return false;
  if(memcmp(data,FXLOG_BLKMAGIC,4)!=0) return false;
  offset=4;
  if(!fxlogGetU8(data,length,offset,byte)) return false;
  header.method=(FXuchar)byte;
  if(!fxlogGetU8(data,length,offset,reserved)) return false;
  if(!fxlogGetU16(data,length,offset,reserved)) return false;
  if(!fxlogGetU32(data,length,offset,stored)) return false;
  if(!fxlogGetU32(data,length,offset,raw)) return false;
  if(!fxlogGetU32(data,length,offset,crc)) return false;
  if(!fxlogGetU64(data,length,offset,first)) return false;
  if(!fxlogGetU64(data,length,offset,last)) return false;
  if(!fxlogGetU32(data,length,offset,records)) return false;
  if(!fxlogGetU32(data,length,offset,rows)) return false;
  if(header.method!=0 && header.method!=1) return false;
  if((FXuval)raw>FXLOG_MAXRAW) return false;
  if(header.method==1 && stored>raw+raw/100+4096) return false;
  header.storedLength=stored;
  header.rawLength=raw;
  header.crc=crc;
  header.firstMs=(FXlong)first;
  header.lastMs=(FXlong)last;
  header.recordCount=records;
  header.rowCount=rows;
  return true;
  }


// Append one record to a raw block payload
void fxlogEncodeRecord(std::vector<FXuchar>& out,FXuchar kind,FXulong deltaMs,const FXString& text){
  out.push_back(kind);
  fxlogPutVarint(out,deltaMs);
  fxlogPutVarint(out,(FXulong)text.length());
  if(text.length()>0) out.insert(out.end(),(const FXuchar*)text.text(),(const FXuchar*)text.text()+text.length());
  }


// Decode all records of a raw block payload
FXbool fxlogDecodeRecords(const std::vector<FXuchar>& raw,FXlong firstMs,std::vector<FXTerminalLogRecord>& records){
  FXival offset=0;
  FXlong current=firstMs;
  FXuint kind;
  FXulong delta,length;
  records.clear();
  if(raw.size()>FXLOG_MAXRAW) return false;
  while(offset<(FXival)raw.size()){
    FXTerminalLogRecord record;
    if(!fxlogGetU8(raw.data(),(FXival)raw.size(),offset,kind)) return false;
    if(!fxlogGetVarint(raw.data(),(FXival)raw.size(),offset,delta)) return false;
    if(!fxlogGetVarint(raw.data(),(FXival)raw.size(),offset,length)) return false;
    if(length>FXLOG_MAXRAW || offset+(FXival)length>(FXival)raw.size()) return false;
    if(kind>FXLOG_PAUSED) return false;
    current+= (FXlong)delta;
    record.kind=(FXuchar)kind;
    record.timeMs=current;
    record.text.assign((const FXchar*)raw.data()+offset,(FXint)length);
    offset+=(FXival)length;
    records.push_back(record);
    }
  return true;
  }


// Compute CRC32 of a byte buffer
FXuint fxlogCRC32(const FXuchar* data,FXuval length){
  return CRC32::CRC(0xFFFFFFFF,data,(FXival)length)^0xFFFFFFFF;
  }

}

/*******************************************************************************/
