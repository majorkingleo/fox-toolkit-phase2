/********************************************************************************
*                                                                               *
*                   S h a d o w   G e o m e t r y                               *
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
#ifndef FXSHADOW_H
#define FXSHADOW_H

/*
  Notes:

  - Private header: not installed, not part of the FOX API.
  - The geometry of the drop shadow around a rounded rectangle, shared by the
    software rasterizer that fills the ring and the platform layer that cuts
    the corners of a finished frame.  Keeping both on these two functions is
    what makes the shadow in a corner line up with the ring along the edges.
*/

namespace FX {

/// Distance from a point to a rounded rectangle, negative inside it
extern FXdouble fxRoundRectDistance(FXdouble px,FXdouble py,FXint x,FXint y,FXint w,FXint h,FXint radius);

/// Alpha of the drop shadow at a point the given distance outside the surface
extern FXuint fxShadowAlpha(FXdouble distance,FXint margin);

}

#endif
