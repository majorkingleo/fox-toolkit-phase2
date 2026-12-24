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
#include "fx.h"
#include "LcarsPalette.h"

using namespace FX;

/*******************************************************************************/

namespace FX {
namespace Lcars {

// Build a dark LCARS theme for menus, dialogs, scrollbars and buttons
FXTheme makeTheme(const FXTheme& base){
  FXTheme theme=base;
  theme.setColor(ROLE_WINDOW_BG,black());
  theme.setColor(ROLE_SURFACE,FXRGB(24,18,10));
  theme.setColor(ROLE_SURFACE_HILITE,FXRGB(80,55,24));
  theme.setColor(ROLE_SURFACE_SHADOW,FXRGB(8,6,3));
  theme.setColor(ROLE_TEXT,text());
  theme.setColor(ROLE_TEXT_DISABLED,FXRGB(132,105,72));
  theme.setColor(ROLE_BORDER,FXRGB(128,76,20));
  theme.setColor(ROLE_SELECTION_BG,blue());
  theme.setColor(ROLE_SELECTION_TEXT,ink());
  theme.setColor(ROLE_MENU_SEL_BG,amber());
  theme.setColor(ROLE_MENU_SEL_TEXT,ink());
  theme.setColor(ROLE_TOOLTIP_BG,FXRGB(28,21,12));
  theme.setColor(ROLE_TOOLTIP_TEXT,text());
  theme.setColor(ROLE_BUTTON,FXRGB(48,32,14));
  theme.updateDerived();
  theme.setColor(ROLE_ACCENT,amber());
  theme.setColor(ROLE_FOCUS_RING,gold());
  theme.setColor(ROLE_HOVER_RING,amber());
  theme.setColor(ROLE_SCROLLBAR_THUMB,orange());
  theme.setMetric(METRIC_PADDING,4);
  theme.setMetric(METRIC_MARGIN,0);
  theme.setMetric(METRIC_BORDER_WIDTH,1);
  theme.setMetric(METRIC_FOCUS_WIDTH,2);
  theme.setMetric(METRIC_SPACING,4);
  theme.setMetric(METRIC_ROW_HEIGHT,18);
  theme.setMetric(METRIC_CORNER_RADIUS,10);
  theme.setMetric(METRIC_ANIMATION_TIME,0);
  theme.setMetric(METRIC_CHECK_SIZE,15);
  theme.setMetric(METRIC_ROW_PADDING,3);
  theme.setMetric(METRIC_SCROLLBAR_WIDTH,12);
  theme.setMetric(METRIC_SHADOW_SIZE,8);
  theme.setMetric(METRIC_CONTROL_HEIGHT,28);
  theme.setMetric(METRIC_MENUBAR_HEIGHT,28);
  theme.setMetric(METRIC_MENUROW_HEIGHT,26);
  return theme;
  }


// LCARS terminal colors: black background, pale amber reading foreground and
// a tuned sixteen color ANSI palette.
FXTerminalColorScheme terminalScheme(){
  FXTerminalColorScheme scheme;
  scheme.foreground=FXRGB(255,220,176);
  scheme.background=FXRGB(0,0,0);
  scheme.cursor=FXRGB(255,156,42);
  scheme.selectionBackground=FXRGB(78,126,174);
  scheme.selectionText=FXRGB(0,0,0);
  scheme.palette[0]=FXRGB(8,8,8);
  scheme.palette[1]=FXRGB(214,76,76);
  scheme.palette[2]=FXRGB(126,176,112);
  scheme.palette[3]=FXRGB(230,176,72);
  scheme.palette[4]=FXRGB(92,132,204);
  scheme.palette[5]=FXRGB(166,124,190);
  scheme.palette[6]=FXRGB(96,174,196);
  scheme.palette[7]=FXRGB(224,202,178);
  scheme.palette[8]=FXRGB(96,82,66);
  scheme.palette[9]=FXRGB(255,122,112);
  scheme.palette[10]=FXRGB(164,214,144);
  scheme.palette[11]=FXRGB(255,214,112);
  scheme.palette[12]=FXRGB(132,172,255);
  scheme.palette[13]=FXRGB(210,158,230);
  scheme.palette[14]=FXRGB(132,214,230);
  scheme.palette[15]=FXRGB(255,246,228);
  return scheme;
  }

}
}
