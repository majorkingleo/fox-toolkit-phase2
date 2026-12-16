/********************************************************************************
*                                                                               *
*                         C o n s o l e   W i d g e t                           *
*                                                                               *
*********************************************************************************
* Copyright (C) 2006,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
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
#ifndef FXCONSOLE_H
#define FXCONSOLE_H

#ifndef FXSCROLLAREA_H
#include "FXScrollArea.h"
#endif

#ifndef FXARRAY_H
#include "FXArray.h"
#endif

#ifndef FXTEXT_H
#include "FXText.h"
#endif

#include <vector>


//////////////////////////////  UNDER DEVELOPMENT  //////////////////////////////

namespace FX {

class FXImage;


/// Scrollbar options
enum {
  CONSOLE_WRAPLINES = 0x00100000        /// Wrap lines
  };


// Strings buffer
typedef FXArray<FXString>  FXStringBuffer;


/// A search match in both logical-line and flattened-buffer coordinates
struct FXConsoleMatch {
  FXint startline;
  FXint startbyte;
  FXint endline;
  FXint endbyte;
  FXint startpos;
  FXint endpos;
  };


/// Bounded line and style storage used by FXConsole; independent of a display
class FXAPI FXConsoleBuffer {
private:
  FXStringBuffer contents;
  FXStringBuffer styles;
  FXint capacity;
  FXint first;
  FXint count;
  FXbool lineopen;
private:
  FXConsoleBuffer(const FXConsoleBuffer&);
  FXConsoleBuffer& operator=(const FXConsoleBuffer&);
  FXint beginLine();
public:
  FXConsoleBuffer();
  void setHistoryLines(FXint lines);
  FXint getHistoryLines() const { return capacity; }
  void appendText(const FXString& text,FXuint style=0);
  void appendLine(const FXString& line,FXuint style=0);
  void appendStyled(const FXString& text,const FXuint* styles);
  void clear();
  FXint getNumLines() const { return count; }
  FXString getLineText(FXint line) const;
  FXString getRange(FXint startline,FXint startbyte,FXint endline,FXint endbyte) const;
  void findAll(const FXString& pattern,FXuint flags,std::vector<FXConsoleMatch>& matches) const;
  const FXString& line(FXint line) const;
  FXuint getStyle(FXint line,FXint byte) const;
  };


/**
* The console widget is a scrolling text widget used primarily
* for logging purposes and "terminals"  It is high-performance
* and features bounded but arbitrary scroll-back capability.
*/
class FXAPI FXConsole : public FXScrollArea {
  FXDECLARE(FXConsole)
protected:
  struct VisualRow {
    FXint line;
    FXint start;
    FXint end;
    FXint width;
    };
protected:
  FXConsoleBuffer buffer;       // Bounded text and style storage
  FXArray<FXHiliteStyle> styletable; // Per-run text styles
  std::vector<VisualRow> rows;  // Wrapped rows for current viewport
  FXFont        *font;          // Text font
  FXImage       *backbuffer;    // Off-screen image the visible area is composed in
  FXint          margintop;     // Margins top
  FXint          marginbottom;  // Margin bottom
  FXint          marginleft;    // Margin left
  FXint          marginright;   // Margin right
  FXint          historylines;  // History lines
  FXint          visiblelines;  // Visible lines
  FXint          topline;       // Where first line is in contents
  FXint          contentwidth;  // Cached content width
  FXint          contentheight; // Cached content height
  FXint          layoutwidth;   // Width used to build wrapped rows
  FXint          selectstartline; // Selection anchor line
  FXint          selectstartbyte; // Selection anchor byte
  FXint          selectendline;   // Selection active line
  FXint          selectendbyte;   // Selection active byte
  FXint          anchorline;      // Mouse selection anchor line
  FXint          anchorbyte;      // Mouse selection anchor byte
  FXint          mousemode;       // Character, word, or line selection mode
  FXint          findindex;       // Currently navigated match
  FXint          vrows;         // Default visible rows
  FXint          vcols;         // Default visible columns
  FXColor        textColor;     // Normal text color
  FXColor        selbackColor;  // Select background color
  FXColor        seltextColor;  // Select text color
  FXColor        cursorColor;   // Cursor color
  FXColor        findbackColor; // Default search highlight background
  FXColor        findtextColor; // Default search highlight foreground
  FXString       findpattern;   // Current search pattern
  FXuint         findflags;     // Current search flags
  std::vector<FXConsoleMatch> findmatches; // Search match positions
  std::vector<FXint> findlineoffsets; // Flattened byte offset of each logical line
  FXString       clipped;       // Clipboard text
  FXbool         autoscroll;    // Follow the end while enabled
  FXbool         scrollpending; // Scroll to end after layout
  FXString       help;          // Status line help
  FXString       tip;           // Tooltip
protected:
  FXConsole();
  FXint charWidth(FXwchar ch,FXint col) const;
  FXuint styleOf(FXint line,FXint p) const;
  void rebuildRows(FXint availableWidth);
  FXint lineWidth(const FXString& text) const;
  void updateAutoScrollFromPosition();
  FXbool isSelected(FXint line,FXint byte) const;
  FXbool isFindHighlighted(FXint line,FXint byte) const;
  void refreshFindMatches();
  void revealFindMatch(FXint index);
  void setSelection(FXint line,FXint byte,FXbool extend=false);
  void setWordSelection(FXint line,FXint byte);
  void setLineSelection(FXint line);
  FXbool copySelection();
  FXint positionAt(FXint x,FXint y,FXint& line) const;
  virtual void moveContents(FXint x,FXint y) override;
  void drawTextFragment(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h,const FXchar *text,FXint n,FXuint sty) const;
  void drawTextLine(FXDCWindow& dc,FXint line,FXint left,FXint right) const;
  void drawContents(FXDCWindow& dc,FXint x,FXint y,FXint w,FXint h) const;
protected:
  enum {
    STYLE_MASK      = 0x00FF,   // Mask color table
    STYLE_TEXT      = 0x0100,   // Draw some content
    STYLE_SELECTED  = 0x0200,   // Selected
    STYLE_CONTROL   = 0x0400,   // Control character
    STYLE_HILITE    = 0x0800,   // Highlighted
    STYLE_ACTIVE    = 0x1000    // Active
    };
private:
  FXConsole(const FXConsole&);
  FXConsole &operator=(const FXConsole&);
public:
  long onPaint(FXObject*,FXSelector,void*);
  long onXXX(FXObject*,FXSelector,void*);
  long onVScrollerChanged(FXObject*,FXSelector,void*);
  long onVScrollerDragged(FXObject*,FXSelector,void*);
  long onMouseWheel(FXObject*,FXSelector,void*);
  long onLeftBtnPress(FXObject*,FXSelector,void*);
  long onLeftBtnRelease(FXObject*,FXSelector,void*);
  long onMotion(FXObject*,FXSelector,void*);
  long onKeyPress(FXObject*,FXSelector,void*);
  long onSelectionLost(FXObject*,FXSelector,void*);
  long onSelectionRequest(FXObject*,FXSelector,void*);
  long onClipboardLost(FXObject*,FXSelector,void*);
  long onClipboardRequest(FXObject*,FXSelector,void*);
public:
  enum {
    ID_XXX=FXScrollArea::ID_LAST,
    ID_LAST
    };
public:

  /// Construct console window
  FXConsole(FXComposite *p,FXObject* tgt=nullptr,FXSelector sel=0,FXuint opts=0,FXint x=0,FXint y=0,FXint w=0,FXint h=0,FXint pl=3,FXint pr=3,FXint pt=2,FXint pb=2);

  /// Create server-side resources
  virtual void create() override;

  /// Detach server-side resources
  virtual void detach() override;

  /// Perform layout
  virtual void layout() override;

  /// Return default width
  virtual FXint getDefaultWidth() override;

  /// Return default height
  virtual FXint getDefaultHeight() override;

  /// Returns true because a text widget can receive focus
  virtual FXbool canFocus() const override;

  /// Return content width
  virtual FXint getContentWidth() override;

  /// Return content height
  virtual FXint getContentHeight() override;

  /// Re-resolve the normal font for the window's monitor
  virtual void applyTheme(FXTheme* theme) override;

  /// Change text font
  void setFont(FXFont* fnt);

  /// Return text font
  FXFont* getFont() const { return font; }

  /// Change top margin
  void setMarginTop(FXint pt);

  /// Return top margin
  FXint getMarginTop() const { return margintop; }

  /// Change bottom margin
  void setMarginBottom(FXint pb);

  /// Return bottom margin
  FXint getMarginBottom() const { return marginbottom; }

  /// Change left margin
  void setMarginLeft(FXint pl);

  /// Return left margin
  FXint getMarginLeft() const { return marginleft; }

  /// Change right margin
  void setMarginRight(FXint pr);

  /// Return right margin
  FXint getMarginRight() const { return marginright; }

  /// Change history lines
  void setHistoryLines(FXint hl);

  /// Return history lines
  FXint getHistoryLines() const { return historylines; }

  /// Append text, splitting at newlines; style applies to all bytes in text
  void appendText(const FXString& text,FXuint style=0);

  /// Append a line, ending the current line if needed
  void appendLine(const FXString& line,FXuint style=0);

  /// Append text with one style id per byte
  void appendStyled(const FXString& text,const FXuint* styles);

  /// Clear all buffered text
  void clearText();

  /// Return the number of buffered lines
  FXint getNumLines() const { return buffer.getNumLines(); }

  /// Return a buffered line without its newline
  FXString getLineText(FXint line) const { return buffer.getLineText(line); }

  /// Return selected text with newlines between selected logical lines
  FXString getSelectedText() const;

  /// Select all buffered text
  void selectAll();

  /// Copy selected text to the clipboard
  FXbool copy();

  /// Set search pattern and flags, highlighting all matches
  void setFindPattern(const FXString& pattern,FXuint searchflags);

  /// Return the number of matches in the retained buffer
  FXint getFindCount() const { return (FXint)findmatches.size(); }

  /// Return index of the match last navigated to, or -1
  FXint getFindIndex() const { return findindex; }

  /// Select and scroll to the next/previous search match
  FXbool findNext();
  FXbool findPrev();

  /// Set style table; style id 0 is default and id n uses styles[n-1]
  void setStyleTable(const FXHiliteStyle* styles,FXuint count);

  /// Enable or disable following the end of the buffer
  void setAutoScroll(FXbool on);

  /// Return whether new text follows the end of the buffer
  FXbool isAutoScroll() const { return autoscroll; }

  /// Scroll to the end and resume auto-scroll
  void scrollToEnd();

  /// Change number of visible rows
  void setVisibleRows(FXint rows);

  /// Return number of visible rows
  FXint getVisibleRows() const { return vrows; }

  /// Change number of visible columns
  void setVisibleColumns(FXint cols);

  /// Return number of visible columns
  FXint getVisibleColumns() const { return vcols; }

  /// Set help text
  void setHelpText(const FXString& text){ help=text; }

  /// Return help text
  FXString getHelpText() const { return help; }

  /// Set the tool tip message for this widget
  void setTipText(const FXString& text){ tip=text; }

  /// Get the tool tip message for this widget
  FXString getTipText() const { return tip; }

  /// Save to a stream
  virtual void save(FXStream& store) const override;

  /// Load from a stream
  virtual void load(FXStream& store) override;

  /// Destructor
  virtual ~FXConsole();
  };

}

#endif
