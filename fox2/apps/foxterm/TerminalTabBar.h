/********************************************************************************
*                                                                               *
*                         T e r m i n a l   T a b   B a r                       *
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
#ifndef TERMINALTABBAR_H
#define TERMINALTABBAR_H

#ifndef FXPACKER_H
#include "FXPacker.h"
#endif

#include <vector>

namespace FX {


class FXMenuPane;


/**
* A compact tab strip. The strip paints the titles, highlights the active tab,
* and sends ID_TAB, ID_CLOSE_TAB or ID_CONTEXT_TAB to its target. Long strips
* compress and elide titles, then scroll by whole tabs with arrow buttons, the
* mouse wheel and automatic reveal of the active tab.
*/
class TerminalTabBar : public FXPacker {
  FXDECLARE(TerminalTabBar)
protected:
  FXFont              *font;
  FXFont              *titleFont;
  std::vector<FXString> titles;
  std::vector<FXint>    widths;
  std::vector<FXuchar>  activity;
  FXint                current;
  FXint                hover;
  FXint                hotButton;
  FXint                shift;
  FXint                scrollStep;
  FXint                buttonSize;
  FXint                viewX;
  FXint                viewW;
  FXint                lastWidth;
  FXbool               lcars;
  FXbool               overflow;
  FXbool               scrollBack;
  FXbool               scrollForward;
  FXbool               reveal;
  FXbool               activityAnimating;
  FXint                activityHighlight;
  FXMenuPane          *overflowMenu;
protected:
  TerminalTabBar():font(nullptr),titleFont(nullptr),current(0),hover(-1),hotButton(0),shift(0),scrollStep(0),buttonSize(0),viewX(0),viewW(0),lastWidth(0),lcars(false),overflow(false),scrollBack(false),scrollForward(false),reveal(true),overflowMenu(nullptr){}
  FXFont* getBarFont() const { return (lcars && titleFont) ? titleFont : font; }
  FXbool hasActivity() const;
  void startActivityAnimation();
  void stopActivityAnimation();
  FXint tabWidth(FXint index) const;
  FXint tabAt(FXint x) const;
  FXbool closeAt(FXint index,FXint x) const;
  FXbool buttonBounds(FXint which,FXint& x,FXint& y,FXint& w,FXint& h) const;
  FXint buttonAt(FXint x,FXint y) const;
  void scrollTabs(FXint steps);
  void showOverflowMenu();
  void paintButtons(FXDCWindow& dc);
  void paintLcars(FXDCWindow& dc,FXEvent* event);
  void drawActivity(FXDCWindow& dc,FXint cx,FXint baseline,FXColor color) const;
  void drawCloseCross(FXDCWindow& dc,FXint cx,FXint cy,FXint radius,FXColor color) const;
public:
  enum {
    ID_TAB=FXPacker::ID_LAST,
    ID_CLOSE_TAB,
    ID_CONTEXT_TAB,
    ID_MENU_FIRST,
    ID_MENU_LAST=ID_MENU_FIRST+200,
    ID_ACTIVITY_TIMER,
    ID_LAST
    };
public:

  /// Construct a tab strip
  TerminalTabBar(FXComposite* p,FXObject* tgt=nullptr,FXSelector sel=0,FXuint opts=0,FXint x=0,FXint y=0,FXint w=0,FXint h=0,FXint pl=2,FXint pr=2,FXint pt=2,FXint pb=2);

  /// Create resources
  virtual void create() override;

  /// Detach resources
  virtual void detach() override;

  /// Re-apply theme font and colors
  virtual void applyTheme(FXTheme* theme) override;

  /// Return the default height
  virtual FXint getDefaultHeight() override;

  /// Compute tab widths, overflow and scroll position
  virtual void layout() override;

  /// Paint the strip
  long onPaint(FXObject*,FXSelector,void*);

  /// Select a tab or its close box
  long onLeftBtnPress(FXObject*,FXSelector,void*);

  /// Post the tab menu for the tab under the pointer
  long onRightBtnPress(FXObject*,FXSelector,void*);

  /// Track the close box under the pointer
  long onMotion(FXObject*,FXSelector,void*);

  /// Clear the hovered tab
  long onLeave(FXObject*,FXSelector,void*);

  /// Scroll tabs with the mouse wheel
  long onMouseWheel(FXObject*,FXSelector,void*);

  /// Advance the activity dots animation
  long onActivityTimer(FXObject*,FXSelector,void*);

  /// Select a tab from the overflow menu
  long onCmdMenuTab(FXObject*,FXSelector,void*);

  /// Switch between the ordinary strip and the LCARS skin
  void setLcars(FXbool on);

  /// Use a borrowed font for LCARS tab captions (null uses the UI font)
  void setTitleFont(FXFont* f);

  /// Return true when the LCARS strip is active
  FXbool isLcars() const { return lcars; }

  /// Set all titles
  void setTitles(const std::vector<FXString>& text);

  /// Append a title
  void addTitle(const FXString& text);

  /// Remove a title
  void removeTitle(FXint index);

  /// Change one title
  void setTitle(FXint index,const FXString& text);

  /// Return one title
  const FXString& getTitle(FXint index) const;

  /// Mark a tab as having unseen output; the active tab is never marked
  void setActivity(FXint index,FXbool on);

  /// Return true when a tab carries the activity indicator
  FXbool isActivity(FXint index) const;

  /// Return number of tabs
  FXint getNumTabs() const { return (FXint)titles.size(); }

  /// Set the active tab
  void setCurrent(FXint index);

  /// Return the active tab
  FXint getCurrent() const { return current; }

  /// Destructor
  virtual ~TerminalTabBar();
  };

}

#endif
