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
#ifndef RAILSHELLS_H
#define RAILSHELLS_H

#include "fx.h"
#include "LcarsFrame.h"
#include <vector>

namespace FX {

/// Append command entries for the shells installed on this machine
void scanRailShells(std::vector<LcarsRailEntry>& entries);

}

#endif
