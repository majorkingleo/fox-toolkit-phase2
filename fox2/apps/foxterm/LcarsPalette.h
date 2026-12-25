/********************************************************************************
*                                                                               *
*                         L C A R S   P a l e t t e                             *
*                                                                               *
*********************************************************************************
* Copyright (C) 2026 by Martin Oberzalek.  All Rights Reserved.                 *
*********************************************************************************
* This program is free software: you can redistribute it and/or modify          *
* it under the terms of the GNU General Public License as published by          *
* the Free Software Foundation, either version 3 of the License, or             *
* (at your option) any later version.                                           *
********************************************************************************/
#ifndef LCARSPALETTE_H
#define LCARSPALETTE_H

#include "fx.h"

namespace FX {
namespace Lcars {

/// Color tokens of the foxterm skin
inline FXColor black(){ return FXRGB(0,0,0); }
inline FXColor ink(){ return FXRGB(15,10,4); }
inline FXColor amber(){ return FXRGB(255,156,42); }
inline FXColor orange(){ return FXRGB(240,120,32); }
inline FXColor peach(){ return FXRGB(255,180,122); }
inline FXColor gold(){ return FXRGB(255,214,112); }
inline FXColor paleYellow(){ return FXRGB(255,231,160); }
inline FXColor flash(){ return FXRGB(255,245,230); }
inline FXColor blue(){ return FXRGB(101,150,201); }
inline FXColor purple(){ return FXRGB(166,124,190); }
inline FXColor pink(){ return FXRGB(230,150,190); }
inline FXColor red(){ return FXRGB(208,82,82); }
inline FXColor text(){ return FXRGB(255,221,176); }
inline FXColor dim(){ return FXRGB(122,84,38); }

/// Build the dark LCARS theme from the current application theme, keeping its
/// display scale and font roles.
FXTheme makeTheme(const FXTheme& base);

/// Return the LCARS terminal palette and default colors.
FXTerminalColorScheme terminalScheme();

}
}

#endif
