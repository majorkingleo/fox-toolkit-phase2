/********************************************************************************
*                                                                               *
*                    D e f l a t e   S u p p o r t                             *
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
#include "fxdeflate.h"

#if defined(HAVE_ZLIB_H)
#include <zlib.h>
#endif

using namespace FX;

/*******************************************************************************/

namespace FX {

// Return true when blocks can be compressed with deflate
FXbool fxHasDeflate(){
#if defined(HAVE_ZLIB_H)
  return true;
#else
  return false;
#endif
  }


// Deflate a buffer
FXbool fxDeflate(const FXuchar* src,FXuval srclen,std::vector<FXuchar>& out,FXint level){
#if defined(HAVE_ZLIB_H)
  uLongf capacity;
  int result;
  if(srclen>0xFFFFFFFFUL) return false;
  capacity=compressBound((uLong)srclen);
  out.assign((size_t)capacity,0);
  if(srclen==0){
    out.clear();
    return true;
    }
  result=compress2((Bytef*)out.data(),&capacity,(const Bytef*)src,(uLong)srclen,level);
  if(result!=Z_OK){
    out.clear();
    return false;
    }
  out.resize((size_t)capacity);
  return true;
#else
  (void)src; (void)srclen; (void)level;
  out.clear();
  return false;
#endif
  }


// Inflate a buffer into exactly rawlen bytes
FXbool fxInflate(const FXuchar* src,FXuval srclen,FXuval rawlen,std::vector<FXuchar>& out,FXuval maxout){
#if defined(HAVE_ZLIB_H)
  uLongf length;
  int result;
  if(rawlen>maxout) return false;
  if(rawlen==0){
    out.clear();
    return true;
    }
  if(rawlen>0xFFFFFFFFUL) return false;
  out.assign((size_t)rawlen,0);
  length=(uLongf)rawlen;
  result=uncompress((Bytef*)out.data(),&length,(const Bytef*)src,(uLong)srclen);
  if(result!=Z_OK || length!=(uLongf)rawlen){
    out.clear();
    return false;
    }
  return true;
#else
  (void)src; (void)srclen; (void)rawlen; (void)maxout;
  out.clear();
  return false;
#endif
  }

}

/*******************************************************************************/
