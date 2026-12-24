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
#ifndef FXDEFLATE_H
#define FXDEFLATE_H

#ifndef FXDEFS_H
#include "fxdefs.h"
#endif

#include <vector>


namespace FX {


/// Return true when blocks can be compressed with deflate
extern FXbool fxHasDeflate();

/// Deflate a buffer; returns false when zlib is unavailable or the data is too large
extern FXbool fxDeflate(const FXuchar* src,FXuval srclen,std::vector<FXuchar>& out,FXint level=6);

/// Inflate a buffer into exactly rawlen bytes; refuses output over maxout
extern FXbool fxInflate(const FXuchar* src,FXuval srclen,FXuval rawlen,std::vector<FXuchar>& out,FXuval maxout=16*1024*1024);

}

#endif
