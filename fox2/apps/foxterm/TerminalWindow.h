/********************************************************************************
*                                                                               *
*                         T e r m i n a l   W i n d o w                         *
*                                                                               *
*********************************************************************************
* Copyright (C) 2026 by Jeroen van der Zijp.   All Rights Reserved.             *
*********************************************************************************
* This program is free software: you can redistribute it and/or modify          *
* it under the terms of the GNU General Public License as published by          *
* the Free Software Foundation, either version 3 of the License, or             *
* (at your option) any later version.                                           *
*                                                                               *
* This program is distributed in the hope that it will be useful,               *
* but WITHOUT ANY WARRANTY; without even the implied warranty of                *
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the                 *
* GNU General Public License for more details.                                  *
*                                                                               *
* You should have received a copy of the GNU General Public License             *
* along with this program.  If not, see <http://www.gnu.org/licenses/>.         *
********************************************************************************/
#ifndef TERMINALWINDOW_H
#define TERMINALWINDOW_H

#ifndef FXMAINWINDOW_H
#include "FXMainWindow.h"
#endif

#ifndef FXTERMINAL_H
#include "FXTerminal.h"
#endif

#ifndef FXTERMINALLOG_H
#include "FXTerminalLog.h"
#endif

#include "Profiles.h"

#include <vector>

namespace FX {
class TerminalTabBar;
class LcarsFrame;
class FXButton;
class LcarsPillButton;
class LcarsPillMenuButton;
}

class HistoryDialog;


/// State for one tab
struct TerminalTab {
  FXTerminal       *view;
  FXTerminalLaunch  launch;
  FXString          profileid;
  FXString          title;
  FXString          directory;
  FXbool            exited;
  FXbool            armed;      // Output in this tab may raise the activity dot
  FXint             exitcode;
  FXTerminalLogWriter *log;     // Session log writer, owned by the tab
  FXString          logid;      // Session log id, kept for history restore
  FXString          history;    // Previous log ids, oldest first, comma separated
  FXString          sshtarget;  // Destination while ssh runs in the foreground
  FXString          sshsavedtitle; // Tab title to restore when ssh exits
  };


/**
* One native terminal window. The switcher owns the live terminal views; the
* tab bar owns only titles and selection. Hidden tabs keep their PTY running.
*/
class TerminalWindow : public FXMainWindow {
  FXDECLARE(TerminalWindow)
protected:
  FX::LcarsFrame    *frame;
  FXVerticalFrame *contents;
  FXHorizontalFrame *tabrow;
  FX::TerminalTabBar *tabbar;
  FX::LcarsPillButton *newbutton;
  FX::LcarsPillMenuButton *menubutton;
  FXMenuPane       *mainmenu;
  FXMenuPane       *contextmenu;
  FXMenuPane       *encodingmenu;
  FXMenuPane       *modemenu;
  FXMenuPane       *tabmenu;
  FXMenuPane       *transparencymenu;
  FXMenuPane       *bgopacitymenu;
  FXMenuPane       *thememenu;
  FXMenuPane       *skinmenu;
  FXMenuPane       *railmenu;
  FXMenuRadio      *classicTheme;
  FXMenuRadio      *darkTheme;
  FXMenuRadio      *breezeTheme;
  FXMenuRadio      *breezeDarkTheme;
  FXMenuRadio      *breezeDarkLayanTheme;
  FXMenuRadio      *bonaFidesDarkTheme;
  FXMenuRadio      *normalSkin;
  FXMenuRadio      *lcarsSkin;
  FXCanvas         *rule;
  FXSwitcher       *switcher;
  FXLabel          *status;
  FXHorizontalFrame *findbar;
  FXTextField      *findfield;
  FXLabel          *findstatus;
  FXTerminalLaunch  launch;
  std::vector<TerminalTab> tabs;
  Profiles          profiles;
  FXString          activeprofile;
  FXint             current;
  FXint             contexttab;        // tab the tab strip menu belongs to
  FXuint            themePreset;       // THEME_PRESET_xxx of the theme in use
  FXbool            autostart;
  FXint             skin;              // SKIN_NORMAL or SKIN_LCARS
  FXint             transparencyMode;  // requested transparency mode
  FXint             backgroundOpacity; // 0..100
  FXint             fontZoom;          // font size steps, remembered between runs
  FXbool            restore;           // restore saved tabs in create()
  FXTerminalLogOptions logoptions;     // session log settings
  FXbool            showTimestamps;    // history view shows timestamps
  FXint             idleGapSeconds;    // idle gap threshold for history view
  FXbool            statusmessage;     // footer line shows a status message
  HistoryDialog    *historydialog;     // non-modal session history window
  FXDialogBox      *formathelpdialog;  // currently open non-modal clock format help
  FXButton         *fontlicensebutton; // license button of the open profile dialog
  FXIcon           *bigicon;           // application window icon
  FXIcon           *smallicon;         // application mini window icon
protected:
  TerminalWindow(){}
  void saveGeometry();
  /// Save all open tabs of the process for the next start
  void saveSession();
  /// Recreate the tabs saved by the last clean exit; returns true when any
  /// tab was added and sets active to its restored index
  FXbool loadRestoredTabs(FXint& active);
  FXint findTab(FXObject* view) const;
  /// Add a tab and start it; the launch is copied because the vector of tabs
  /// reallocates while the new tab is being started.  An empty encoding takes
  /// the one of the profile
  FXbool addTab(FXTerminalLaunch l,FXString profileid=FXString::null,const FXString& encoding=FXString::null);
  void selectTab(FXint index);
  void closeTab(FXint index,FXbool force=false);
  void updateTabTitle(FXint index);
  /// Move a tab into its own window; refused when it is the only tab
  void detachTab(FXint index);
  /// Return the THEME_PRESET_xxx that matches the colors in use, or 0
  FXuint detectThemePreset() const;
  /// Put the check on the entry of the theme in use
  void updateThemeMenu();
  void terminateTabs();
  void loadLogOptions();
  /// Append the saved session log transcripts to a restored tab scrollback
  void restoreTabHistory(FXint index,const FXString& history);
  /// Update the LCARS header title from the active tab directory
  void updateLcarsTitle();
  /// Detect foreground ssh sessions and name their tabs after the destination
  void updateSshTitles();
  /// Start the session log of one tab when logging is enabled for it
  FXbool startTabLog(FXint index,FXbool force=false);
  /// Flush, finish and detach the session log of one tab
  void stopTabLog(FXint index,FXint exitcode=-1);
  void applyTransparency();
  void applySkin();
  /// Re-apply the theme to the popup menus, which the window tree walk misses
  void applyMenusTheme(FXTheme *theme);
  /// Load the left rail entries from the registry into the frame
  void loadRail();
  /// Write the left rail entries of the frame to the registry
  void saveRail();
  void updateSkinMenu();
  void showStatus(const FXString& text,FXbool transient=true);
  void hideStatus();
  /// Show or hide the scrollback timestamp in the normal-skin footer line
  void updateFooter();
  /// Resolve an automatic terminal font for the current skin
  FXString effectiveFontFace(const FXString& face) const;
  const TerminalProfile& tabProfile(FXint index) const;
  FXbool confirmCloseTab(FXint index);
  FXbool confirmCloseWindow();
  FXbool confirmQuit();
public:

  /// Construct a terminal window; autostart adds the first tab in create(),
  /// and withrestore restores the tabs saved by the last clean exit
  TerminalWindow(FXApp* a,const FXTerminalLaunch& launch,const FXString& active=FXString::null,FXbool autostart=true,FXbool withrestore=false);

  /// Enable or disable writing the saved tabs on exit; command-line launches
  /// start a one-shot session and leave the saved tabs alone
  static void setSessionPersistence(FXbool on);

  /// Override session logging from the command line
  static void setSessionLogEnabled(FXbool on);
  static void setSessionLogDirectory(const FXString& directory);

  /// Create the first tab and show the window
  virtual void create() override;

  /// Update one tab title
  long onCmdTitle(FXObject*,FXSelector,void*);
  long onCmdOpenUrl(FXObject*,FXSelector,void*);

  /// Ring the bell
  long onCmdBell(FXObject*,FXSelector,void*);

  /// Output arrived from the child: mark a hidden tab as active
  long onCmdActivity(FXObject*,FXSelector,void*);

  /// Show process exit state, and apply the close-on-exit policy
  long onCmdExited(FXObject*,FXSelector,void*);

  /// Close a tab whose child exited; deferred out of the widget callback
  long onChoreCloseTab(FXObject*,FXSelector,void*);

  /// Quit without the close confirmation, for a termination signal
  long onSignalQuit(FXObject*,FXSelector,void*);

  /// Resize of this window; a resize forwarded by a child widget is not ours
  long onConfigure(FXObject*,FXSelector,void*);

  /// Paint the hairline between the tab strip and the grid
  long onPaintRule(FXObject*,FXSelector,void*);

  /// Hide the transient status line
  long onStatusTimeout(FXObject*,FXSelector,void*);

  /// Refresh the LCARS header title from the active tab directory
  long onTitlePoll(FXObject*,FXSelector,void*);

  /// Report a blocked clipboard request
  long onCmdClipboard(FXObject*,FXSelector,void*);

  /// Select a tab
  long onCmdTab(FXObject*,FXSelector,void*);

  /// Close a tab by index
  long onCmdCloseTab(FXObject*,FXSelector,void*);

  /// Close the active tab
  long onCmdCloseCurrent(FXObject*,FXSelector,void*);

  /// Open a new tab
  long onCmdNewTab(FXObject*,FXSelector,void*);

  /// Open another window
  long onCmdNewWindow(FXObject*,FXSelector,void*);

  /// Move the active tab into a new window
  long onCmdDetach(FXObject*,FXSelector,void*);

  /// Copy the active selection
  long onCmdCopy(FXObject*,FXSelector,void*);

  /// Paste into the active tab
  long onCmdPaste(FXObject*,FXSelector,void*);

  /// Close this window only
  long onCmdClose(FXObject*,FXSelector,void*);

  /// Save geometry and quit
  long onCmdQuit(FXObject*,FXSelector,void*);

  /// Show the find bar
  long onCmdFind(FXObject*,FXSelector,void*);

  /// Find the next match
  long onCmdFindNext(FXObject*,FXSelector,void*);

  /// Find the previous match
  long onCmdFindPrev(FXObject*,FXSelector,void*);

  /// Hide the find bar
  long onCmdFindClose(FXObject*,FXSelector,void*);

  /// Select the next tab
  long onCmdNextTab(FXObject*,FXSelector,void*);

  /// Select the previous tab
  long onCmdPrevTab(FXObject*,FXSelector,void*);

  /// Edit the active profile
  long onCmdSettings(FXObject*,FXSelector,void*);
  long onCmdRailRun(FXObject*,FXSelector,void*);
  long onCmdRailConfigure(FXObject*,FXSelector,void*);
  long onCmdRailConfigureRail(FXObject*,FXSelector,void*);
  long onCmdRailClear(FXObject*,FXSelector,void*);
  long onCmdRailFormatHelp(FXObject*,FXSelector,void*);
  long onUpdRailClear(FXObject*,FXSelector,void*);
  long onUpdRailConfigureRail(FXObject*,FXSelector,void*);

  /// Preview a font choice on the matching open tabs
  long onCmdFontPreview(FXObject*,FXSelector,void*);

  /// Create a desktop shortcut or application menu entry
  long onCmdCreateDesktopIcon(FXObject*,FXSelector,void*);
  long onCmdCreateMenuEntry(FXObject*,FXSelector,void*);
  long onUpdCreateShortcut(FXObject*,FXSelector,void*);
  FXbool createShortcut(FXbool menuentry);

  /// Show the selected font size in the footer
  long onCmdFontZoom(FXObject*,FXSelector,void*);

  /// Select the background opacity percentage
  long onCmdBackgroundOpacity(FXObject*,FXSelector,void*);

  /// Check the active background opacity percentage
  long onUpdBackgroundOpacity(FXObject*,FXSelector,void*);

  /// Set the global transparency mode and opacity
  void setTransparencySettings(FXint mode,FXint percent);

  /// Return the requested transparency mode of this window
  FXint getTransparencyModeSetting() const { return transparencyMode; }

  /// Return the background opacity setting of this window
  FXint getBackgroundOpacitySetting() const { return backgroundOpacity; }

  /// Show the context menu of the terminal view, posted by the widget
  long onCmdContextMenu(FXObject*,FXSelector,void*);

  /// Show the tab strip menu, posted by the strip
  long onCmdTabMenu(FXObject*,FXSelector,void*);

  /// Select the whole retained screen
  long onCmdSelectAll(FXObject*,FXSelector,void*);

  /// Drop the scrollback of the active tab
  long onCmdClearScrollback(FXObject*,FXSelector,void*);

  /// Reset the emulator of the active tab
  long onCmdResetTerminal(FXObject*,FXSelector,void*);

  /// Select the terminal emulation kind of the active tab
  long onCmdTerminalMode(FXObject*,FXSelector,void*);

  /// Check the terminal emulation kind of the active tab
  long onUpdTerminalMode(FXObject*,FXSelector,void*);

  /// Duplicate the tab the strip menu was posted for
  long onCmdDupTab(FXObject*,FXSelector,void*);

  /// Rename the tab the strip menu was posted for
  long onCmdRenameTab(FXObject*,FXSelector,void*);

  /// Detach the tab the strip menu was posted for
  long onCmdDetachTabMenu(FXObject*,FXSelector,void*);

  /// Close the tab the strip menu was posted for
  long onCmdCloseMenuTab(FXObject*,FXSelector,void*);

  /// Close every other tab of this window
  long onCmdCloseOthers(FXObject*,FXSelector,void*);

  /// Enable Copy only with a selection
  long onUpdCopy(FXObject*,FXSelector,void*);

  /// Enable Paste only while the child runs
  long onUpdPaste(FXObject*,FXSelector,void*);

  /// Enable entries that need a live tab
  long onUpdHasTab(FXObject*,FXSelector,void*);

  /// Enable Detach Tab only when a second tab stays behind
  long onUpdDetach(FXObject*,FXSelector,void*);

  /// Enable Clear Scrollback only when there is scrollback
  long onUpdClearScrollback(FXObject*,FXSelector,void*);

  /// Enable the tab entries only for a tab of the strip
  long onUpdTabMenu(FXObject*,FXSelector,void*);

  /// Enable Close Others only with more than one tab
  long onUpdCloseOthers(FXObject*,FXSelector,void*);

  /// Enable the strip menu's Detach only with a second tab
  long onUpdTabMenuDetach(FXObject*,FXSelector,void*);

  /// Select the character encoding of the active tab
  long onCmdEncoding(FXObject*,FXSelector,void*);

  /// Check the active encoding and enable the entries that can act
  long onUpdEncoding(FXObject*,FXSelector,void*);

  /// Report text the active encoding cannot express
  long onCmdEncodingLoss(FXObject*,FXSelector,void*);

  /// Turn logging of the active tab on or off
  long onCmdLogSession(FXObject*,FXSelector,void*);

  /// Check the Log This Session entry
  long onUpdLogSession(FXObject*,FXSelector,void*);

  /// Open the session history viewer
  long onCmdHistory(FXObject*,FXSelector,void*);

  /// Switch the application theme and remember it in the registry
  long onTheme(FXObject*,FXSelector sel,void*);

  /// Switch the foxterm skin (normal or LCARS)
  long onSkin(FXObject*,FXSelector sel,void*);

  /// Set the global skin on every open window and save it
  void setSkinSettings(FXint value);

  /// Return the skin setting of this window
  FXint getSkinSetting() const { return skin; }

  /// Show About
  long onCmdAbout(FXObject*,FXSelector,void*);

  /// Open the project page from the About dialog
  long onCmdAboutUrl(FXObject*,FXSelector,void*);
public:
  enum {
    ID_TITLE=FXMainWindow::ID_LAST,
    ID_BELL,
    ID_EXITED,
    ID_CLOSE_ON_EXIT,
    ID_RULE,
    ID_STATUSHIDE,
    ID_CLIPBOARD,
    ID_NEW_TAB,
    ID_NEW_WINDOW,
    ID_CLOSE_CURRENT,
    ID_DETACH,
    ID_FIND,
    ID_FIND_NEXT,
    ID_FIND_PREV,
    ID_FIND_CLOSE,
    ID_NEXT_TAB,
    ID_PREV_TAB,
    ID_SETTINGS,
    ID_TRANSPARENCY0,
    ID_TRANSPARENCY_LAST=ID_TRANSPARENCY0+2,
    ID_BGOPACITY0,
    ID_BGOPACITY_LAST=ID_BGOPACITY0+5,
    ID_COPY,
    ID_PASTE,
    ID_SELECT_ALL,
    ID_CLEAR_SCROLLBACK,
    ID_RESET_TERMINAL,
    ID_ENCODING0,
    ID_ENCODING_LAST=ID_ENCODING0+31,
    ID_TERMINALMODE0,
    ID_TERMINALMODE_LAST=ID_TERMINALMODE0+1,
    ID_LOG_SESSION,
    ID_SESSION_HISTORY,
    ID_TITLEPOLL,
    ID_DUP_TAB,
    ID_RENAME_TAB,
    ID_TABMENU_DETACH,
    ID_TABMENU_CLOSE,
    ID_CLOSE_OTHERS,
    ID_THEME_CLASSIC,
    ID_THEME_DARK,
    ID_THEME_BREEZE,
    ID_THEME_BREEZE_DARK,
    ID_THEME_BREEZE_DARK_LAYAN,
    ID_THEME_BONAFIDES_DARK,
    ID_SKIN_NORMAL,
    ID_SKIN_LCARS,
    ID_ABOUT,
    ID_ABOUT_URL,
    ID_QUIT,
    ID_FONT_PREVIEW,
    ID_CREATE_DESKTOP_ICON,
    ID_CREATE_MENU_ENTRY,
    ID_RAIL_RUN,
    ID_RAIL_CONFIGURE,
    ID_RAIL_CONFIGURE_RAIL,
    ID_RAIL_CLEAR,
    ID_RAIL_FORMAT_HELP,
    ID_LAST
    };
public:

  /// Register the fixed width fonts bundled with FoxTerm
  static void registerBundledFonts();

  /// Destructor
  virtual ~TerminalWindow();
  };

#endif
