/********************************************************************************
*                                                                               *
*                         R a i l   S h e l l s                                 *
*                                                                               *
*********************************************************************************
* Copyright (C) 2026 by Martin Oberzalek.  All Rights Reserved.                 *
*********************************************************************************
* This program is free software: you can redistribute it and/or modify          *
* it under the terms of the GNU General Public License as published by          *
* the Free Software Foundation, either version 3 of the License, or             *
* (at your option) any later version.                                           *
********************************************************************************/
#include "fx.h"
#include "RailShells.h"

#if !defined(WIN32)

namespace FX {

// No shell scan on this platform yet; the default rail entries stay in place
void scanRailShells(std::vector<LcarsRailEntry>&){
  }

}

#endif
