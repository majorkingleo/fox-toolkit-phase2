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
#include "fx.h"
#include "TerminalTabBar.h"
#include "TerminalWindow.h"
#include "LcarsPalette.h"
#include "LcarsFrame.h"
#include "LcarsButton.h"
#include "RailShells.h"
#include "desktopicon.h"
#include "HistoryDialog.h"
#include "icons.h"
#include <time.h>
#if defined(WIN32)
#include <windows.h>
#include <shellapi.h>
#endif

using namespace FX;

#ifndef FOXTERM_VERSION_STRING
#define FOXTERM_VERSION_STRING "development"
#endif

/*******************************************************************************/

// Format a scrollback row timestamp with the locale date and time format
static FXString formatHistoryTime(FXTime stamp){
  FXchar buffer[128];
  if(stamp<=0) return FXString::null;
  time_t when=(time_t)(stamp/1000000000LL);
  struct tm local=*localtime(&when);
  if(strftime(buffer,sizeof(buffer),"%c",&local)<=0) return FXString::null;
  return FXString(buffer);
  }


// Register the fixed width fonts shipped in the FoxTerm fonts directory
void TerminalWindow::registerBundledFonts(){
  static const FXchar* files[]={
    "FiraCode/FiraCode[wght].ttf",
    "Hack/Hack-Regular.ttf",
    "Hack/Hack-Bold.ttf",
    "Hack/Hack-Italic.ttf",
    "JetBrainsMono/JetBrainsMono[wght].ttf",
    "ShareTechMono/ShareTechMono-Regular.ttf"
    };
  for(FXuint i=0; i<ARRAYNUMBER(files); i++){
    FXString file=LcarsFrame::findFontFile(files[i]);
    if(!file.empty()) FXFont::addFontFile(file);
    }
  }


// Return the license file of a fixed width font shipped with FoxTerm
static FXString bundledFontLicenseFile(const FXString& face){
  static const struct {
    const FXchar *face;
    const FXchar *file;
    } licenses[]={
    {"Fira Code","FiraCode/OFL.txt"},
    {"Hack","Hack/LICENSE.md"},
    {"JetBrains Mono","JetBrainsMono/OFL.txt"},
    {"Share Tech Mono","ShareTechMono/OFL.txt"}
    };
  FXString wanted=face.before('[').trimEnd();
  if(wanted.empty()) return FXString::null;
  for(FXuint i=0; i<ARRAYNUMBER(licenses); i++){
    if(FXString::comparecase(wanted.text(),licenses[i].face)==0) return LcarsFrame::findFontFile(licenses[i].file);
    }
  return FXString::null;
  }


// Open a dialog with the license text of a bundled font
static void showFontLicense(FXWindow* owner,const FXString& face){
  FXString path=bundledFontLicenseFile(face);
  FXString text;
  FXFile file;
  if(path.empty()){
    FXMessageBox::information(owner,MBOX_OK,"Font License","The selected font is not shipped with FoxTerm.");
    return;
    }
  if(file.open(path,FXIO::Reading)){
    FXchar buffer[4096];
    FXival n;
    while((n=file.readBlock(buffer,sizeof(buffer)))>0) text.append(buffer,(FXint)n);
    }
  if(text.empty()){
    FXMessageBox::warning(owner,MBOX_OK,"Font License","Could not read %s",path.text());
    return;
    }
  // FXText takes plain newlines; the license files may carry CRLF line ends
  FXString normalized;
  for(FXint i=0; i<text.length(); i++){
    FXchar ch=text[i];
    if(ch=='\r'){
      if(i+1<text.length() && text[i+1]=='\n') continue;
      ch='\n';
      }
    normalized+=ch;
    }
  FXDialogBox dialog(owner,FXString("Font License - ")+face,FXuint(DECOR_TITLE)|FXuint(DECOR_BORDER)|FXuint(DECOR_RESIZE)|FXuint(DECOR_CLOSE),0,0,720,560);
  FXVerticalFrame *body=new FXVerticalFrame(&dialog,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y),0,0,0,0,8,8,8,8,6,6);
  FXText *view=new FXText(body,nullptr,0,FXuint(TEXT_READONLY)|FXuint(TEXT_WORDWRAP)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y));
  view->setVisibleRows(30);
  view->setVisibleColumns(80);
  view->setText(normalized);
  FXHorizontalFrame *buttons=new FXHorizontalFrame(body,FXuint(LAYOUT_FILL_X)|FXuint(PACK_UNIFORM_WIDTH));
  FXButton *close=new FXButton(buttons,"&Close",nullptr,&dialog,FXDialogBox::ID_CANCEL,FXuint(BUTTON_INITIAL)|FXuint(BUTTON_DEFAULT)|FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  close->setFocus();
  dialog.execute(PLACEMENT_OWNER);
  }


// Button target that opens the license of the font selected in the combo
class FontLicenseTarget : public FXObject {
public:
  enum { ID_LICENSE=1 };
  FXWindow *owner;
  FXComboBox *combo;
  FontLicenseTarget(FXWindow* o=nullptr):FXObject(),owner(o),combo(nullptr){}
  long handle(FXObject*,FXSelector sel,void*){
    if(FXSELTYPE(sel)==SEL_COMMAND && FXSELID(sel)==ID_LICENSE){
      FXString face;
      if(combo && combo->getCurrentItem()>0) face=combo->getItem(combo->getCurrentItem());
      showFontLicense(owner,face);
      return 1;
      }
    return 0;
    }
  };


// Return the destination argument of a foreground ssh command line, or empty
static FXString sshDestination(const FXString& command){
  std::vector<FXString> args;
  FXString exe;
  FXString user;
  FXString host;
  FXint slash;
  FXint start;
  FXint i=0;
  FXint n=command.length();
  while(i<n){
    while(i<n && Ascii::isSpace(command[i])) i++;
    if(i>=n) break;
    start=i;
    while(i<n && !Ascii::isSpace(command[i])) i++;
    args.push_back(command.mid(start,i-start));
    }
  if(args.empty()) return FXString::null;
  exe=args[0];
  if(exe.length()>=2 && exe[0]=='"' && exe[exe.length()-1]=='"') exe=exe.mid(1,exe.length()-2);
  slash=FXMAX(exe.rfind('/'),exe.rfind('\\'));
  if(slash>=0) exe=exe.mid(slash+1,exe.length()-slash-1);
  if(FXString::comparecase(exe,"ssh")!=0 && FXString::comparecase(exe,"ssh.exe")!=0) return FXString::null;
  FXbool options=true;
  for(size_t k=1; k<args.size(); k++){
    const FXString& arg=args[k];
    if(options && arg=="--"){
      options=false;
      continue;
      }
    if(options && arg.length()>1 && arg[0]=='-'){
      FXchar opt=arg[1];
      if(opt=='l' && arg.length()>2){
        user=arg.mid(2,arg.length()-2);
        continue;
        }
      if(arg.length()==2 && opt=='l' && k+1<args.size()){
        user=args[++k];
        continue;
        }
      if(arg.length()==2 && strchr("BbcDEeFIiJLlmoOpQRSWw",opt)!=nullptr && k+1<args.size()){
        ++k;
        }
      continue;
      }
    host=arg;
    break;
    }
  if(host.empty()) return FXString::null;
  if(!user.empty() && host.find('@')<0) return user+"@"+host;
  return host;
  }


static FXint settingInt(FXApp* app,const FXchar* key,FXint fallback){
  FXint value=app->reg().readIntEntry("WINDOW",key,fallback);
  if(value<-10000 || value>100000) return fallback;
  if(strcmp(key,"w")==0 && value<200) return fallback;
  if(strcmp(key,"h")==0 && value<100) return fallback;
  return value;
  }


// Live terminal windows of this process, so quit and the last-window check
// never depend on the order in which the windows are created or destroyed
static std::vector<TerminalWindow*> terminalwindows;

// Normal starts remember their open tabs; a command-line launch is one-shot
static FXbool sessionPersistence=true;

// Command-line overrides for session logging
static FXbool logOverrideEnabledSet=false;
static FXbool logOverrideEnabled=true;
static FXbool logOverrideDirectorySet=false;
static FXString logOverrideDirectory;

// Skin identifiers; the value is compatible with the registry values
enum { SKIN_NORMAL=0, SKIN_LCARS=1 };

// Theme saved while the LCARS skin is active, so switching back to normal
// restores the user's previous theme preset unchanged.
static FXTheme savedNormalTheme;
static FXbool savedNormalThemeValid=false;

static void applySkinTheme(FXApp* app,FXint skin){
  if(!app) return;
  if(skin==SKIN_LCARS){
    if(!savedNormalThemeValid){
      savedNormalTheme=*app->getTheme();
      savedNormalThemeValid=true;
      }
    FXTheme theme=Lcars::makeTheme(savedNormalTheme);
    app->setTheme(theme);
    }
  else if(savedNormalThemeValid){
    app->setTheme(savedNormalTheme);
    savedNormalThemeValid=false;
    }
  }


FXDEFMAP(TerminalWindow) TerminalWindowMap[]={
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_TITLE,TerminalWindow::onCmdTitle),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_BELL,TerminalWindow::onCmdBell),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_EXITED,TerminalWindow::onCmdExited),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_CLIPBOARD,TerminalWindow::onCmdClipboard),
  FXMAPFUNC(SEL_COMMAND,FXTerminal::ID_TITLE,TerminalWindow::onCmdTitle),
  FXMAPFUNC(SEL_COMMAND,FXTerminal::ID_BELL,TerminalWindow::onCmdBell),
  FXMAPFUNC(SEL_COMMAND,FXTerminal::ID_EXITED,TerminalWindow::onCmdExited),
  FXMAPFUNC(SEL_COMMAND,FXTerminal::ID_CLIPBOARD,TerminalWindow::onCmdClipboard),
  FXMAPFUNC(SEL_COMMAND,FXTerminal::ID_OPEN_URL,TerminalWindow::onCmdOpenUrl),
  FXMAPFUNC(SEL_CHANGED,FXTerminal::ID_ACTIVITY,TerminalWindow::onCmdActivity),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_NEW_TAB,TerminalWindow::onCmdNewTab),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_NEW_WINDOW,TerminalWindow::onCmdNewWindow),
  FXMAPFUNC(SEL_CHORE,TerminalWindow::ID_CLOSE_ON_EXIT,TerminalWindow::onChoreCloseTab),
  FXMAPFUNC(SEL_PAINT,TerminalWindow::ID_RULE,TerminalWindow::onPaintRule),
  FXMAPFUNC(SEL_TIMEOUT,TerminalWindow::ID_STATUSHIDE,TerminalWindow::onStatusTimeout),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_CLOSE_CURRENT,TerminalWindow::onCmdCloseCurrent),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_DETACH,TerminalWindow::onCmdDetach),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_FIND,TerminalWindow::onCmdFind),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_FIND_NEXT,TerminalWindow::onCmdFindNext),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_FIND_PREV,TerminalWindow::onCmdFindPrev),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_FIND_CLOSE,TerminalWindow::onCmdFindClose),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_NEXT_TAB,TerminalWindow::onCmdNextTab),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_PREV_TAB,TerminalWindow::onCmdPrevTab),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_SETTINGS,TerminalWindow::onCmdSettings),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_RAIL_RUN,TerminalWindow::onCmdRailRun),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_RAIL_CONFIGURE,TerminalWindow::onCmdRailConfigure),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_RAIL_CONFIGURE_RAIL,TerminalWindow::onCmdRailConfigureRail),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_RAIL_CLEAR,TerminalWindow::onCmdRailClear),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_RAIL_FORMAT_HELP,TerminalWindow::onCmdRailFormatHelp),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_RAIL_CLEAR,TerminalWindow::onUpdRailClear),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_RAIL_CONFIGURE_RAIL,TerminalWindow::onUpdRailConfigureRail),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_FONT_PREVIEW,TerminalWindow::onCmdFontPreview),
  FXMAPFUNC(SEL_CHANGED,TerminalWindow::ID_FONT_PREVIEW,TerminalWindow::onCmdFontPreview),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_CREATE_DESKTOP_ICON,TerminalWindow::onCmdCreateDesktopIcon),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_CREATE_MENU_ENTRY,TerminalWindow::onCmdCreateMenuEntry),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_CREATE_DESKTOP_ICON,TerminalWindow::onUpdCreateShortcut),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_CREATE_MENU_ENTRY,TerminalWindow::onUpdCreateShortcut),
  FXMAPFUNCS(SEL_COMMAND,TerminalWindow::ID_BGOPACITY0,TerminalWindow::ID_BGOPACITY_LAST,TerminalWindow::onCmdBackgroundOpacity),
  FXMAPFUNCS(SEL_UPDATE,TerminalWindow::ID_BGOPACITY0,TerminalWindow::ID_BGOPACITY_LAST,TerminalWindow::onUpdBackgroundOpacity),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_COPY,TerminalWindow::onCmdCopy),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_PASTE,TerminalWindow::onCmdPaste),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_SELECT_ALL,TerminalWindow::onCmdSelectAll),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_CLEAR_SCROLLBACK,TerminalWindow::onCmdClearScrollback),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_RESET_TERMINAL,TerminalWindow::onCmdResetTerminal),
  FXMAPFUNC(SEL_RIGHTBUTTONPRESS,0,TerminalWindow::onCmdContextMenu),
  FXMAPFUNC(SEL_COMMAND,TerminalTabBar::ID_CONTEXT_TAB,TerminalWindow::onCmdTabMenu),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_DUP_TAB,TerminalWindow::onCmdDupTab),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_RENAME_TAB,TerminalWindow::onCmdRenameTab),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_TABMENU_DETACH,TerminalWindow::onCmdDetachTabMenu),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_TABMENU_CLOSE,TerminalWindow::onCmdCloseMenuTab),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_CLOSE_OTHERS,TerminalWindow::onCmdCloseOthers),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_COPY,TerminalWindow::onUpdCopy),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_PASTE,TerminalWindow::onUpdPaste),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_SELECT_ALL,TerminalWindow::onUpdHasTab),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_FIND,TerminalWindow::onUpdHasTab),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_DETACH,TerminalWindow::onUpdDetach),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_CLOSE_CURRENT,TerminalWindow::onUpdHasTab),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_RESET_TERMINAL,TerminalWindow::onUpdHasTab),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_CLEAR_SCROLLBACK,TerminalWindow::onUpdClearScrollback),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_DUP_TAB,TerminalWindow::onUpdTabMenu),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_RENAME_TAB,TerminalWindow::onUpdTabMenu),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_TABMENU_DETACH,TerminalWindow::onUpdTabMenuDetach),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_TABMENU_CLOSE,TerminalWindow::onUpdTabMenu),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_CLOSE_OTHERS,TerminalWindow::onUpdCloseOthers),
  FXMAPFUNCS(SEL_COMMAND,TerminalWindow::ID_ENCODING0,TerminalWindow::ID_ENCODING_LAST,TerminalWindow::onCmdEncoding),
  FXMAPFUNCS(SEL_UPDATE,TerminalWindow::ID_ENCODING0,TerminalWindow::ID_ENCODING_LAST,TerminalWindow::onUpdEncoding),
  FXMAPFUNCS(SEL_COMMAND,TerminalWindow::ID_TERMINALMODE0,TerminalWindow::ID_TERMINALMODE_LAST,TerminalWindow::onCmdTerminalMode),
  FXMAPFUNCS(SEL_UPDATE,TerminalWindow::ID_TERMINALMODE0,TerminalWindow::ID_TERMINALMODE_LAST,TerminalWindow::onUpdTerminalMode),
  FXMAPFUNC(SEL_CHANGED,FXTerminal::ID_ENCODING_LOSS,TerminalWindow::onCmdEncodingLoss),
  FXMAPFUNC(SEL_CHANGED,FXTerminal::ID_FONTZOOM,TerminalWindow::onCmdFontZoom),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_LOG_SESSION,TerminalWindow::onCmdLogSession),
  FXMAPFUNC(SEL_UPDATE,TerminalWindow::ID_LOG_SESSION,TerminalWindow::onUpdLogSession),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_SESSION_HISTORY,TerminalWindow::onCmdHistory),
  FXMAPFUNC(SEL_TIMEOUT,TerminalWindow::ID_TITLEPOLL,TerminalWindow::onTitlePoll),
  FXMAPFUNCS(SEL_COMMAND,TerminalWindow::ID_THEME_CLASSIC,TerminalWindow::ID_THEME_BONAFIDES_DARK,TerminalWindow::onTheme),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_SKIN_NORMAL,TerminalWindow::onSkin),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_SKIN_LCARS,TerminalWindow::onSkin),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_ABOUT,TerminalWindow::onCmdAbout),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_ABOUT_URL,TerminalWindow::onCmdAboutUrl),
  FXMAPFUNC(SEL_COMMAND,TerminalWindow::ID_QUIT,TerminalWindow::onCmdQuit),
  FXMAPFUNC(SEL_SIGNAL,TerminalWindow::ID_QUIT,TerminalWindow::onSignalQuit),
  FXMAPFUNC(SEL_CONFIGURE,0,TerminalWindow::onConfigure),
  FXMAPFUNC(SEL_CLOSE,0,TerminalWindow::onCmdClose),
  FXMAPFUNC(SEL_COMMAND,FXTopWindow::ID_CLOSE,TerminalWindow::onCmdClose),
  FXMAPFUNC(SEL_COMMAND,TerminalTabBar::ID_TAB,TerminalWindow::onCmdTab),
  FXMAPFUNC(SEL_COMMAND,TerminalTabBar::ID_CLOSE_TAB,TerminalWindow::onCmdCloseTab),
  };

FXIMPLEMENT(TerminalWindow,FXMainWindow,TerminalWindowMap,ARRAYNUMBER(TerminalWindowMap))


// Construct
TerminalWindow::TerminalWindow(FXApp* a,const FXTerminalLaunch& l,const FXString& active,FXbool withtab,FXbool withrestore):FXMainWindow(a,"FoxTerm",nullptr,nullptr,DECOR_ALL,settingInt(a,"x",80),settingInt(a,"y",80),settingInt(a,"w",900),settingInt(a,"h",620)),frame(nullptr),launch(l),activeprofile(active),current(-1),contexttab(-1),themePreset(0),autostart(withtab),skin(SKIN_NORMAL),transparencyMode(TRANSPARENCY_OFF),backgroundOpacity(85),fontZoom(0),restore(withrestore),showTimestamps(true),idleGapSeconds(300),statusmessage(false),historydialog(nullptr),formathelpdialog(nullptr),fontlicensebutton(nullptr),transparencymenu(nullptr),bigicon(nullptr),smallicon(nullptr){
  {
    FXRegistry& reg=a->reg();
    const FXchar* skinname=reg.readStringEntry("APPEARANCE","skin","lcars");
    if(skinname && strcmp(skinname,"normal")!=0) skin=SKIN_LCARS;
  }
  if(skin==SKIN_LCARS) applySkinTheme(a,skin);
  bigicon=new FXSVGIcon(a,(const FXuchar*)lcars_icon_svg,FXRGB(0,0,0),0,32,32);
  smallicon=new FXSVGIcon(a,(const FXuchar*)lcars_icon_svg,FXRGB(0,0,0),0,16,16);
  setIcon(bigicon);
  setMiniIcon(smallicon);
  frame=new LcarsFrame(this,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y)|FXuint(FRAME_NONE),0,0,0,0);
  contents=new FXVerticalFrame(frame,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y)|FXuint(FRAME_NONE),0,0,0,0,0,0,0,0,0,0);
  frame->setContent(contents);
  tabrow=new FXHorizontalFrame(contents,FXuint(LAYOUT_FILL_X)|FXuint(FRAME_NONE),0,0,0,0,0,0,0,0,0,0);
  tabbar=new TerminalTabBar(tabrow,this,0,LAYOUT_FILL_X|LAYOUT_CENTER_Y,0,0,0,0,2,2,2,2);
  newbutton=new LcarsPillButton(tabrow,"+",nullptr,this,ID_NEW_TAB,FRAME_RAISED|FRAME_THICK|LAYOUT_CENTER_Y);
  profiles.load(a->reg());
  loadLogOptions();
  if(activeprofile.empty() || profiles.find(activeprofile)<0) activeprofile=profiles.getActive();
  frame->setProfileName(profiles.at(profiles.find(activeprofile)).name);
  mainmenu=new FXMenuPane(this);
  new FXMenuCommand(mainmenu,"New &Tab\tCtl-Shift-T",nullptr,this,ID_NEW_TAB);
  new FXMenuCommand(mainmenu,"New &Window\tCtl-Shift-N",nullptr,this,ID_NEW_WINDOW);
  new FXMenuCommand(mainmenu,"&Close Tab\tCtl-Shift-W",nullptr,this,ID_CLOSE_CURRENT);
  new FXMenuCommand(mainmenu,"&Detach Tab\tCtl-Shift-M",nullptr,this,ID_DETACH);
  new FXMenuCommand(mainmenu,"&Find...\tCtl-Shift-F",nullptr,this,ID_FIND);
  new FXMenuCommand(mainmenu,"Session &History...\tCtl-Shift-H",nullptr,this,ID_SESSION_HISTORY);
  new FXMenuCommand(mainmenu,"&Settings...",nullptr,this,ID_SETTINGS);
  bgopacitymenu=new FXMenuPane(this);
  {
    static const FXint opacityvalues[6]={100,85,70,50,25,0};
    for(FXint i=0; i<6; i++){
      FXString label;
      label.format("%d%%",opacityvalues[i]);
      new FXMenuRadio(bgopacitymenu,label,this,ID_BGOPACITY0+i);
      }
    new FXMenuCascade(mainmenu,"Background opacity",nullptr,bgopacitymenu);
    }

  // Theme switcher, the same shape chartdemo uses: one radio per built-in
  // preset, the check follows the colors in use, and the choice is written to
  // [SETTINGS] theme so that FXApp::init applies it again on the next start
  thememenu=new FXMenuPane(this);
  classicTheme=new FXMenuRadio(thememenu,"FOX default",this,ID_THEME_CLASSIC);
  darkTheme=new FXMenuRadio(thememenu,"FOX dark",this,ID_THEME_DARK);
  breezeTheme=new FXMenuRadio(thememenu,"FOX Breeze Light",this,ID_THEME_BREEZE);
  breezeDarkTheme=new FXMenuRadio(thememenu,"FOX Breeze Dark",this,ID_THEME_BREEZE_DARK);
  breezeDarkLayanTheme=new FXMenuRadio(thememenu,"FOX Breeze Dark Layan",this,ID_THEME_BREEZE_DARK_LAYAN);
  bonaFidesDarkTheme=new FXMenuRadio(thememenu,"FOX BonaFides Dark",this,ID_THEME_BONAFIDES_DARK);
  themePreset=detectThemePreset();
  updateThemeMenu();
  new FXMenuCascade(mainmenu,"&Theme",nullptr,thememenu);
  skinmenu=new FXMenuPane(this);
  normalSkin=new FXMenuRadio(skinmenu,"Normal",this,ID_SKIN_NORMAL);
  lcarsSkin=new FXMenuRadio(skinmenu,"LCARS",this,ID_SKIN_LCARS);
  new FXMenuCascade(mainmenu,"&Skin",nullptr,skinmenu);
  new FXMenuCommand(mainmenu,"Next Tab\tCtl-Tab",nullptr,this,ID_NEXT_TAB);
  new FXMenuCommand(mainmenu,"Previous Tab\tCtl-Shift-Tab",nullptr,this,ID_PREV_TAB);
  new FXMenuSeparator(mainmenu);
  new FXMenuCommand(mainmenu,"&Copy\tCtl-Shift-C",nullptr,this,ID_COPY);
  new FXMenuCommand(mainmenu,"&Paste\tCtl-Shift-V",nullptr,this,ID_PASTE);
  new FXMenuSeparator(mainmenu);
  new FXMenuCommand(mainmenu,"Create Desktop &Icon",nullptr,this,ID_CREATE_DESKTOP_ICON);
  new FXMenuCommand(mainmenu,"Create &Menu Entry",nullptr,this,ID_CREATE_MENU_ENTRY);
  new FXMenuSeparator(mainmenu);
  new FXMenuCommand(mainmenu,"&About",nullptr,this,ID_ABOUT);
  new FXMenuCommand(mainmenu,"&Quit\tCtl-Q",nullptr,this,ID_QUIT);
  menubutton=new LcarsPillMenuButton(tabrow,"Menu",nullptr,mainmenu,FXuint(JUSTIFY_NORMAL)|FXuint(ICON_BEFORE_TEXT)|FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT)|FXuint(LAYOUT_CENTER_Y)|FXuint(MENUBUTTON_DOWN));
  frame->setRailButtons(nullptr,menubutton,tabrow);
  frame->setTabBar(tabbar);
  railmenu=new FXMenuPane(this);
  new FXMenuCommand(railmenu,"&Configure Entry...",nullptr,this,ID_RAIL_CONFIGURE);
  new FXMenuCommand(railmenu,"Configure &Rail...",nullptr,this,ID_RAIL_CONFIGURE_RAIL);
  new FXMenuCommand(railmenu,"C&lear Entry",nullptr,this,ID_RAIL_CLEAR);
  frame->setRailActions(this,ID_RAIL_RUN,railmenu);
  loadRail();

  // Context menu of the terminal view (requirements R19).  The entries that
  // cannot act are disabled through SEL_UPDATE handlers, never hidden.
  contextmenu=new FXMenuPane(this);
  new FXMenuCommand(contextmenu,"&Copy\tCtl-Shift-C",nullptr,this,ID_COPY);
  new FXMenuCommand(contextmenu,"&Paste\tCtl-Shift-V",nullptr,this,ID_PASTE);
  new FXMenuCommand(contextmenu,"Select &All\tCtl-Shift-A",nullptr,this,ID_SELECT_ALL);
  new FXMenuCommand(contextmenu,"&Find...\tCtl-Shift-F",nullptr,this,ID_FIND);
  new FXMenuCheck(contextmenu,"&Log This Session",this,ID_LOG_SESSION);
  new FXMenuCommand(contextmenu,"Session &History...\tCtl-Shift-H",nullptr,this,ID_SESSION_HISTORY);
  new FXMenuSeparator(contextmenu);
  new FXMenuCommand(contextmenu,"Clear Scroll&back",nullptr,this,ID_CLEAR_SCROLLBACK);
  new FXMenuCommand(contextmenu,"&Reset Terminal",nullptr,this,ID_RESET_TERMINAL);
  {
    // One radio per supported encoding; the update handler puts the check on
    // the encoding the active tab really uses
    encodingmenu=new FXMenuPane(this);
    for(FXint i=0; i<FXTerminal::getSupportedEncodingCount() && i<=ID_ENCODING_LAST-ID_ENCODING0; i++){
      new FXMenuRadio(encodingmenu,FXTerminal::getSupportedEncodingName(i),this,ID_ENCODING0+i);
      }
    new FXMenuCascade(contextmenu,"Character &Encoding",nullptr,encodingmenu);
    }
  {
    // Emulation kind of the running tab; xterm covers modern programs and
    // vt100 is kept for legacy ones
    modemenu=new FXMenuPane(this);
    new FXMenuRadio(modemenu,"&xterm",this,ID_TERMINALMODE0);
    new FXMenuRadio(modemenu,"&vt100",this,ID_TERMINALMODE0+1);
    new FXMenuCascade(contextmenu,"Terminal &Mode",nullptr,modemenu);
    }
  new FXMenuSeparator(contextmenu);
  new FXMenuCommand(contextmenu,"New &Tab\tCtl-Shift-T",nullptr,this,ID_NEW_TAB);
  new FXMenuCommand(contextmenu,"&Detach Tab\tCtl-Shift-M",nullptr,this,ID_DETACH);
  new FXMenuCommand(contextmenu,"&Close Tab\tCtl-Shift-W",nullptr,this,ID_CLOSE_CURRENT);

  // Context menu of the tab strip (requirements R19)
  tabmenu=new FXMenuPane(this);
  new FXMenuCommand(tabmenu,"&Duplicate",nullptr,this,ID_DUP_TAB);
  new FXMenuCommand(tabmenu,"&Rename...",nullptr,this,ID_RENAME_TAB);
  new FXMenuCheck(tabmenu,"&Log This Session",this,ID_LOG_SESSION);
  new FXMenuCommand(tabmenu,"Session &History...\tCtl-Shift-H",nullptr,this,ID_SESSION_HISTORY);
  new FXMenuCommand(tabmenu,"D&etach",nullptr,this,ID_TABMENU_DETACH);
  new FXMenuSeparator(tabmenu);
  new FXMenuCommand(tabmenu,"&Close",nullptr,this,ID_TABMENU_CLOSE);
  new FXMenuCommand(tabmenu,"Close &Others",nullptr,this,ID_CLOSE_OTHERS);
  rule=new FXCanvas(contents,this,ID_RULE,FXuint(LAYOUT_FILL_X)|FXuint(FRAME_NONE),0,0,0,1);
  switcher=new FXSwitcher(contents,LAYOUT_FILL_X|LAYOUT_FILL_Y|FRAME_NONE,0,0,0,0,0,0,0,0);
  findbar=new FXHorizontalFrame(contents,FXuint(LAYOUT_FILL_X)|FXuint(FRAME_NONE),0,0,0,0,2,2,1,1);
  new FXLabel(findbar,"Find:",nullptr,LAYOUT_CENTER_Y);
  findfield=new FXTextField(findbar,20,this,ID_FIND,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(findbar,"Prev",nullptr,this,ID_FIND_PREV,FRAME_RAISED|FRAME_THICK|LAYOUT_CENTER_Y);
  new FXButton(findbar,"Next",nullptr,this,ID_FIND_NEXT,FRAME_RAISED|FRAME_THICK|LAYOUT_CENTER_Y);
  new FXButton(findbar,"Close",nullptr,this,ID_FIND_CLOSE,FRAME_RAISED|FRAME_THICK|LAYOUT_CENTER_Y);
  findstatus=new FXLabel(findbar,"",nullptr,LAYOUT_CENTER_Y);
  findbar->hide();
  status=new FXLabel(contents,"",nullptr,FXuint(JUSTIFY_LEFT)|FXuint(LAYOUT_FILL_X)|FXuint(FRAME_NONE),0,0,0,0,6,6,3,3);
  status->hide();
  {
    FXRegistry& reg=a->reg();
    // The terminal always paints through the per-pixel background alpha path:
    // it is the only Win32 path without flicker, and opaque background with
    // 100% is visually identical to the old Off mode
    transparencyMode=TRANSPARENCY_BACKGROUND;
    if(reg.existingEntry("APPEARANCE","backgroundOpacity")){
      backgroundOpacity=FXCLAMP(0,reg.readIntEntry("APPEARANCE","backgroundOpacity",85),100);
      }
    else if(reg.existingEntry("APPEARANCE","opacity")){
      backgroundOpacity=FXCLAMP(0,reg.readIntEntry("APPEARANCE","opacity",85),100);
      }
    if(reg.existingEntry("APPEARANCE","fontZoom")) fontZoom=reg.readIntEntry("APPEARANCE","fontZoom",0);
    else fontZoom=(skin==SKIN_LCARS) ? 1 : 0;
    }
  newbutton->setPillColor(Lcars::blue());
  menubutton->setPillColor(Lcars::orange());
  applySkin();
  terminalwindows.push_back(this);
  }


// Set whether a clean exit remembers the open tabs
void TerminalWindow::setSessionPersistence(FXbool on){
  sessionPersistence=on;
  }


void TerminalWindow::setSessionLogEnabled(FXbool on){
  logOverrideEnabledSet=true;
  logOverrideEnabled=on;
  }


void TerminalWindow::setSessionLogDirectory(const FXString& directory){
  logOverrideDirectorySet=true;
  logOverrideDirectory=directory;
  }


void TerminalWindow::loadLogOptions(){
  FXRegistry& reg=getApp()->reg();
  FXint kib=FXCLAMP(64,reg.readIntEntry("SESSIONLOG","maxSessionKiB",1024),65536);
  FXint keep=FXCLAMP(1,reg.readIntEntry("SESSIONLOG","keepSessions",20),200);
  FXint mib=FXCLAMP(1,reg.readIntEntry("SESSIONLOG","maxTotalMiB",64),4096);
  logoptions.directory=reg.readStringEntry("SESSIONLOG","directory","");
  logoptions.maxSessionBytes=(FXlong)kib*1024;
  logoptions.keepSessions=keep;
  logoptions.maxTotalBytes=(FXlong)mib*1024*1024;
  logoptions.enabled=reg.readBoolEntry("SESSIONLOG","enabled",true);
  showTimestamps=reg.readBoolEntry("SESSIONLOG","showTimestamps",true);
  idleGapSeconds=FXCLAMP(1,reg.readIntEntry("SESSIONLOG","idleGapSeconds",300),86400);
  if(logOverrideEnabledSet) logoptions.enabled=logOverrideEnabled;
  if(logOverrideDirectorySet) logoptions.directory=logOverrideDirectory;
  }


// Start the session log of one tab
FXbool TerminalWindow::startTabLog(FXint index,FXbool force){
  TerminalTab *tab;
  FXint p;
  FXString cwd;
  FXTerminalLogWriter *writer;
  if(index<0 || index>=(FXint)tabs.size()) return false;
  tab=&tabs[index];
  if(tab->log) return true;
  if(!logoptions.enabled) return false;
  p=profiles.find(tab->profileid);
  if(p<0) p=profiles.find(activeprofile);
  if(p<0) p=profiles.find(profiles.getActive());
  if(p<0) p=0;
  if(!force && !profiles.at(p).logSessions) return false;
  writer=new FXTerminalLogWriter;
  cwd=tab->launch.directory;
  if(cwd.empty() || !FXStat::isDirectory(cwd)) cwd=FXSystem::getHomeDirectory();
  if(!writer->open(logoptions,tab->profileid,tab->launch.shell,cwd,tab->launch.term,tab->view->getEncoding(),tab->view->getColumns(),tab->view->getRows(),tab->title)){
    showStatus("Session logging unavailable: "+writer->getError());
    delete writer;
    return false;
    }
  tab->log=writer;
  tab->logid=writer->getId();
  tab->view->setSessionLog(writer);
  return true;
  }


// Flush, finish and detach the session log of one tab
void TerminalWindow::stopTabLog(FXint index,FXint exitcode){
  TerminalTab *tab;
  if(index<0 || index>=(FXint)tabs.size()) return;
  tab=&tabs[index];
  if(!tab->log) return;
  if(tab->view){
    tab->view->flushSessionLog();
    tab->view->setSessionLog(nullptr);
    }
  tab->log->close(exitcode);
  if(tab->log->hasError()) showStatus("Session log: "+tab->log->getError());
  delete tab->log;
  tab->log=nullptr;
  }


// Paint a window and all of its children right now: the first frame of a
// freshly shown window would otherwise show the empty white surface until the
// event loop dispatches the pending paint messages
static void forcePaintTree(FXWindow *win){
  if(!win) return;
  win->repaint();
  for(FXWindow *child=win->getFirst(); child; child=child->getNext()){
    forcePaintTree(child);
    }
  }


// Create and add first tab
void TerminalWindow::create(){
  FXMainWindow::create();
  // Panes that no menu button or cascade owns are children of the root window,
  // not of this one, so creating this window does not create them: the menus
  // of the first window were created by FXApp::create(), but a window built
  // later, like a detached one, has to create its own or popup() shows nothing
  contextmenu->create();
  encodingmenu->create();
  modemenu->create();
  tabmenu->create();
  railmenu->create();
  // Apply the current skin before the window becomes visible, so the first
  // frame is already the LCARS frame instead of a flash of the normal skin
  applySkin();
  {
    FXRegistry& reg=getApp()->reg();
    FXbool saved=reg.existingEntry("WINDOW","x") && reg.existingEntry("WINDOW","y");
    show(saved ? PLACEMENT_VISIBLE : PLACEMENT_SCREEN);
  }
  forcePaintTree(this);
  raise();
  updateLcarsTitle();
  getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_TITLEPOLL),FXTime(500000000LL));
  if(autostart && tabs.empty()){
    FXint active=0;
    if(restore && loadRestoredTabs(active)){
      autostart=false;
      selectTab(FXCLAMP(0,active,(FXint)tabs.size()-1));
      forcePaintTree(this);
      return;
      }
    if(!addTab(launch)){
      showStatus("Could not start the shell");
      forcePaintTree(this);
      return;
      }
    }
  autostart=false;
  selectTab(0);
  // Paint the window and the first terminal before the event loop returns so
  // the first composed frame is the finished LCARS window, including the
  // per-pixel alpha corners of the terminal background
  forcePaintTree(this);
  }


// Find a tab by view
FXint TerminalWindow::findTab(FXObject* view) const {
  for(FXint i=0; i<(FXint)tabs.size(); i++){
    if(tabs[i].view==view) return i;
    }
  return -1;
  }


// Recreate the tabs saved by the last clean exit. Each saved tab keeps its
// profile, exact shell/arguments/TERM/kind, encoding and working directory;
// only the child process itself is started fresh.
FXbool TerminalWindow::loadRestoredTabs(FXint& active){
  FXRegistry& reg=getApp()->reg();
  FXString key;
  FXString profileid;
  FXString shell;
  FXString arguments;
  FXString directory;
  FXString term;
  FXString encoding;
  FXString tabtitle;
  FXString kindtext;
  FXString logid;
  FXString history;
  FXint count=FXCLAMP(0,reg.readIntEntry("RESTORE","count",0),64);
  FXint wanted=0;
  FXint restored=0;
  FXint activeindex=0;
  if(count<=0) return false;
  wanted=FXCLAMP(0,reg.readIntEntry("RESTORE","active",0),count-1);
  for(FXint i=0; i<count; i++){
    key.format("profile%d",i);
    profileid=reg.readStringEntry("RESTORE",key.text(),"");
    FXint p=profiles.find(profileid);
    if(p<0){
      p=profiles.find(activeprofile);
      if(p<0) p=profiles.find(profiles.getActive());
      if(p<0) p=0;
      profileid=profiles.at(p).id;
      }
    FXTerminalLaunch l=profiles.launch(profiles.at(p));
    key.format("shell%d",i);
    shell=reg.readStringEntry("RESTORE",key.text(),l.shell.text());
    if(!shell.empty()) l.shell=shell;
    key.format("args%d",i);
    arguments=reg.readStringEntry("RESTORE",key.text(),l.arguments.text());
    l.arguments=arguments;
    key.format("dir%d",i);
    directory=reg.readStringEntry("RESTORE",key.text(),l.directory.text());
    if(!directory.empty() && FXStat::isDirectory(directory)) l.directory=directory;
    else if(l.directory.empty() || !FXStat::isDirectory(l.directory)) l.directory=FXSystem::getHomeDirectory();
    key.format("term%d",i);
    term=reg.readStringEntry("RESTORE",key.text(),l.term.text());
    if(!term.empty()) l.term=term;
    key.format("kind%d",i);
    kindtext=reg.readStringEntry("RESTORE",key.text(),"");
    if(kindtext=="0") l.kind=TERMINAL_VT100;
    else if(kindtext=="1") l.kind=TERMINAL_XTERM;
    l.kind=FXCLAMP(TERMINAL_VT100,l.kind,TERMINAL_XTERM);
    if(l.kind==TERMINAL_VT100) l.term="vt100";
    else if(l.term.empty() || l.term=="vt100") l.term="xterm-256color";
    key.format("encoding%d",i);
    encoding=reg.readStringEntry("RESTORE",key.text(),profiles.at(p).encoding.text());
    if(FXTerminal::findEncoding(encoding)<0) encoding=profiles.at(p).encoding;
    key.format("title%d",i);
    tabtitle=reg.readStringEntry("RESTORE",key.text(),"Terminal");
    if(tabtitle.length()>=9 && tabtitle.right(9)==" [exited]") tabtitle=tabtitle.left(tabtitle.length()-9);
    if(tabtitle.empty()) tabtitle="Terminal";
    key.format("logid%d",i);
    logid=reg.readStringEntry("RESTORE",key.text(),"");
    key.format("history%d",i);
    history=reg.readStringEntry("RESTORE",key.text(),"");
    if(history.empty()) history=logid;
    if(addTab(l,profileid,encoding)){
      tabs.back().title=tabtitle;
      tabs.back().directory=l.directory;
      updateTabTitle((FXint)tabs.size()-1);
      restoreTabHistory((FXint)tabs.size()-1,history);
      tabs.back().history=history;
      if(i==wanted) activeindex=restored;
      restored++;
      }
    }
  // Restored background tabs wait for their first visit before output marks
  // them; the shells all print their prompt while the window is still loading
  for(size_t i=0; i<tabs.size(); i++) tabs[i].armed=false;
  active=activeindex;
  return restored>0;
  }


// An automatic terminal font uses Share Tech Mono in the LCARS skin when it is
// installed, and the theme fixed pitch face otherwise
FXString TerminalWindow::effectiveFontFace(const FXString& face) const {
  if(face.empty() && skin==SKIN_LCARS && FXTerminal::findTerminalFont("Share Tech Mono")>=0){
    return "Share Tech Mono";
    }
  return face;
  }


// Add one tab and start it.  The launch comes by value: the vector of tabs
// reallocates in the middle of this function and a reference into it would
// dangle, which is what a duplicate of a tab used to crash on.
FXbool TerminalWindow::addTab(FXTerminalLaunch l,FXString profileid,const FXString& encoding){
  FXString error;
  TerminalTab tab;
  FXint found;
  FXTerminal *view=new FXTerminal(switcher,this,0,LAYOUT_FILL_X|LAYOUT_FILL_Y);
  view->create();
  view->setBackgroundOpacity(backgroundOpacity);
  view->setTransparencyMode(TRANSPARENCY_BACKGROUND);
  if(skin==SKIN_LCARS) view->applyColorScheme(Lcars::terminalScheme());
  tab.view=view;
  tab.launch=l;
  tab.profileid=profileid.empty() ? activeprofile : profileid;
  tab.title="Terminal";
  tab.directory=l.directory;
  tab.exited=false;
  tab.armed=true;
  tab.exitcode=-1;
  tab.log=nullptr;
  tab.logid=FXString::null;
  tab.history=FXString::null;
  // The profile selects the encoding of a new session; a duplicate may keep the
  // encoding of the session it was made from
  found=profiles.find(tab.profileid);
  view->setEncoding(encoding.empty() ? (found>=0 ? profiles.at(found).encoding : FXString("UTF-8")) : encoding);
  view->setFontFace(effectiveFontFace(found>=0 ? profiles.at(found).fontFace : FXString::null));
  view->setScrollbackLines(found>=0 ? profiles.at(found).scrollback : 10000);
  view->setCursorStyle(found>=0 ? profiles.at(found).cursor : 0);
  if(0<=current && current<(FXint)tabs.size()) fontZoom=tabs[current].view->getFontZoom();
  view->setFontZoom(fontZoom);
  tabs.push_back(tab);
  tabbar->addTitle(tab.title);
  if(frame) frame->setTabCount((FXint)tabs.size());
  selectTab((FXint)tabs.size()-1);
  switcher->layout();
  view->layout();
  if(!view->start(l,error)){
    FXString failedshell=l.shell;
    FXString fallback=Profiles::defaultShell();
    if(!fallback.empty() && fallback!=failedshell){
      l.shell=fallback;
      l.arguments=FXString::null;
      if(view->start(l,error)){
        tabs.back().launch=l;
        showStatus("Shell not found; using default shell");
        }
      else{
        showStatus(FXString("Could not start the shell: ")+error);
        FXMessageBox::error(this,MBOX_OK,"Terminal Error","%s",error.text());
        closeTab((FXint)tabs.size()-1,true);
        return false;
        }
      }
    else{
      showStatus(FXString("Could not start the shell: ")+error);
      FXMessageBox::error(this,MBOX_OK,"Terminal Error","%s",error.text());
      closeTab((FXint)tabs.size()-1,true);
      return false;
      }
    }
  startTabLog((FXint)tabs.size()-1);
  updateLcarsTitle();
  return true;
  }


// Return the profile a tab was created from
const TerminalProfile& TerminalWindow::tabProfile(FXint index) const {
  FXint p=profiles.find(tabs[index].profileid);
  if(p<0) p=profiles.find(activeprofile);
  if(p<0) p=profiles.find(profiles.getActive());
  if(p<0) p=0;
  return profiles.at(p);
  }


// Close a tab without asking about a running session
FXbool TerminalWindow::confirmCloseTab(FXint){
  return true;
  }


// Select a tab
void TerminalWindow::selectTab(FXint index){
  if(index<0 || index>=(FXint)tabs.size()) return;
  current=index;
  tabs[index].armed=true;
  tabbar->setActivity(index,false);
  switcher->setCurrent(index);
  tabbar->setCurrent(index);
  switcher->layout();
  tabs[index].view->layout();
  for(FXint i=0; i<(FXint)tabs.size(); i++) tabs[i].view->setDefault(i==index);
  tabs[index].view->setFocus();
  setTitle(FXString("FoxTerm - ")+tabs[index].title);
  updateLcarsTitle();
  if(frame){
    frame->setTabCount((FXint)tabs.size());
    frame->update();
    }
  }


// Close one tab
void TerminalWindow::closeTab(FXint index,FXbool force){
  FXbool islast;
  TerminalTab tab;
  if(index<0 || index>=(FXint)tabs.size()) return;
  if(!force && !confirmCloseTab(index)) return;
  stopTabLog(index,tabs[index].exited ? tabs[index].exitcode : -1);
  tab=tabs[index];
  tabs.erase(tabs.begin()+index);
  tabbar->removeTitle(index);
  if(frame) frame->setTabCount((FXint)tabs.size());
  delete tab.view;
  if(tabs.empty()){
    saveGeometry();
    islast=true;
    for(FXint i=0; i<(FXint)terminalwindows.size(); i++){
      if(terminalwindows[i]!=this && !terminalwindows[i]->tabs.empty()) islast=false;
      }
    // When the last window closes on exit its tabs were already saved by
    // onCmdClose; saving again here would overwrite them with an empty session
    if(sessionPersistence && !autostart && !islast) saveSession();
    if(islast) getApp()->exit(0);
    else getApp()->addChore(this,FXWindow::ID_DELETE);
    return;
    }
  if(current>=index && current>0) current--;
  selectTab(FXCLAMP(0,current,(FXint)tabs.size()-1));
  }


// Update one tab title
void TerminalWindow::updateTabTitle(FXint index){
  if(index<0 || index>=(FXint)tabs.size()) return;
  tabbar->setTitle(index,tabs[index].title);
  if(index==current) setTitle(FXString("FoxTerm - ")+tabs[index].title);
  }


// Update a title
long TerminalWindow::onCmdTitle(FXObject* sender,FXSelector,void*){
  FXint index=findTab(sender);
  if(index>=0){
    FXString tabtitle=tabs[index].view->getTitle();
    FXString directory=tabs[index].view->getWorkingDirectory();
    tabs[index].title=tabtitle.empty() ? "Terminal" : tabtitle;
    if(!directory.empty() && FXStat::isDirectory(directory)){
      tabs[index].directory=directory;
      tabs[index].launch.directory=directory;
      }
    if(index==current) updateLcarsTitle();
    updateTabTitle(index);
    }
  return 1;
  }


// Bell
long TerminalWindow::onCmdBell(FXObject*,FXSelector,void*){
  getApp()->beep();
  return 1;
  }


// Output arrived from the child: mark a hidden tab so the user sees that
// something happened there
long TerminalWindow::onCmdActivity(FXObject* sender,FXSelector,void*){
  FXint index=findTab(sender);
  if(index>=0 && index!=current && tabs[index].armed){
    tabbar->setActivity(index,true);
    }
  return 1;
  }


// Process exit
long TerminalWindow::onCmdExited(FXObject* sender,FXSelector,void*){
  FXint index=findTab(sender);
  if(index<0) return 1;
  tabs[index].exited=true;
  tabs[index].exitcode=tabs[index].view->getExitCode();
  stopTabLog(index,tabs[index].exitcode);

  // Close-on-exit policy: close the tab, or keep the final screen with an
  // [exited] suffix.  The widget is still inside its own read callback here,
  // so the tab must not be destroyed before the callback returns.
  if(tabProfile(index).closeOnExit){
    // One chore entry per target and message replaces an earlier one, so
    // schedule the shared callback and close every exited tab there
    getApp()->addChore(this,ID_CLOSE_ON_EXIT,nullptr);
    return 1;
    }
  if(tabs[index].title.find(" [exited]")<0) tabs[index].title+=" [exited]";
  updateTabTitle(index);
  FXString text;
  text.format("Process exited with code %d",tabs[index].exitcode);
  showStatus(text);
  return 1;
  }


// Close tabs whose child exited, once the widget callback has returned
long TerminalWindow::onChoreCloseTab(FXObject*,FXSelector,void*){
  for(FXint i=(FXint)tabs.size()-1; i>=0; i--){
    if(tabs[i].exited && tabProfile(i).closeOnExit) closeTab(i,true);
    }
  return 1;
  }


// Clipboard request
long TerminalWindow::onCmdClipboard(FXObject* sender,FXSelector,void*){
  FXint index=findTab(sender);
  if(index>=0 && !tabs[index].view->takeClipboardRequest().empty()){
    showStatus("Clipboard request blocked");
    }
  return 1;
  }


// Open a URL detected in the terminal with the platform handler
long TerminalWindow::onCmdOpenUrl(FXObject*,FXSelector,void* ptr){
  FXString *url=static_cast<FXString*>(ptr);
  if(!url || url->empty()) return 1;
#if defined(WIN32)
  FXString text=*url;
  FXint length=text.length()+1;
  FXnchar* wide=nullptr;
  if(allocElms(wide,length)){
    utf2ncs(wide,text.text(),length,text.length());
    ShellExecuteW(nullptr,L"open",wide,nullptr,nullptr,SW_SHOWNORMAL);
    freeElms(wide);
    }
#elif defined(__APPLE__)
  FXString quoted="'";
  for(FXint i=0; i<url->length(); i++){
    if((*url)[i]=='\'') quoted+="'\\''";
    else quoted+=(*url)[i];
    }
  quoted+="'";
  FXSystem::system("open "+quoted+" >/dev/null 2>&1 &");
#else
  FXString quoted="'";
  for(FXint i=0; i<url->length(); i++){
    if((*url)[i]=='\'') quoted+="'\\''";
    else quoted+=(*url)[i];
    }
  quoted+="'";
  FXSystem::system("xdg-open "+quoted+" >/dev/null 2>&1 &");
#endif
  return 1;
  }


// Select tab
long TerminalWindow::onCmdTab(FXObject*,FXSelector,void* ptr){
  selectTab((FXint)(FXival)ptr);
  return 1;
  }


// Close tab
long TerminalWindow::onCmdCloseTab(FXObject*,FXSelector,void* ptr){
  closeTab((FXint)(FXival)ptr);
  return 1;
  }


// New tab; start it in the working directory of the current terminal when the
// platform can tell us where its child is
long TerminalWindow::onCmdNewTab(FXObject*,FXSelector,void*){
  FXTerminalLaunch l=launch;
  if(0<=current && current<(FXint)tabs.size()){
    FXString dir=tabs[current].view->getProcessWorkingDirectory();
    if(dir.empty() || !FXStat::isDirectory(dir)) dir=tabs[current].view->getWorkingDirectory();
    if(dir.empty() || !FXStat::isDirectory(dir)) dir=tabs[current].directory;
    if(dir.empty() || !FXStat::isDirectory(dir)) dir=tabs[current].launch.directory;
    if(!dir.empty() && FXStat::isDirectory(dir)) l.directory=dir;
    }
  addTab(l);
  return 1;
  }


// Close active tab
long TerminalWindow::onCmdCloseCurrent(FXObject*,FXSelector,void*){
  closeTab(current);
  return 1;
  }


// New window
long TerminalWindow::onCmdNewWindow(FXObject*,FXSelector,void*){
  TerminalWindow *window=new TerminalWindow(getApp(),launch,activeprofile);
  window->create();
  return 1;
  }


// Detach active tab into a new window.  A window keeps at least one tab: with
// a single tab the session would only move to a new window and this one would
// close, so the action is refused here as well as disabled in the menus.
void TerminalWindow::detachTab(FXint index){
  TerminalTab tab;
  TerminalWindow *window;
  if(index<0 || index>=(FXint)tabs.size()) return;
  if(tabs.size()<2) return;
  tab=tabs[index];
  tabs.erase(tabs.begin()+index);
  tabbar->removeTitle(index);
  window=new TerminalWindow(getApp(),tab.launch,activeprofile,false);
  window->create();
  window->move(FXMAX(0,getX()+24),FXMAX(0,getY()+24));
  // The view reports to the window it lives in; without the retarget its title,
  // bell, exit and menu notifications would reach the window it came from, and
  // a crash when that window is gone
  tab.view->setNotifyTarget(window);
  tab.view->reparent(window->switcher);
  window->tabs.push_back(tab);
  window->tabbar->addTitle(tab.title);
  if(frame) frame->setTabCount((FXint)tabs.size());
  if(window->frame) window->frame->setTabCount((FXint)window->tabs.size());
  window->applyTransparency();
  window->applySkin();
  window->selectTab((FXint)window->tabs.size()-1);
  window->raise();
  if(current>=index && current>0) current--;
  selectTab(FXCLAMP(0,current,(FXint)tabs.size()-1));
  }


// Detach active tab
long TerminalWindow::onCmdDetach(FXObject*,FXSelector,void*){
  detachTab(current);
  return 1;
  }


// Copy
long TerminalWindow::onCmdCopy(FXObject*,FXSelector,void*){
  if(0<=current && current<(FXint)tabs.size()) tabs[current].view->copySelection();
  return 1;
  }


// Paste
long TerminalWindow::onCmdPaste(FXObject*,FXSelector,void*){
  if(0<=current && current<(FXint)tabs.size()) tabs[current].view->pasteClipboard();
  return 1;
  }


// Select the whole retained screen
long TerminalWindow::onCmdSelectAll(FXObject*,FXSelector,void*){
  if(0<=current && current<(FXint)tabs.size()) tabs[current].view->selectAll();
  return 1;
  }


// Drop the scrollback of the active tab
long TerminalWindow::onCmdClearScrollback(FXObject*,FXSelector,void*){
  FXint lines;
  if(0>current || current>=(FXint)tabs.size()) return 1;
  lines=tabs[current].view->getScrollbackCount();
  tabs[current].view->clearScrollback();
  FXString text;
  text.format("Cleared %d scrollback %s",lines,lines==1 ? "line" : "lines");
  showStatus(text);
  return 1;
  }


// Reset the emulator of the active tab; RIS clears the scrollback as well
long TerminalWindow::onCmdResetTerminal(FXObject*,FXSelector,void*){
  if(0>current || current>=(FXint)tabs.size()) return 1;
  tabs[current].view->reset();
  showStatus("Terminal reset");
  return 1;
  }


// The widget forwarded a right press that does not belong to the child; the
// popup opens where the press happened, in root coordinates
long TerminalWindow::onCmdContextMenu(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  contextmenu->popup(nullptr,event->root_x,event->root_y);
  return 1;
  }


// The strip posted its menu; the entries act on the tab it was posted for
long TerminalWindow::onCmdTabMenu(FXObject*,FXSelector,void* ptr){
  FXint x=0;
  FXint y=0;
  FXuint buttons=0;
  contexttab=(FXint)(FXival)ptr;
  getRoot()->getCursorPosition(x,y,buttons);
  tabmenu->popup(nullptr,x,y);
  return 1;
  }


// Duplicate the tab the strip menu was posted for
long TerminalWindow::onCmdDupTab(FXObject*,FXSelector,void*){
  if(contexttab<0 || contexttab>=(FXint)tabs.size()) return 1;
  addTab(tabs[contexttab].launch,tabs[contexttab].profileid,tabs[contexttab].view->getEncoding());
  return 1;
  }


// Rename the tab the strip menu was posted for
long TerminalWindow::onCmdRenameTab(FXObject*,FXSelector,void*){
  FXString name;
  if(contexttab<0 || contexttab>=(FXint)tabs.size()) return 1;
  if(!FXInputDialog::getString(name,this,"Rename Tab","Tab title:")) return 1;
  if(name.empty()) return 1;
  tabs[contexttab].title=name;
  updateTabTitle(contexttab);
  return 1;
  }


// Detach the tab the strip menu was posted for
long TerminalWindow::onCmdDetachTabMenu(FXObject*,FXSelector,void*){
  if(contexttab<0 || contexttab>=(FXint)tabs.size()) return 1;
  detachTab(contexttab);
  return 1;
  }


// Close the tab the strip menu was posted for
long TerminalWindow::onCmdCloseMenuTab(FXObject*,FXSelector,void*){
  if(contexttab<0 || contexttab>=(FXint)tabs.size()) return 1;
  closeTab(contexttab);
  return 1;
  }


// Close every other tab of this window
long TerminalWindow::onCmdCloseOthers(FXObject*,FXSelector,void*){
  FXint keep=contexttab;
  if(keep<0 || keep>=(FXint)tabs.size()) return 1;
  for(FXint i=(FXint)tabs.size()-1; i>keep; i--) closeTab(i);
  for(FXint i=keep-1; i>=0; i--) closeTab(i);
  if(!tabs.empty()) selectTab(0);
  return 1;
  }


// Enable or disable the widget that sent the update.  A SEL_UPDATE handler has
// to do this itself: the return value only says the update was handled, and
// a menu entry without MENU_AUTOGRAY never grays on it.
static long setEnabled(FXObject* sender,FXObject* self,FXbool enabled){
  sender->handle(self,FXSEL(SEL_COMMAND,enabled ? FXWindow::ID_ENABLE : FXWindow::ID_DISABLE),nullptr);
  return 1;
  }


// Copy is only possible with a selection
long TerminalWindow::onUpdCopy(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,0<=current && current<(FXint)tabs.size() && tabs[current].view->hasSelection());
  }


// Paste is only possible while the child accepts input
long TerminalWindow::onUpdPaste(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,0<=current && current<(FXint)tabs.size() && tabs[current].view->isRunning());
  }


// Entries that need a live tab
long TerminalWindow::onUpdHasTab(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,0<=current && current<(FXint)tabs.size());
  }


// Detach Tab needs a second tab, because a window keeps at least one
long TerminalWindow::onUpdDetach(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,0<=current && current<(FXint)tabs.size() && tabs.size()>1);
  }


// Clear Scrollback is only possible with retained rows
long TerminalWindow::onUpdClearScrollback(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,0<=current && current<(FXint)tabs.size() && tabs[current].view->getScrollbackCount()>0);
  }


// The tab entries need the tab the strip menu was posted for
long TerminalWindow::onUpdTabMenu(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,0<=contexttab && contexttab<(FXint)tabs.size());
  }


// Close Others needs a second tab
long TerminalWindow::onUpdCloseOthers(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,0<=contexttab && contexttab<(FXint)tabs.size() && tabs.size()>1);
  }


// The Detach entry of the strip menu needs a tab under the press and a second
// tab to leave behind
long TerminalWindow::onUpdTabMenuDetach(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,0<=contexttab && contexttab<(FXint)tabs.size() && tabs.size()>1);
  }


// Select the character encoding of the active tab; the session and its screen
// keep running, only the decoding of further output and the encoding of input
// change
long TerminalWindow::onCmdEncoding(FXObject*,FXSelector sel,void*){
  FXint index=(FXint)FXSELID(sel)-ID_ENCODING0;
  FXString selected;
  FXString text;
  if(current<0 || current>=(FXint)tabs.size()) return 1;
  if(index<0 || index>=FXTerminal::getSupportedEncodingCount()) return 1;
  selected=tabs[current].view->setEncoding(FXTerminal::getSupportedEncodingName(index));
  text.format("Encoding: %s",selected.text());
  showStatus(text);
  return 1;
  }


// The check follows the encoding of the active tab, so a switch made in one
// tab does not mark the entry for the others
long TerminalWindow::onUpdEncoding(FXObject* sender,FXSelector sel,void*){
  FXString active;
  FXint index=(FXint)FXSELID(sel)-ID_ENCODING0;
  FXbool hasTab=0<=current && current<(FXint)tabs.size();
  if(hasTab) active=tabs[current].view->getEncoding();
  sender->handle(this,((hasTab && active==FXTerminal::getSupportedEncodingName(index)) ? FXSEL(SEL_COMMAND,FXWindow::ID_CHECK) : FXSEL(SEL_COMMAND,FXWindow::ID_UNCHECK)),nullptr);
  return setEnabled(sender,this,hasTab);
  }


// Switch the emulation kind of the active tab; the shell and its screen keep
// running, only how further output and input are interpreted changes
long TerminalWindow::onCmdTerminalMode(FXObject*,FXSelector sel,void*){
  FXint index=(FXint)FXSELID(sel)-ID_TERMINALMODE0;
  FXint kind=(index==1) ? TERMINAL_VT100 : TERMINAL_XTERM;
  if(current<0 || current>=(FXint)tabs.size()) return 1;
  tabs[current].view->setTerminalKind(kind);
  tabs[current].launch.kind=kind;
  showStatus(kind==TERMINAL_VT100 ? "Mode: VT100" : "Mode: xterm");
  return 1;
  }


// The check follows the emulation kind of the active tab
long TerminalWindow::onUpdTerminalMode(FXObject* sender,FXSelector sel,void*){
  FXint index=(FXint)FXSELID(sel)-ID_TERMINALMODE0;
  FXint kind=0;
  FXbool hasTab=0<=current && current<(FXint)tabs.size();
  if(hasTab) kind=tabs[current].view->getTerminalKind();
  sender->handle(this,((hasTab && kind==(index==1 ? TERMINAL_VT100 : TERMINAL_XTERM)) ? FXSEL(SEL_COMMAND,FXWindow::ID_CHECK) : FXSEL(SEL_COMMAND,FXWindow::ID_UNCHECK)),nullptr);
  return setEnabled(sender,this,hasTab);
  }


// Report text the session could not express; the child received '?'
long TerminalWindow::onCmdEncodingLoss(FXObject*,FXSelector,void*){
  FXString text;
  text.format("Some characters are not in %s; sent '?'",current>=0 && current<(FXint)tabs.size() ? tabs[current].view->getEncoding().text() : "the encoding");
  showStatus(text);
  return 1;
  }


// Toggle logging of the active tab
long TerminalWindow::onCmdLogSession(FXObject*,FXSelector,void*){
  TerminalTab *tab;
  if(current<0 || current>=(FXint)tabs.size()) return 1;
  tab=&tabs[current];
  if(!tab->log){
    if(!startTabLog(current,true)){
      showStatus(logoptions.enabled ? "Session logging is off for this tab" : "Session logging is off");
      return 1;
      }
    }
  else{
    tab->log->setPaused(!tab->log->isPaused());
    }
  showStatus((tab->log && !tab->log->isPaused()) ? "Session logging on" : "Logging off");
  return 1;
  }


// Check the Log This Session entry
long TerminalWindow::onUpdLogSession(FXObject* sender,FXSelector,void*){
  FXbool checked=0<=current && current<(FXint)tabs.size() && tabs[current].log && !tabs[current].log->isPaused();
  sender->handle(this,checked ? FXSEL(SEL_COMMAND,FXWindow::ID_CHECK) : FXSEL(SEL_COMMAND,FXWindow::ID_UNCHECK),nullptr);
  return setEnabled(sender,this,logoptions.enabled || checked);
  }


// Open the session history window
long TerminalWindow::onCmdHistory(FXObject*,FXSelector,void*){
  FXString initial;
  // The writer flushes in blocks; make the current output visible in the
  // viewer immediately, including the restored tab of a new start
  for(size_t i=0; i<tabs.size(); i++){
    if(tabs[i].view) tabs[i].view->flushSessionLog();
    }
  if(0<=current && current<(FXint)tabs.size() && tabs[current].log) initial=tabs[current].log->getId();
  if(!historydialog) historydialog=new HistoryDialog(this,logoptions,showTimestamps,idleGapSeconds,initial);
  else{
    historydialog->showHistory();
    return 1;
    }
  historydialog->showHistory();
  return 1;
  }


// Append the saved transcripts of previous sessions to a restored tab
void TerminalWindow::restoreTabHistory(FXint index,const FXString& history){
  FXTerminalLogReader reader;
  std::vector<FXTerminalLogLine> lines;
  std::vector<FXString> texts;
  std::vector<FXTime> times;
  FXint capacity;
  FXint start=0;
  if(history.empty() || index<0 || index>=(FXint)tabs.size() || !tabs[index].view) return;
  capacity=tabs[index].view->getScrollbackLines();
  if(capacity<=0) return;
  while(start<=history.length()){
    FXint comma=history.find(',',start);
    if(comma<0) comma=history.length();
    FXString logid=history.mid(start,comma-start);
    logid.trim();
    start=comma+1;
    if(logid.empty()) continue;
    if(reader.open(logoptions,logid)){
      FXint total=(FXint)reader.getRowCount();
      FXint startblock=total>capacity ? reader.findBlockOfRow(FXMAX(0,(FXlong)total-capacity)) : 0;
      if(startblock<0) startblock=0;
      for(FXint b=startblock; b<reader.blockCount(); b++){
        if(!reader.readBlock(b,lines)) continue;
        for(size_t n=0; n<lines.size(); n++){
          const FXTerminalLogLine& line=lines[n];
          if(line.kind!=FXLOG_LINE && line.kind!=FXLOG_CONTINUED) continue;
          texts.push_back(line.text);
          times.push_back(line.time);
          }
        }
      reader.close();
      }
    }
  if(!texts.empty()){
    tabs[index].view->appendHistoryLines(texts.data(),(FXint)texts.size(),times.data());
    tabs[index].view->scrollToEnd();
    }
  }


// Cygwin and MSYS shells put their cwd in the window title as /cygdrive/e/progs
// or /e/progs; translate it to a Windows path for the header
static FXString shellTitleDirectory(const FXString& title){
  FXString rest;
  if(title.left(10)=="/cygdrive/"){
    rest=title.mid(10,title.length()-10);
    }
  else if(title.length()>=2 && title[0]=='/' &&
          ((title[1]>='a' && title[1]<='z') || (title[1]>='A' && title[1]<='Z')) &&
          (title.length()==2 || title[2]=='/')){
    rest=title.mid(1,title.length()-1);
    }
  else{
    return FXString::null;
    }
  if(rest.empty()) return FXString::null;
  FXchar drive=rest[0];
  if(drive>='a' && drive<='z') drive-=('a'-'A');
  if(drive<'A' || drive>'Z') return FXString::null;
  if(rest.length()>1 && rest[1]!='/') return FXString::null;
  FXString result;
  result+=drive;
  result+=':';
  for(FXint i=1; i<rest.length(); i++){
    result+=(rest[i]=='/') ? '\\' : rest[i];
    }
  return result;
  }


// Refresh the LCARS header title from the active tab's working directory
void TerminalWindow::updateLcarsTitle(){
  FXString dir;
  if(!frame) return;
  if(0<=current && current<(FXint)tabs.size()){
    TerminalTab& tab=tabs[current];
    if(tab.view){
      FXString shellpath=shellTitleDirectory(tab.view->getTitle());
      if(!shellpath.empty() && FXStat::isDirectory(shellpath)) dir=shellpath;
      if(dir.empty() && tab.view->isRunning()) dir=tab.view->getProcessWorkingDirectory();
      if(dir.empty() || !FXStat::isDirectory(dir)) dir=tab.view->getWorkingDirectory();
      if(dir.empty() || !FXStat::isDirectory(dir)) dir=tab.directory;
      }
    if(dir.empty() || !FXStat::isDirectory(dir)) dir=tab.launch.directory;
    }
  if(dir.empty() || !FXStat::isDirectory(dir)) dir=FXSystem::getHomeDirectory();
  if(0<=current && current<(FXint)tabs.size() && !tabs[current].sshtarget.empty()){
    FXString caption=tabs[current].sshtarget;
    caption.upper();
    frame->setHeaderTitle(caption);
    }
  else{
    frame->setDirectory(dir);
    }
  {
    FXTime history=0;
    if(0<=current && current<(FXint)tabs.size() && tabs[current].view){
      if(!tabs[current].view->isFollowOutput()) history=tabs[current].view->getVisibleHistoryTime();
      }
    frame->setHistoryTime(history);
    }
  updateFooter();
  }


// Detect foreground ssh sessions and name their tabs after the destination
void TerminalWindow::updateSshTitles(){
  for(FXint i=0; i<(FXint)tabs.size(); i++){
    TerminalTab& tab=tabs[i];
    FXString destination;
    if(tab.view && tab.view->isRunning()){
      destination=sshDestination(tab.view->getForegroundCommand());
      }
    if(destination==tab.sshtarget) continue;
    if(tab.sshtarget.empty() && !destination.empty()){
      tab.sshsavedtitle=tab.title;
      tab.title=destination;
      }
    else if(!tab.sshtarget.empty() && destination.empty()){
      if(!tab.exited) tab.title=tab.sshsavedtitle.empty() ? FXString("Terminal") : tab.sshsavedtitle;
      tab.sshsavedtitle=FXString::null;
      }
    else if(!destination.empty()){
      tab.title=destination;
      }
    tab.sshtarget=destination;
    updateTabTitle(i);
    }
  }


long TerminalWindow::onTitlePoll(FXObject*,FXSelector,void*){
  updateSshTitles();
  updateLcarsTitle();
  getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_TITLEPOLL),FXTime(500000000LL));
  return 1;
  }


// Save geometry
void TerminalWindow::saveGeometry(){
  FXRegistry& reg=getApp()->reg();
  if(0<=current && current<(FXint)tabs.size()) fontZoom=tabs[current].view->getFontZoom();
  if(!isMaximized() && !isMinimized()){
    reg.writeIntEntry("WINDOW","x",getX());
    reg.writeIntEntry("WINDOW","y",getY());
    reg.writeIntEntry("WINDOW","w",getWidth());
    reg.writeIntEntry("WINDOW","h",getHeight());
    }
  reg.writeIntEntry("APPEARANCE","transparencyMode",transparencyMode);
  reg.writeIntEntry("APPEARANCE","backgroundOpacity",backgroundOpacity);
  reg.writeStringEntry("APPEARANCE","skin",skin==SKIN_LCARS ? "lcars" : "normal");
  reg.writeIntEntry("APPEARANCE","fontZoom",fontZoom);
  profiles.setActive(activeprofile);
  profiles.save(reg);
  reg.write();
  }


// Save every open tab of every window, with the live working directory of its
// child where the platform reports it and the last OSC 7 path otherwise
void TerminalWindow::saveSession(){
  FXRegistry& reg=getApp()->reg();
  FXString key;
  FXString dir;
  FXString tabtitle;
  FXWindow *activewin;
  FXbool found=false;
  FXint total=0;
  FXint activeindex=0;
  FXint fallback=-1;
  FXint position;
  FXint saved=0;
  if(!sessionPersistence) return;
  activewin=getApp()->getActiveWindow();
  for(size_t w=0; w<terminalwindows.size(); w++){
    TerminalWindow *window=terminalwindows[w];
    if(fallback<0 && window->current>=0 && window->current<(FXint)window->tabs.size()) fallback=total+window->current;
    if((FXWindow*)window==activewin && window->current>=0 && window->current<(FXint)window->tabs.size()){
      activeindex=total+window->current;
      found=true;
      }
    total+=(FXint)window->tabs.size();
    }
  if(!found) activeindex=fallback>=0 ? fallback : 0;
  if(activeindex<0 || activeindex>=total) activeindex=0;
  for(size_t w=0; w<terminalwindows.size(); w++){
    TerminalWindow *window=terminalwindows[w];
    for(FXint i=0; i<(FXint)window->tabs.size(); i++){
      TerminalTab& tab=window->tabs[i];
      position=saved++;
      dir.clear();
      if(tab.view){
        if(tab.view->isRunning()) dir=tab.view->getProcessWorkingDirectory();
        if(dir.empty() || !FXStat::isDirectory(dir)) dir=tab.view->getWorkingDirectory();
        if(dir.empty() || !FXStat::isDirectory(dir)) dir=tab.directory;
        }
      if(dir.empty() || !FXStat::isDirectory(dir)) dir=tab.launch.directory;
      if(dir.empty() || !FXStat::isDirectory(dir)) dir=FXSystem::getHomeDirectory();
      tabtitle=tab.title;
      if(tabtitle.length()>=9 && tabtitle.right(9)==" [exited]") tabtitle=tabtitle.left(tabtitle.length()-9);
      key.format("profile%d",position);
      reg.writeStringEntry("RESTORE",key.text(),tab.profileid.text());
      key.format("shell%d",position);
      reg.writeStringEntry("RESTORE",key.text(),tab.launch.shell.text());
      key.format("args%d",position);
      reg.writeStringEntry("RESTORE",key.text(),tab.launch.arguments.text());
      key.format("dir%d",position);
      reg.writeStringEntry("RESTORE",key.text(),dir.text());
      key.format("term%d",position);
      reg.writeStringEntry("RESTORE",key.text(),tab.launch.term.text());
      key.format("kind%d",position);
      reg.writeIntEntry("RESTORE",key.text(),tab.view ? tab.view->getTerminalKind() : tab.launch.kind);
      key.format("encoding%d",position);
      reg.writeStringEntry("RESTORE",key.text(),tab.view ? tab.view->getEncoding().text() : "");
      key.format("title%d",position);
      reg.writeStringEntry("RESTORE",key.text(),tabtitle.text());
      {
        FXString chain=tab.history;
        FXString currentlog=tab.log ? tab.log->getId() : tab.logid;
        FXString tail;
        if(!currentlog.empty()){
          if(chain.empty()) chain=currentlog;
          else{
            FXint comma=chain.rfind(',');
            tail=(comma>=0) ? chain.mid(comma+1,chain.length()-comma-1) : chain;
            if(tail!=currentlog) chain+=','+currentlog;
            }
          }
        // Keep only the newest sessions that retention can still hold
        FXint keep=FXMAX(1,logoptions.keepSessions);
        FXint count=1;
        for(FXint n=0; n<chain.length(); n++) if(chain[n]==',') count++;
        while(count>keep){
          FXint comma=chain.find(',');
          if(comma<0) break;
          chain=chain.mid(comma+1,chain.length()-comma-1);
          count--;
          }
        key.format("history%d",position);
        reg.writeStringEntry("RESTORE",key.text(),chain.text());
        key.format("logid%d",position);
        reg.writeStringEntry("RESTORE",key.text(),currentlog.text());
        }
      }
    }
  reg.writeIntEntry("RESTORE","count",total);
  reg.writeIntEntry("RESTORE","active",activeindex);
  reg.write();
  }


// Show or hide the scrollback timestamp in the normal-skin footer line
void TerminalWindow::updateFooter(){
  FXString text;
  if(!status) return;
  if(statusmessage){
    // A skin switch while a status is active moves it between the built-in
    // line and the LCARS FOOTER widget
    if(skin==SKIN_LCARS){
      if(status->shown()){
        status->hide();
        contents->recalc();
        layout();
        }
      if(frame) frame->setFooterStatus(status->getText());
      }
    else{
      if(frame) frame->setFooterStatus(FXString::null);
      if(!status->shown()){
        status->show();
        contents->recalc();
        layout();
        }
      }
    return;
    }
  if(frame) frame->setFooterStatus(FXString::null);
  if(skin!=SKIN_LCARS && 0<=current && current<(FXint)tabs.size() && tabs[current].view){
    if(!tabs[current].view->isFollowOutput()) text=formatHistoryTime(tabs[current].view->getVisibleHistoryTime());
    }
  if(!text.empty()){
    if(status->getText()!=text) status->setText(text);
    if(!status->shown()){
      status->show();
      contents->recalc();
      layout();
      }
    }
  else if(status->shown()){
    status->hide();
    contents->recalc();
    layout();
    }
  }


// Show the status line; a transient text hides itself again after a while.  In
// the LCARS skin the FOOTER widget of the bottom rail carries the message.
void TerminalWindow::showStatus(const FXString& text,FXbool transient){
  statusmessage=true;
  status->setText(text);
  if(skin==SKIN_LCARS){
    if(status->shown()){
      status->hide();
      contents->recalc();
      layout();
      }
    if(frame) frame->setFooterStatus(text);
    }
  else{
    if(frame) frame->setFooterStatus(FXString::null);
    if(!status->shown()){
      status->show();
      contents->recalc();
      layout();
      }
    }
  getApp()->removeTimeout(this,ID_STATUSHIDE);
  if(transient) getApp()->addTimeout(this,FXSEL(SEL_TIMEOUT,ID_STATUSHIDE),FXTime(4000000000LL));
  }


// Hide the status line, then fall back to the scrollback timestamp if needed
void TerminalWindow::hideStatus(){
  statusmessage=false;
  getApp()->removeTimeout(this,ID_STATUSHIDE);
  if(frame) frame->setFooterStatus(FXString::null);
  updateFooter();
  }


// Hide the transient status line
long TerminalWindow::onStatusTimeout(FXObject*,FXSelector,void*){
  hideStatus();
  return 1;
  }


// Paint the hairline between the tab strip and the grid; the theme decides
// the color, so a live theme change needs no extra bookkeeping
long TerminalWindow::onPaintRule(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXDCWindow dc(rule,event);
  dc.setForeground(getApp()->getTheme()->color(ROLE_BORDER));
  dc.fillRectangle(event->rect.x,event->rect.y,event->rect.w,event->rect.h);
  return 1;
  }


// Close the window without asking again about its running sessions
FXbool TerminalWindow::confirmCloseWindow(){
  return true;
  }


// Quit without asking about running sessions
FXbool TerminalWindow::confirmQuit(){
  return true;
  }


// Terminate every child this window owns
void TerminalWindow::terminateTabs(){
  for(FXint i=0; i<(FXint)tabs.size(); i++){
    if(tabs[i].view){
      tabs[i].view->flushSessionLog();
      tabs[i].view->terminate();
      }
    }
  for(FXint i=0; i<(FXint)tabs.size(); i++) stopTabLog(i,-1);
  }


// Close this window only; the application quits when its last tab is gone
long TerminalWindow::onCmdClose(FXObject*,FXSelector,void*){
  if(!confirmCloseWindow()) return 1;
  // Save the tabs before they are torn down so closing the window with the
  // close button restores the session on the next start
  saveGeometry();
  if(sessionPersistence && !autostart) saveSession();
  while(!tabs.empty()) closeTab(0,true);
  return 1;
  }


// Quit
long TerminalWindow::onCmdQuit(FXObject*,FXSelector,void*){
  if(!confirmQuit()) return 1;
  for(FXint w=0; w<(FXint)terminalwindows.size(); w++){
    terminalwindows[w]->saveGeometry();
    }
  saveSession();
  for(FXint w=0; w<(FXint)terminalwindows.size(); w++){
    terminalwindows[w]->terminateTabs();
    }
  getApp()->exit(0);
  return 1;
  }


// Quit on a termination signal without a dialog
long TerminalWindow::onSignalQuit(FXObject*,FXSelector,void*){
  for(FXint w=0; w<(FXint)terminalwindows.size(); w++){
    terminalwindows[w]->saveGeometry();
    }
  saveSession();
  for(FXint w=0; w<(FXint)terminalwindows.size(); w++){
    terminalwindows[w]->terminateTabs();
    }
  getApp()->exit(0);
  return 1;
  }


// The tab bar and the terminal views have this window as target and message 0,
// so FXWindow::onConfigure forwards their own resize to us as SEL_CONFIGURE.
// FXShell::onConfigure would take that rectangle for the size of this window
// and shrink it to the size of a child; only the resize of the window itself,
// which comes from the application, counts
long TerminalWindow::onConfigure(FXObject* sender,FXSelector sel,void* ptr){
  if(sender!=getApp()) return 0;
  return FXMainWindow::onConfigure(sender,sel,ptr);
  }


// Show find bar
long TerminalWindow::onCmdFind(FXObject*,FXSelector,void*){
  findbar->show();
  showStatus("Find: type a pattern, Enter for the next match",false);
  recalc();
  findfield->setFocus();
  if(!findfield->getText().empty()) onCmdFindNext(nullptr,0,nullptr);
  return 1;
  }


// Find next
long TerminalWindow::onCmdFindNext(FXObject*,FXSelector,void*){
  FXString pattern;
  FXint count;
  if(0>current || current>=(FXint)tabs.size()) return 1;
  pattern=findfield->getText();
  if(pattern.empty()) return 1;
  if(tabs[current].view->findText(pattern,SEARCH_IGNORECASE)==0){
    findstatus->setText("0 matches");
    return 1;
    }
  tabs[current].view->findNext();
  count=tabs[current].view->getFindCount();
  FXString text;
  text.format("%d matches",count);
  findstatus->setText(text);
  if(findbar->shown()) showStatus(text,false);
  return 1;
  }


// Find previous
long TerminalWindow::onCmdFindPrev(FXObject*,FXSelector,void*){
  FXString pattern;
  FXint count;
  if(0>current || current>=(FXint)tabs.size()) return 1;
  pattern=findfield->getText();
  if(pattern.empty()) return 1;
  if(tabs[current].view->findText(pattern,SEARCH_IGNORECASE)==0){
    findstatus->setText("0 matches");
    return 1;
    }
  tabs[current].view->findPrev();
  count=tabs[current].view->getFindCount();
  FXString text;
  text.format("%d matches",count);
  findstatus->setText(text);
  if(findbar->shown()) showStatus(text,false);
  return 1;
  }


// Hide find bar
long TerminalWindow::onCmdFindClose(FXObject*,FXSelector,void*){
  findbar->hide();
  hideStatus();
  recalc();
  if(0<=current && current<(FXint)tabs.size()) tabs[current].view->setFocus();
  return 1;
  }


// Next tab
long TerminalWindow::onCmdNextTab(FXObject*,FXSelector,void*){
  if(!tabs.empty()) selectTab((current+1)%(FXint)tabs.size());
  return 1;
  }


// Previous tab
long TerminalWindow::onCmdPrevTab(FXObject*,FXSelector,void*){
  if(!tabs.empty()) selectTab((current+(FXint)tabs.size()-1)%(FXint)tabs.size());
  return 1;
  }


// Profile fields and profile switching inside the settings dialog. The dialog
// stays modal while New/Delete/select update the same field widgets.
class SettingsProfiles : public FXObject {
  FXDECLARE(SettingsProfiles)
public:
  Profiles *profiles;
  FXDialogBox *dialog;
  FXComboBox *profilecombo;
  FXTextField *namefield;
  FXTextField *shellfield;
  FXTextField *argsfield;
  FXTextField *dirfield;
  FXTextField *termfield;
  FXComboBox *encodingcombo;
  FXComboBox *fontcombo;
  FXSpinner *scrollback;
  FXComboBox *cursorcombo;
  FXCheckButton *closeonexit;
  FXCheckButton *logcheck;
  FXint current;
  SettingsProfiles():profiles(nullptr),dialog(nullptr),profilecombo(nullptr),namefield(nullptr),shellfield(nullptr),argsfield(nullptr),dirfield(nullptr),termfield(nullptr),encodingcombo(nullptr),fontcombo(nullptr),scrollback(nullptr),cursorcombo(nullptr),closeonexit(nullptr),logcheck(nullptr),current(0){}
  void bind(Profiles *p,FXDialogBox *d,FXComboBox *pc,FXTextField *nf,FXTextField *sf,FXTextField *af,FXTextField *df,FXTextField *tf,FXComboBox *ec,FXComboBox *fc,FXSpinner *sb,FXComboBox *cc,FXCheckButton *ce,FXCheckButton *lc){
    profiles=p; dialog=d; profilecombo=pc; namefield=nf; shellfield=sf; argsfield=af; dirfield=df; termfield=tf; encodingcombo=ec; fontcombo=fc; scrollback=sb; cursorcombo=cc; closeonexit=ce; logcheck=lc;
    }
  void load(){
    TerminalProfile *p;
    if(!profiles || profiles->count()<=0) return;
    current=FXCLAMP(0,current,profiles->count()-1);
    p=&profiles->at(current);
    profilecombo->setCurrentItem(current);
    namefield->setText(p->name);
    shellfield->setText(p->shell);
    argsfield->setText(p->arguments);
    dirfield->setText(p->directory);
    termfield->setText(p->term);
    encodingcombo->setCurrentItem(FXMAX(0,FXTerminal::findEncoding(p->encoding)));
    {
      FXint fontindex=0;
      if(!p->fontFace.empty()){
        FXint found=FXTerminal::findTerminalFont(p->fontFace);
        if(found>=0) fontindex=found+1;
        }
      fontcombo->setCurrentItem(fontindex);
    }
    scrollback->setValue(p->scrollback);
    cursorcombo->setCurrentItem(FXCLAMP(0,p->cursor,6));
    closeonexit->setCheck(p->closeOnExit);
    logcheck->setCheck(p->logSessions);
    }
  void store(){
    TerminalProfile *p;
    if(!profiles || current<0 || current>=profiles->count()) return;
    p=&profiles->at(current);
    p->name=namefield->getText();
    p->shell=shellfield->getText();
    p->arguments=argsfield->getText();
    p->directory=dirfield->getText();
    p->term=termfield->getText();
    if(p->term.empty()) p->term="xterm-256color";
    p->encoding=FXTerminal::getSupportedEncodingName(FXMAX(0,encodingcombo->getCurrentItem()));
    {
      FXint fontindex=fontcombo->getCurrentItem();
      p->fontFace=fontindex>0 ? fontcombo->getItem(fontindex) : FXString::null;
    }
    p->scrollback=scrollback->getValue();
    p->cursor=cursorcombo->getCurrentItem();
    p->closeOnExit=closeonexit->getCheck()!=0;
    p->logSessions=logcheck->getCheck()!=0;
    profilecombo->setItem(current,p->name);
    }
  void rebuild(FXint select){
    profilecombo->clearItems();
    for(FXint i=0; i<profiles->count(); i++) profilecombo->appendItem(profiles->at(i).name);
    current=FXCLAMP(0,select,profiles->count()-1);
    load();
    }
  static FXString makeId(Profiles *profiles,const FXString& name){
    FXString id;
    for(FXint i=0; i<name.length(); i++){
      FXchar c=name[i];
      if((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='-' || c=='_' || c=='.') id+=c;
      else if((c==' ' || c=='\t') && !id.empty() && id.tail()!='-') id+='-';
      }
    while(!id.empty() && id.tail()=='-') id.trunc(id.length()-1);
    if(id.empty()) id="profile";
    FXString base=id;
    for(FXint n=2; profiles->find(id)>=0; n++){
      id=base+"-"+FXString::value(n);
      }
    return id;
    }
  long onCmdProfileSelect(FXObject*,FXSelector,void*){
    FXint select=profilecombo ? profilecombo->getCurrentItem() : -1;
    if(select>=0 && select<profiles->count() && select!=current){
      store();
      current=select;
      load();
      }
    return 1;
    }
  long onCmdNewProfile(FXObject*,FXSelector,void*){
    FXString name;
    store();
    if(!FXInputDialog::getString(name,dialog,"New Profile","Profile name:")) return 1;
    name.trim();
    if(name.empty()) return 1;
    FXString id=makeId(profiles,name);
    TerminalProfile profile=profiles->at(current);
    profile.id=id;
    profile.name=name;
    profile.directory=FXString::null;
    profile.arguments=FXString::null;
    FXint index=profiles->add(profile);
    rebuild(index);
    return 1;
    }
  long onCmdDeleteProfile(FXObject*,FXSelector,void*){
    if(!profiles || current<=0){
      FXMessageBox::information(dialog,MBOX_OK,"Delete Profile","The built-in default profile cannot be deleted.");
      return 1;
      }
    store();
    if(FXMessageBox::question(dialog,MBOX_YES_NO,"Delete Profile","Delete profile \"%s\"?",profiles->at(current).name.text())!=MBOX_CLICKED_YES) return 1;
    FXString deleted=profiles->at(current).id;
    if(profiles->remove(deleted)){
      FXint index=profiles->find("default");
      rebuild(index>=0 ? index : 0);
      }
    return 1;
    }
  enum {
    ID_PROFILE_SELECT=FXDialogBox::ID_LAST,
    ID_PROFILE_NEW,
    ID_PROFILE_DELETE,
    ID_LAST
    };
  };

FXDEFMAP(SettingsProfiles) SettingsProfilesMap[]={
  FXMAPFUNC(SEL_COMMAND,SettingsProfiles::ID_PROFILE_SELECT,SettingsProfiles::onCmdProfileSelect),
  FXMAPFUNC(SEL_COMMAND,SettingsProfiles::ID_PROFILE_NEW,SettingsProfiles::onCmdNewProfile),
  FXMAPFUNC(SEL_COMMAND,SettingsProfiles::ID_PROFILE_DELETE,SettingsProfiles::onCmdDeleteProfile),
  };

FXIMPLEMENT(SettingsProfiles,FXObject,SettingsProfilesMap,ARRAYNUMBER(SettingsProfilesMap))


// Edit the active profile
long TerminalWindow::onCmdSettings(FXObject*,FXSelector,void*){
  FXint index=profiles.find(activeprofile);
  TerminalProfile *profile;
  Profiles originalprofiles=profiles;
  FXString originalactive=activeprofile;
  FXDialogBox dialog(this,"Terminal Profile");
  SettingsProfiles settingsprofiles;
  FXComboBox *profilecombo;
  FXVerticalFrame *body;
  FXHorizontalFrame *row;
  FXHorizontalFrame *buttons;
  FXTextField *namefield;
  FXTextField *shellfield;
  FXTextField *argsfield;
  FXTextField *dirfield;
  FXTextField *termfield;
  FXSpinner *scrollback;
  FXCheckButton *logcheck;
  FXCheckButton *enablelog;
  FXSpinner *maxsession;
  FXSpinner *keepsessions;
  FXSpinner *maxtotal;
  FXTextField *logdirfield;
  FXCheckButton *timestampcheck;
  FXCheckButton *closeonexit;
  FXComboBox *encodingcombo;
  FXComboBox *fontcombo;
  FXComboBox *cursorcombo;
  if(index<0) index=0;
  profile=&profiles.at(index);
  body=new FXVerticalFrame(&dialog,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y),0,0,0,0,8,8,8,8,6,6);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Profile:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  profilecombo=new FXComboBox(row,24,&settingsprofiles,SettingsProfiles::ID_PROFILE_SELECT,FXuint(COMBOBOX_STATIC)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  for(FXint i=0; i<profiles.count(); i++) profilecombo->appendItem(profiles.at(i).name);
  profilecombo->setCurrentItem(FXMAX(0,index));
  new FXButton(row,"New...",nullptr,&settingsprofiles,SettingsProfiles::ID_PROFILE_NEW,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  new FXButton(row,"Delete",nullptr,&settingsprofiles,SettingsProfiles::ID_PROFILE_DELETE,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y));
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Name:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  namefield=new FXTextField(row,30,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  namefield->setText(profile->name);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Shell:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  shellfield=new FXTextField(row,40,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  shellfield->setText(profile->shell);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Arguments:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  argsfield=new FXTextField(row,40,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  argsfield->setText(profile->arguments);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Directory:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  dirfield=new FXTextField(row,40,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  dirfield->setText(profile->directory);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"TERM:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  termfield=new FXTextField(row,20,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  termfield->setText(profile->term);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Encoding:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  encodingcombo=new FXComboBox(row,14,nullptr,0,FXuint(COMBOBOX_NORMAL)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  for(FXint i=0; i<FXTerminal::getSupportedEncodingCount(); i++) encodingcombo->appendItem(FXTerminal::getSupportedEncodingName(i));
  encodingcombo->setNumVisible(FXMIN(FXMAX(1,encodingcombo->getNumItems()),12));
  encodingcombo->setCurrentItem(FXMAX(0,FXTerminal::findEncoding(profile->encoding)));
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Font:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  fontcombo=new FXComboBox(row,26,this,ID_FONT_PREVIEW,FXuint(COMBOBOX_NORMAL)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  fontcombo->appendItem("Default (Automatic)");
  for(FXint i=0; i<FXTerminal::getTerminalFontCount(); i++) fontcombo->appendItem(FXTerminal::getTerminalFontName(i));
  fontcombo->setNumVisible(FXMIN(FXMAX(1,fontcombo->getNumItems()),12));
  fontcombo->setCurrentItem(0);
  if(!profile->fontFace.empty()){
    FXint fontindex=FXTerminal::findTerminalFont(profile->fontFace);
    if(fontindex>=0) fontcombo->setCurrentItem(fontindex+1);
    }
  FontLicenseTarget fontlicense(&dialog);
  fontlicense.combo=fontcombo;
  {
    FXButton *licensebutton=new FXButton(row,"?\tLicense of the selected font",nullptr,&fontlicense,FontLicenseTarget::ID_LICENSE,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_CENTER_Y)|FXuint(LAYOUT_FIX_WIDTH),0,0,26,0);
    FXint cur=fontcombo->getCurrentItem();
    FXString face=cur>0 ? fontcombo->getItem(cur) : FXString::null;
    if(!bundledFontLicenseFile(face).empty()) licensebutton->enable();
    else licensebutton->disable();
    fontlicensebutton=licensebutton;
    }
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Scrollback:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  scrollback=new FXSpinner(row,7,nullptr,0,FXuint(SPIN_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  scrollback->setRange(0,100000);
  scrollback->setValue(profile->scrollback);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Cursor:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  cursorcombo=new FXComboBox(row,20,nullptr,0,FXuint(COMBOBOX_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  cursorcombo->appendItem("Default");
  cursorcombo->appendItem("Block");
  cursorcombo->appendItem("Blinking block");
  cursorcombo->appendItem("Underline");
  cursorcombo->appendItem("Blinking underline");
  cursorcombo->appendItem("Bar");
  cursorcombo->appendItem("Blinking bar");
  cursorcombo->setCurrentItem(FXCLAMP(0,profile->cursor,6));
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  closeonexit=new FXCheckButton(row,"Close tab when the shell exits",nullptr,0,FXuint(CHECKBUTTON_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  closeonexit->setCheck(profile->closeOnExit);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  logcheck=new FXCheckButton(row,"Write a session log for this profile",nullptr,0,FXuint(CHECKBUTTON_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  logcheck->setCheck(profile->logSessions);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Session log:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  enablelog=new FXCheckButton(row,"Enable session logging",nullptr,0,FXuint(CHECKBUTTON_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  enablelog->setCheck(logoptions.enabled);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Session limit (KiB):",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  maxsession=new FXSpinner(row,8,nullptr,0,FXuint(SPIN_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  maxsession->setRange(64,65536);
  maxsession->setValue((FXint)(logoptions.maxSessionBytes/1024));
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Sessions kept:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  keepsessions=new FXSpinner(row,8,nullptr,0,FXuint(SPIN_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  keepsessions->setRange(1,200);
  keepsessions->setValue(logoptions.keepSessions);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Total limit (MiB):",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  maxtotal=new FXSpinner(row,8,nullptr,0,FXuint(SPIN_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  maxtotal->setRange(1,4096);
  maxtotal->setValue((FXint)(logoptions.maxTotalBytes/(1024*1024)));
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Log directory:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  logdirfield=new FXTextField(row,40,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  logdirfield->setText(logoptions.directory);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,140,0);
  timestampcheck=new FXCheckButton(row,"Show timestamps in history",nullptr,0,FXuint(CHECKBUTTON_NORMAL)|FXuint(LAYOUT_CENTER_Y));
  timestampcheck->setCheck(showTimestamps);
  settingsprofiles.bind(&profiles,&dialog,profilecombo,namefield,shellfield,argsfield,dirfield,termfield,encodingcombo,fontcombo,scrollback,cursorcombo,closeonexit,logcheck);
  settingsprofiles.current=FXMAX(0,index);
  buttons=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXButton(buttons,"Cancel",nullptr,&dialog,FXDialogBox::ID_CANCEL,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  new FXButton(buttons,"OK",nullptr,&dialog,FXDialogBox::ID_ACCEPT,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  if(dialog.execute(PLACEMENT_OWNER)){
    settingsprofiles.store();
    {
      FXint selected=FXCLAMP(0,settingsprofiles.current,profiles.count()-1);
      TerminalProfile &profile=profiles.at(selected);
      activeprofile=profile.id;
      profiles.setActive(activeprofile);
      {
        FXRegistry& reg=getApp()->reg();
        reg.writeBoolEntry("SESSIONLOG","enabled",enablelog->getCheck()!=0);
        reg.writeIntEntry("SESSIONLOG","maxSessionKiB",maxsession->getValue());
        reg.writeIntEntry("SESSIONLOG","keepSessions",keepsessions->getValue());
        reg.writeIntEntry("SESSIONLOG","maxTotalMiB",maxtotal->getValue());
        reg.writeStringEntry("SESSIONLOG","directory",logdirfield->getText().text());
        reg.writeBoolEntry("SESSIONLOG","showTimestamps",timestampcheck->getCheck()!=0);
        reg.writeIntEntry("SESSIONLOG","idleGapSeconds",idleGapSeconds);
        }
      loadLogOptions();
      if(historydialog){ delete historydialog; historydialog=nullptr; }
      profiles.save(getApp()->reg());
      getApp()->reg().write();
      launch=profiles.launch(profile);
      if(frame) frame->setProfileName(profile.name);
      // Refresh open tabs whose profile was edited or removed
      for(size_t i=0; i<tabs.size(); i++){
        FXint p=profiles.find(tabs[i].profileid);
        if(p>=0){
          tabs[i].view->setFontFace(effectiveFontFace(profiles.at(p).fontFace));
          tabs[i].view->setScrollbackLines(profiles.at(p).scrollback);
          tabs[i].view->setCursorStyle(profiles.at(p).cursor);
          }
        }
    }
    }
  else{
    profiles=originalprofiles;
    activeprofile=originalactive;
    for(size_t i=0; i<tabs.size(); i++){
      FXint p=profiles.find(tabs[i].profileid);
      if(p>=0) tabs[i].view->setFontFace(effectiveFontFace(profiles.at(p).fontFace));
      }
    }
  fontlicensebutton=nullptr;
  return 1;
  }


// An AppImage mounts the executable at a temporary path, so a launcher or
// desktop file pointing at it would stop working after the run
static FXbool runningFromAppImage(){
  const FXchar* image=getenv("APPIMAGE");
  const FXchar* dir=getenv("APPDIR");
  return (image && *image) || (dir && *dir);
  }


// Locate the launcher icon next to the executable or in the install data dir
static FXString foxtermIconPath(){
#if defined(WIN32)
  const FXchar* name="foxterm.ico";
#else
  const FXchar* name="foxterm.png";
#endif
  FXString dir(executableDirectory().c_str());
  FXString candidates[6];
  FXint count=0;
  candidates[count++]=dir+PATHSEPSTRING+name;
  candidates[count++]=dir+PATHSEPSTRING+".."+PATHSEPSTRING+"share"+PATHSEPSTRING+"foxterm"+PATHSEPSTRING+name;
  candidates[count++]=dir+PATHSEPSTRING+".."+PATHSEPSTRING+".."+PATHSEPSTRING+"share"+PATHSEPSTRING+"foxterm"+PATHSEPSTRING+name;
  candidates[count++]=FXString(PATHSEPSTRING)+"usr"+PATHSEPSTRING+"local"+PATHSEPSTRING+"share"+PATHSEPSTRING+"foxterm"+PATHSEPSTRING+name;
  candidates[count++]=FXString(PATHSEPSTRING)+"usr"+PATHSEPSTRING+"share"+PATHSEPSTRING+"foxterm"+PATHSEPSTRING+name;
  for(FXint i=0; i<count; i++){
    if(FXStat::isFile(candidates[i])) return candidates[i];
    }
  return FXString::null;
  }


// Create a desktop icon or application menu entry for this executable
FXbool TerminalWindow::createShortcut(FXbool menuentry){
  std::string iconfile;
  DesktopIconResult result;
  FXString text;
  if(runningFromAppImage()) return false;
  iconfile=foxtermIconPath().text();
  result=menuentry ? createMenuEntry(executablePath(),iconfile) : createDesktopIcon(executablePath(),iconfile);
  if(!result.ok){
    FXMessageBox::error(this,MBOX_OK,"Shortcut","%s",result.error.c_str());
    text.format("Could not create the %s: %s",menuentry ? "menu entry" : "desktop icon",result.error.c_str());
    showStatus(text);
    return false;
    }
  text.format("%s created: %s",menuentry ? "Menu entry" : "Desktop icon",result.path.c_str());
  showStatus(text);
  return true;
  }


long TerminalWindow::onCmdCreateDesktopIcon(FXObject*,FXSelector,void*){
  createShortcut(false);
  return 1;
  }


long TerminalWindow::onCmdCreateMenuEntry(FXObject*,FXSelector,void*){
  createShortcut(true);
  return 1;
  }


// Desktop and menu shortcuts are unavailable inside an AppImage
long TerminalWindow::onUpdCreateShortcut(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,!runningFromAppImage());
  }


// Preview a font choice immediately on the open tabs of the profile
long TerminalWindow::onCmdFontPreview(FXObject* sender,FXSelector,void*){
  FXComboBox *combo=static_cast<FXComboBox*>(sender);
  FXString face;
  FXint fontindex;
  if(!combo) return 1;
  fontindex=combo->getCurrentItem();
  face=fontindex>0 ? combo->getItem(fontindex) : FXString::null;
  if(fontlicensebutton){
    if(!bundledFontLicenseFile(face).empty()) fontlicensebutton->enable();
    else fontlicensebutton->disable();
    }
  for(size_t i=0; i<tabs.size(); i++){
    if(tabs[i].profileid==activeprofile) tabs[i].view->setFontFace(effectiveFontFace(face));
    }
  return 1;
  }


// Report the selected font size in the footer when the user zooms a tab
long TerminalWindow::onCmdFontZoom(FXObject* sender,FXSelector,void*){
  FXTerminal *view=static_cast<FXTerminal*>(sender);
  FXString text;
  FXint size;
  if(!view || current<0 || current>=(FXint)tabs.size() || tabs[current].view!=view) return 1;
  fontZoom=view->getFontZoom();
  {
    FXRegistry& reg=getApp()->reg();
    reg.writeIntEntry("APPEARANCE","fontZoom",fontZoom);
    reg.write();
    }
  size=view->getFontSize();
  if(size%10==0) text.format("Font size: %d pt (%d%%)",size/10,100+fontZoom*10);
  else text.format("Font size: %d.%d pt (%d%%)",size/10,size%10,100+fontZoom*10);
  showStatus(text);
  return 1;
  }


// Apply the global transparency settings to every terminal view of this window
void TerminalWindow::applyTransparency(){
  for(size_t i=0; i<tabs.size(); i++){
    tabs[i].view->setBackgroundOpacity(backgroundOpacity);
    tabs[i].view->setTransparencyMode(TRANSPARENCY_BACKGROUND);
    }
  }


// Set the global background opacity on every open window
void TerminalWindow::setTransparencySettings(FXint,FXint percent){
  FXint o=FXCLAMP(0,percent,100);
  FXRegistry& reg=getApp()->reg();
  for(size_t i=0; i<terminalwindows.size(); i++){
    TerminalWindow *w=terminalwindows[i];
    w->transparencyMode=TRANSPARENCY_BACKGROUND;
    w->backgroundOpacity=o;
    w->applyTransparency();
    }
  reg.writeIntEntry("APPEARANCE","transparencyMode",TRANSPARENCY_BACKGROUND);
  reg.writeIntEntry("APPEARANCE","backgroundOpacity",o);
  reg.write();
  FXString text;
  text.format("Background opacity: %d%%",o);
  showStatus(text);
  }


// Select the background opacity percentage
long TerminalWindow::onCmdBackgroundOpacity(FXObject*,FXSelector sel,void*){
  static const FXint values[6]={100,85,70,50,25,0};
  FXint index=(FXint)FXSELID(sel)-ID_BGOPACITY0;
  if(index<0 || index>5) return 1;
  setTransparencySettings(TRANSPARENCY_BACKGROUND,values[index]);
  return 1;
  }


// Check the active background opacity percentage
long TerminalWindow::onUpdBackgroundOpacity(FXObject* sender,FXSelector sel,void*){
  static const FXint values[6]={100,85,70,50,25,0};
  FXint index=(FXint)FXSELID(sel)-ID_BGOPACITY0;
  if(index<0 || index>5) return 1;
  sender->handle(this,(values[index]==backgroundOpacity) ? FXSEL(SEL_COMMAND,FXWindow::ID_CHECK) : FXSEL(SEL_COMMAND,FXWindow::ID_UNCHECK),nullptr);
  return 1;
  }


// Return the preset that matches the colors in use.  A theme loaded from a
// file or from the desktop has another surface color and matches nothing, so
// the menu shows no check rather than the wrong one.
FXuint TerminalWindow::detectThemePreset() const {
  FXColor surface=getApp()->getTheme()->color(ROLE_SURFACE);
  if(surface==FXRGB(212,208,200)) return THEME_PRESET_CLASSIC;
  if(surface==FXRGB(45,45,45)) return THEME_PRESET_DARK;
  if(surface==FXRGB(239,240,241)) return THEME_PRESET_BREEZE;
  if(surface==FXRGB(32,35,38)) return THEME_PRESET_BREEZE_DARK;
  if(surface==FXRGB(51,51,59)) return THEME_PRESET_BREEZE_DARK_LAYAN;
  if(surface==FXRGB(31,42,57)) return THEME_PRESET_BONAFIDES_DARK;
  return 0;
  }


// Check the entry of the theme in use and nothing else
void TerminalWindow::updateThemeMenu(){
  classicTheme->setCheck(themePreset==THEME_PRESET_CLASSIC);
  darkTheme->setCheck(themePreset==THEME_PRESET_DARK);
  breezeTheme->setCheck(themePreset==THEME_PRESET_BREEZE);
  breezeDarkTheme->setCheck(themePreset==THEME_PRESET_BREEZE_DARK);
  breezeDarkLayanTheme->setCheck(themePreset==THEME_PRESET_BREEZE_DARK_LAYAN);
  bonaFidesDarkTheme->setCheck(themePreset==THEME_PRESET_BONAFIDES_DARK);
  }


// Switch the application theme
long TerminalWindow::onTheme(FXObject*,FXSelector sel,void*){
  FXTheme theme=*getApp()->getTheme();
  FXString name;
  FXString label;
  switch(FXSELID(sel)){
    case ID_THEME_DARK:
      theme.setDark();
      themePreset=THEME_PRESET_DARK;
      name="dark";
      label="FOX dark";
      break;
    case ID_THEME_BREEZE:
      theme.setBreezeLight();
      themePreset=THEME_PRESET_BREEZE;
      name="breeze";
      label="FOX Breeze Light";
      break;
    case ID_THEME_BREEZE_DARK:
      theme.setBreezeDark();
      themePreset=THEME_PRESET_BREEZE_DARK;
      name="breeze-dark";
      label="FOX Breeze Dark";
      break;
    case ID_THEME_BREEZE_DARK_LAYAN:
      theme.setBreezeDarkLayan();
      themePreset=THEME_PRESET_BREEZE_DARK_LAYAN;
      name="breeze-dark-layan";
      label="FOX Breeze Dark Layan";
      break;
    case ID_THEME_BONAFIDES_DARK:
      theme.setBonaFidesDark();
      themePreset=THEME_PRESET_BONAFIDES_DARK;
      name="bonafides-dark";
      label="FOX BonaFides Dark";
      break;
    default:
      theme.setClassic();
      themePreset=THEME_PRESET_CLASSIC;
      name="classic";
      label="FOX default";
      break;
    }
  updateThemeMenu();
  // FXApp::init reads this key again, so the choice survives a restart; write
  // it out now rather than waiting for a clean quit
  getApp()->reg().writeStringEntry("SETTINGS","theme",name.text());
  getApp()->reg().write();
  if(skin==SKIN_LCARS && savedNormalThemeValid){
    savedNormalTheme=theme;
    getApp()->setTheme(Lcars::makeTheme(savedNormalTheme));
    }
  else{
    getApp()->setTheme(theme);
    }
  for(size_t i=0; i<terminalwindows.size(); i++){
    terminalwindows[i]->applyMenusTheme(getApp()->getTheme());
    }
  showStatus(FXString("Theme: ")+label);
  return 1;
  }


// Check the skin entry in use
void TerminalWindow::updateSkinMenu(){
  if(normalSkin) normalSkin->setCheck(skin==SKIN_NORMAL);
  if(lcarsSkin) lcarsSkin->setCheck(skin==SKIN_LCARS);
  }


// Reset the left rail to its defaults and fill the leading slots with the
// shells detected on this machine; returns the number of shells found
static FXint resetLeftRailShells(LcarsFrame *frame){
  for(FXint i=0; i<LCARS_RAIL_SLOTS; i++){
    LcarsRailEntry e;
    LcarsFrame::defaultRailEntry(i,e);
    frame->setRailEntry(i,e);
    }
  std::vector<LcarsRailEntry> shells;
  scanRailShells(shells);
  for(size_t i=0; i<shells.size() && i<(size_t)LCARS_RAIL_SLOTS; i++){
    frame->setRailEntry((FXint)i,shells[i]);
    }
  return (FXint)shells.size();
  }


// Load the rail entries; missing keys keep the defaults
void TerminalWindow::loadRail(){
  FXRegistry& reg=getApp()->reg();
  FXbool firstsetup=!reg.existingSection("LCARS_RAIL");
  for(FXint i=0; i<LCARS_RAIL_TOTAL_SLOTS; i++){
    LcarsRailEntry e;
    FXString key;
    LcarsFrame::defaultRailEntry(i,e);
    key.format("type%d",i);
    e.type=FXCLAMP(LCARS_RAIL_LABEL,reg.readIntEntry("LCARS_RAIL",key.text(),e.type),LCARS_RAIL_RESET);
    key.format("label%d",i);
    e.label=reg.readStringEntry("LCARS_RAIL",key.text(),e.label.text());
    key.format("command%d",i);
    e.command=reg.readStringEntry("LCARS_RAIL",key.text(),e.command.text());
    // Old scans quoted the WSL distribution name, which wsl.exe does not accept
    if(e.command.length()>13 && e.command.left(11)=="wsl.exe -d " && e.command[11]=='"' && e.command[e.command.length()-1]=='"'){
      FXString distro=e.command.mid(12,e.command.length()-13);
      if(distro.find(' ')<0) e.command="wsl.exe -d "+distro;
      }
    key.format("format%d",i);
    e.format=reg.readStringEntry("LCARS_RAIL",key.text(),e.format.text());
    // The rightmost footer block is the Footer widget; migrate old default
    // label or plain clock entries there to it
    if(i==LCARS_RAIL_SLOTS+LCARS_BOTTOM_SLOTS-1 &&
       ((e.type==LCARS_RAIL_LABEL && (e.label.empty() || e.label=="ACCESS 04")) ||
        e.type==LCARS_RAIL_CLOCK ||
        e.type==LCARS_RAIL_FOOTER)){
      LcarsFrame::defaultRailEntry(i,e);
      }
    // The header corner is the shell reset entry; migrate stored old defaults
    if(i==LCARS_RAIL_HEADER_SLOT && e.type==LCARS_RAIL_LABEL && (e.label.empty() || e.label=="CONFIGURE")){
      LcarsFrame::defaultRailEntry(i,e);
      }
    // The bottom slot right of the left caption is now the date and time
    if(i==LCARS_RAIL_SLOTS+1 && e.type==LCARS_RAIL_LABEL && (e.label=="SYS 742" || e.label.empty())){
      LcarsFrame::defaultRailEntry(i,e);
      }
    // The left rail no longer carries default captions or clocks
    if(i<LCARS_RAIL_SLOTS){
      if(e.type==LCARS_RAIL_CLOCK && (e.format=="%H:%M" || e.format=="%d-%m-%y")){
        LcarsFrame::defaultRailEntry(i,e);
        }
      else if(e.type==LCARS_RAIL_LABEL && (e.label=="SYS STAT" || e.label=="VT100" || e.label=="FILE SYS" ||
              e.label=="BASH LOG" || e.label=="LOGS 01-05" || e.label=="PROCESS" || e.label=="NET/COM")){
        LcarsFrame::defaultRailEntry(i,e);
        }
      }
    frame->setRailEntry(i,e);
    }
  frame->setLeftCount(reg.readIntEntry("LCARS_RAIL","leftcount",LCARS_RAIL_SLOTS));
  frame->setBottomCount(reg.readIntEntry("LCARS_RAIL","bottomcount",LCARS_BOTTOM_DEFAULT));
  frame->setLeftWidth(reg.readIntEntry("LCARS_RAIL","leftwidth",0));
  if(firstsetup){
    FXint count=resetLeftRailShells(frame);
    frame->setLeftCount(count>0 ? count : 1);
    saveRail();
    }
  }


// Write the rail entries
void TerminalWindow::saveRail(){
  FXRegistry& reg=getApp()->reg();
  for(FXint i=0; i<LCARS_RAIL_TOTAL_SLOTS; i++){
    const LcarsRailEntry& e=frame->getRailEntry(i);
    FXString key;
    key.format("type%d",i);
    reg.writeIntEntry("LCARS_RAIL",key.text(),e.type);
    key.format("label%d",i);
    reg.writeStringEntry("LCARS_RAIL",key.text(),e.label.text());
    key.format("command%d",i);
    reg.writeStringEntry("LCARS_RAIL",key.text(),e.command.text());
    key.format("format%d",i);
    reg.writeStringEntry("LCARS_RAIL",key.text(),e.format.text());
    }
  reg.writeIntEntry("LCARS_RAIL","leftcount",frame->getLeftCount());
  reg.writeIntEntry("LCARS_RAIL","bottomcount",frame->getBottomCount());
  reg.writeIntEntry("LCARS_RAIL","leftwidth",frame->getLeftWidth());
  reg.write();
  }


// A command entry of the left or bottom rail was clicked: run the command in
// a new tab of the active profile, through its shell
long TerminalWindow::onCmdRailRun(FXObject*,FXSelector,void* ptr){
  FXint slot=(FXint)(FXival)ptr;
  const LcarsRailEntry& e=frame->getRailEntry(slot);
  if(e.type==LCARS_RAIL_RESET){
    // Rescan the shells and size the left rail to the number of shells found
    FXint count=resetLeftRailShells(frame);
    frame->setLeftCount(count>0 ? count : 1);
    saveRail();
    for(size_t i=0; i<terminalwindows.size(); i++){
      if(terminalwindows[i]!=this) terminalwindows[i]->loadRail();
      }
    return 1;
    }
  FXint index=profiles.find(activeprofile);
  FXTerminalLaunch l=launch;
  if(e.command.empty()) return 1;
  if(index>=0) l=profiles.launch(profiles.at(index));
#if defined(WIN32)
  l.shell="cmd.exe";
  l.arguments=FXString("/c \"")+e.command+"\"";
#else
  FXString quoted="'";
  for(FXint i=0; i<e.command.length(); i++){
    if(e.command[i]=='\'') quoted+="'\\''";
    else quoted+=e.command[i];
    }
  quoted+="'";
  if(l.shell.empty()) l.shell="/bin/sh";
  l.arguments=FXString("-c ")+quoted;
#endif
  if(addTab(l,activeprofile)){
    // Name the new tab after the rail button that opened it
    FXString tabname=e.label.empty() ? e.command : e.label;
    if(!tabname.empty()){
      FXint tabindex=(FXint)tabs.size()-1;
      tabs[tabindex].title=tabname;
      updateTabTitle(tabindex);
      }
    }
  return 1;
  }


static void setupClockFormatHelp(FXDialogBox& dialog);


// Enable only the fields that the chosen rail entry type actually uses
class RailEntryTypeTarget : public FXObject {
public:
  enum { ID_TYPE=1 };
  FXComboBox *typecombo;
  FXTextField *labelfield;
  FXTextField *commandfield;
  FXTextField *formatfield;
  FXButton *helpbutton;
  RailEntryTypeTarget():FXObject(),typecombo(nullptr),labelfield(nullptr),commandfield(nullptr),formatfield(nullptr),helpbutton(nullptr){}
  void updateFields(){
    FXint type=typecombo ? typecombo->getCurrentItem() : LCARS_RAIL_LABEL;
    FXbool uselabel=false;
    FXbool usecommand=false;
    FXbool useformat=false;
    switch(type){
      case LCARS_RAIL_LABEL:
        uselabel=true;
        break;
      case LCARS_RAIL_COMMAND:
        uselabel=true;
        usecommand=true;
        break;
      case LCARS_RAIL_CLOCK:
      case LCARS_RAIL_FOOTER:
        useformat=true;
        break;
      case LCARS_RAIL_RESET:
        uselabel=true;
        break;
      default:
        break;
      }
    if(labelfield){ if(uselabel) labelfield->enable(); else labelfield->disable(); }
    if(commandfield){ if(usecommand) commandfield->enable(); else commandfield->disable(); }
    if(formatfield){ if(useformat) formatfield->enable(); else formatfield->disable(); }
    if(helpbutton){ if(useformat) helpbutton->enable(); else helpbutton->disable(); }
    }
  long handle(FXObject*,FXSelector sel,void*){
    if((FXSELTYPE(sel)==SEL_COMMAND || FXSELTYPE(sel)==SEL_CHANGED) && FXSELID(sel)==ID_TYPE){
      updateFields();
      return 1;
      }
    return 0;
    }
  };


// Edit the entry the popup was opened for
long TerminalWindow::onCmdRailConfigure(FXObject*,FXSelector,void*){
  FXint slot=frame->getRailMenuSlot();
  if(slot<0 || slot>=LCARS_RAIL_TOTAL_SLOTS) return 1;
  LcarsRailEntry e=frame->getRailEntry(slot);
  FXDialogBox dialog(this,"Rail Entry");
  FXDialogBox formathelp(&dialog,"Clock Format Help",FXuint(DECOR_TITLE)|FXuint(DECOR_BORDER)|FXuint(DECOR_RESIZE)|FXuint(DECOR_CLOSE),0,0,720,560);
  setupClockFormatHelp(formathelp);
  formathelpdialog=&formathelp;
  FXVerticalFrame *body=new FXVerticalFrame(&dialog,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y),0,0,0,0,8,8,8,8,6,6);
  FXHorizontalFrame *row;
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Type:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,110,0);
  RailEntryTypeTarget typetarget;
  FXComboBox *typecombo=new FXComboBox(row,14,&typetarget,RailEntryTypeTarget::ID_TYPE,FXuint(COMBOBOX_NORMAL)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  typecombo->appendItem("Label");
  typecombo->appendItem("Command");
  typecombo->appendItem("Clock");
  typecombo->appendItem("Tab count");
  typecombo->appendItem("Profile");
  typecombo->appendItem("Footer");
  typecombo->appendItem("Reset");
  typecombo->setNumVisible(7);
  typecombo->setCurrentItem(e.type);
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Caption:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,110,0);
  FXTextField *labelfield=new FXTextField(row,30,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  labelfield->setText(e.label);
  typetarget.typecombo=typecombo;
  typetarget.labelfield=labelfield;
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Command:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,110,0);
  FXTextField *commandfield=new FXTextField(row,30,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  commandfield->setText(e.command);
  typetarget.commandfield=commandfield;
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Clock format:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,110,0);
  FXTextField *formatfield=new FXTextField(row,30,nullptr,0,FXuint(TEXTFIELD_NORMAL)|FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y));
  formatfield->setText(e.format);
  typetarget.formatfield=formatfield;
  FXButton *helpbutton=new FXButton(row,"?\tClock format help",nullptr,this,ID_RAIL_FORMAT_HELP,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_Y)|FXuint(LAYOUT_FIX_WIDTH),0,0,26,0);
  typetarget.helpbutton=helpbutton;
  typetarget.updateFields();
  new FXLabel(body,"A command entry opens a new tab and runs the command through the shell\nof the active profile.  A clock uses strftime codes plus %Q for a stardate,\ne.g. %H:%M:%S, %a %d.%m. or STARDATE %Q.\nTab count and profile show the live figure of the window.",nullptr,FXuint(LAYOUT_FILL_X)|FXuint(JUSTIFY_LEFT));
  FXHorizontalFrame *buttons=new FXHorizontalFrame(body,FXuint(LAYOUT_FILL_X)|FXuint(PACK_UNIFORM_WIDTH));
  new FXButton(buttons,"&OK",nullptr,&dialog,FXDialogBox::ID_ACCEPT,FXuint(BUTTON_INITIAL)|FXuint(BUTTON_DEFAULT)|FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  new FXButton(buttons,"&Cancel",nullptr,&dialog,FXDialogBox::ID_CANCEL,FXuint(BUTTON_DEFAULT)|FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  if(!dialog.execute(PLACEMENT_OWNER)){
    formathelpdialog=nullptr;
    return 1;
    }
  formathelpdialog=nullptr;
  e.type=FXCLAMP(LCARS_RAIL_LABEL,typecombo->getCurrentItem(),LCARS_RAIL_RESET);
  e.label=labelfield->getText();
  e.command=commandfield->getText();
  e.format=formatfield->getText();
  if(e.type==LCARS_RAIL_CLOCK && e.format.empty()) e.format="%H:%M";
  frame->setRailEntry(slot,e);
  saveRail();
  for(size_t i=0; i<terminalwindows.size(); i++){
    if(terminalwindows[i]!=this) terminalwindows[i]->loadRail();
    }
  return 1;
  }


// Build the non-modal clock format help window
static void setupClockFormatHelp(FXDialogBox& dialog){
  static const FXchar helptext[]=
    "Clock format\n"
    "\n"
    "Clock entries are formatted with the C library strftime() function,\n"
    "plus %Q for a Star Trek stardate.\n"
    "Literal text is copied unchanged; conversion specifiers start with %.\n"
    "\n"
    "Examples:\n"
    "  %H:%M:%S            14:05:09\n"
    "  %a %d.%m.%Y         Sun 27.04.2020\n"
    "  %Y-%m-%d %H:%M:%S   2020-04-27 14:05:09\n"
    "  STARDATE %Q         STARDATE 41153.7\n"
    "\n"
    "Date:\n"
    "  %Y  year with century           %y  year without century (00-99)\n"
    "  %C  century (year/100)          %G  ISO 8601 week-based year\n"
    "  %g  ISO 8601 week-based year, no century\n"
    "  %m  month (01-12)               %b  abbreviated month name\n"
    "  %B  full month name             %h  same as %b\n"
    "  %d  day of month (01-31)        %e  day of month ( 1-31)\n"
    "  %j  day of year (001-366)       %u  weekday (1-7, Monday=1)\n"
    "  %w  weekday (0-6, Sunday=0)     %a  abbreviated weekday name\n"
    "  %A  full weekday name\n"
    "  %U  week (00-53, Sunday first)  %W  week (00-53, Monday first)\n"
    "  %V  ISO 8601 week (01-53)\n"
    "\n"
    "Time:\n"
    "  %H  hour, 24-hour (00-23)       %k  hour, 24-hour ( 0-23)\n"
    "  %I  hour, 12-hour (01-12)       %l  hour, 12-hour ( 1-12)\n"
    "  %M  minute (00-59)              %S  second (00-60)\n"
    "  %p  AM or PM                    %P  am or pm\n"
    "  %R  same as %H:%M               %T  same as %H:%M:%S\n"
    "  %r  locale 12-hour time\n"
    "\n"
    "Combined, locale and timezone:\n"
    "  %D  same as %m/%d/%y            %F  same as %Y-%m-%d\n"
    "  %c  locale date and time        %x  locale date\n"
    "  %X  locale time                 %s  seconds since the Epoch\n"
    "  %z  timezone offset (+hhmm/-hhmm)\n"
    "  %Z  timezone name\n"
    "\n"
    "Special:\n"
    "  %Q  stardate (1000 units/year, 1948-01-01 = 00000.0, one decimal)\n"
    "  %%  literal %                   %n  newline\n"
    "  %t  tab\n";
  FXVerticalFrame *body=new FXVerticalFrame(&dialog,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y),0,0,0,0,8,8,8,8,6,6);
  FXHorizontalFrame *textbox=new FXHorizontalFrame(body,FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y),0,0,0,0,0,0,0,0);
  FXText *text=new FXText(textbox,nullptr,0,FXuint(TEXT_READONLY)|FXuint(TEXT_WORDWRAP)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y));
  text->setVisibleRows(30);
  text->setVisibleColumns(80);
  text->setText(helptext,(FXint)strlen(helptext));
  FXHorizontalFrame *buttons=new FXHorizontalFrame(body,FXuint(LAYOUT_FILL_X)|FXuint(PACK_UNIFORM_WIDTH));
  FXButton *close=new FXButton(buttons,"&Close",nullptr,&dialog,FXDialogBox::ID_CANCEL,FXuint(BUTTON_INITIAL)|FXuint(BUTTON_DEFAULT)|FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  close->setFocus();
  }


// Show or raise the strftime specifiers supported by clock entries
long TerminalWindow::onCmdRailFormatHelp(FXObject*,FXSelector,void*){
  if(formathelpdialog){
    if(!formathelpdialog->id()) formathelpdialog->create();
    if(!formathelpdialog->shown()) formathelpdialog->show(PLACEMENT_OWNER);
    formathelpdialog->raise();
    }
  return 1;
  }


// Holds the spinners of the rail configuration dialog so its Reset button can
// restore the default figures
class RailConfigTarget : public FXObject {
public:
  enum { ID_RESET=1 };
  FXSpinner *countspinner;
  FXSpinner *widthspinner;
  FXint defaultcount;
  FXint defaultwidth;
  FXbool resetrequested;
  RailConfigTarget():FXObject(),countspinner(nullptr),widthspinner(nullptr),defaultcount(0),defaultwidth(0),resetrequested(false){}
  long handle(FXObject*,FXSelector sel,void*){
    if(FXSELTYPE(sel)==SEL_COMMAND && FXSELID(sel)==ID_RESET){
      if(countspinner) countspinner->setValue(defaultcount);
      if(widthspinner) widthspinner->setValue(defaultwidth);
      resetrequested=true;
      return 1;
      }
    return 0;
    }
  };


// Configure the number of buttons (and the width) of the left or bottom rail
long TerminalWindow::onCmdRailConfigureRail(FXObject*,FXSelector,void*){
  FXint slot=frame->getRailMenuSlot();
  if(slot<0 || slot>=LCARS_RAIL_HEADER_SLOT) return 1;
  FXbool bottom=(slot>=LCARS_RAIL_SLOTS && slot<LCARS_RAIL_HEADER_SLOT);
  FXDialogBox dialog(this,bottom ? "Configure Bottom Rail" : "Configure Left Rail",FXuint(DECOR_TITLE)|FXuint(DECOR_BORDER));
  FXVerticalFrame *body=new FXVerticalFrame(&dialog,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y),0,0,0,0,8,8,8,8,6,6);
  FXHorizontalFrame *row;
  RailConfigTarget configtarget;
  row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
  new FXLabel(row,"Buttons:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,110,0);
  FXSpinner *countspinner=new FXSpinner(row,4,this,0,FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
  countspinner->setRange(1,bottom ? LCARS_BOTTOM_SLOTS : LCARS_RAIL_SLOTS);
  countspinner->setValue(bottom ? frame->getBottomCount() : frame->getLeftCount());
  configtarget.countspinner=countspinner;
  configtarget.defaultcount=bottom ? LCARS_BOTTOM_SLOTS : LCARS_RAIL_SLOTS;
  FXSpinner *widthspinner=nullptr;
  if(!bottom){
    row=new FXHorizontalFrame(body,LAYOUT_FILL_X);
    new FXLabel(row,"Width:",nullptr,FXuint(LAYOUT_FIX_WIDTH)|FXuint(LAYOUT_CENTER_Y)|FXuint(JUSTIFY_RIGHT),0,0,110,0);
    widthspinner=new FXSpinner(row,4,this,0,FXuint(FRAME_SUNKEN)|FXuint(FRAME_THICK)|FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_CENTER_Y));
    widthspinner->setRange(0,600);
    widthspinner->setIncrement(4);
    widthspinner->setValue(frame->getLeftWidth());
    new FXLabel(row," pixels, 0 = automatic",nullptr,LAYOUT_CENTER_Y);
    configtarget.widthspinner=widthspinner;
    configtarget.defaultwidth=0;
    }
  FXHorizontalFrame *buttons=new FXHorizontalFrame(body,FXuint(LAYOUT_FILL_X)|FXuint(PACK_UNIFORM_WIDTH));
  new FXButton(buttons,"&Reset",nullptr,&configtarget,RailConfigTarget::ID_RESET,FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_LEFT));
  new FXButton(buttons,"&OK",nullptr,&dialog,FXDialogBox::ID_ACCEPT,FXuint(BUTTON_INITIAL)|FXuint(BUTTON_DEFAULT)|FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  new FXButton(buttons,"&Cancel",nullptr,&dialog,FXDialogBox::ID_CANCEL,FXuint(BUTTON_DEFAULT)|FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  if(!dialog.execute(PLACEMENT_OWNER)) return 1;
  if(bottom){
    frame->setBottomCount((FXint)countspinner->getValue());
    }
  else{
    frame->setLeftWidth((FXint)widthspinner->getValue());
    if(configtarget.resetrequested){
      FXint count=resetLeftRailShells(frame);
      frame->setLeftCount(count>0 ? count : 1);
      }
    else{
      frame->setLeftCount((FXint)countspinner->getValue());
      }
    }
  saveRail();
  for(size_t i=0; i<terminalwindows.size(); i++){
    if(terminalwindows[i]!=this) terminalwindows[i]->loadRail();
    }
  return 1;
  }


// The top-left corner and the bottom-left corner entry are always present
static FXbool mandatoryRailSlot(FXint slot){
  return slot==LCARS_RAIL_HEADER_SLOT || slot==LCARS_RAIL_SLOTS;
  }


// Clear is not offered for the mandatory corner entries
long TerminalWindow::onUpdRailClear(FXObject* sender,FXSelector,void*){
  return setEnabled(sender,this,!mandatoryRailSlot(frame->getRailMenuSlot()));
  }


// Configure Rail applies to the left and bottom rails; the header corner and
// the right rail block have no count or width
long TerminalWindow::onUpdRailConfigureRail(FXObject* sender,FXSelector,void*){
  FXint slot=frame->getRailMenuSlot();
  return setEnabled(sender,this,0<=slot && slot<LCARS_RAIL_HEADER_SLOT);
  }


// Reset the entry the popup was opened for to an empty label
long TerminalWindow::onCmdRailClear(FXObject*,FXSelector,void*){
  FXint slot=frame->getRailMenuSlot();
  if(slot<0 || slot>=LCARS_RAIL_TOTAL_SLOTS) return 1;
  if(mandatoryRailSlot(slot)) return 1;
  LcarsRailEntry e;
  frame->setRailEntry(slot,e);
  saveRail();
  for(size_t i=0; i<terminalwindows.size(); i++){
    if(terminalwindows[i]!=this) terminalwindows[i]->loadRail();
    }
  return 1;
  }


// Apply the current skin to this window without restarting its terminals
void TerminalWindow::applySkin(){
  FXbool on=(skin==SKIN_LCARS);
  // The LCARS frame draws its own title bar and resize edges, but the
  // compositor still needs DECOR_RESIZE so maximize and resize requests work
  setDecorations(on ? DECOR_RESIZE : DECOR_ALL);
  if(frame) frame->setBackColor(on ? Lcars::black() : getApp()->getTheme()->color(ROLE_WINDOW_BG));
  if(contents) contents->setBackColor(on ? Lcars::black() : getApp()->getTheme()->color(ROLE_WINDOW_BG));
  if(tabrow) tabrow->setBackColor(on ? Lcars::black() : getApp()->getTheme()->color(ROLE_WINDOW_BG));
  if(switcher) switcher->setBackColor(on ? Lcars::black() : getApp()->getTheme()->color(ROLE_WINDOW_BG));
  if(frame) frame->setLcars(on);
  if(tabbar) tabbar->setLcars(on);
  if(newbutton) newbutton->setLcars(on);
  if(menubutton) menubutton->setLcars(on);
  for(size_t i=0; i<tabs.size(); i++){
    FXint p=profiles.find(tabs[i].profileid);
    FXString face=p>=0 ? profiles.at(p).fontFace : FXString::null;
    if(on) tabs[i].view->applyColorScheme(Lcars::terminalScheme());
    else tabs[i].view->resetColorScheme();
    tabs[i].view->setFontFace(effectiveFontFace(face));
    }
  updateSkinMenu();
  if(frame){
    frame->setTabCount((FXint)tabs.size());
    {
      FXint p=profiles.find(activeprofile);
      frame->setProfileName(p>=0 ? profiles.at(p).name : FXString::null);
    }
    updateLcarsTitle();
    frame->recalc();
    frame->update();
    }
  if(tabbar) tabbar->recalc();
  recalc();
  layout();
  }

// Select the skin from the menu
long TerminalWindow::onSkin(FXObject*,FXSelector sel,void*){
  setSkinSettings(FXSELID(sel)==ID_SKIN_LCARS ? SKIN_LCARS : SKIN_NORMAL);
  return 1;
  }


// Re-apply the theme to a popup menu and all of its cascades
static void applyThemeToPopup(FXWindow *win,FXTheme *theme){
  if(!win) return;
  win->applyTheme(theme);
  if(win->id()) win->update();
  for(FXWindow *child=win->getFirst(); child; child=child->getNext()){
    applyThemeToPopup(child,theme);
    }
  }


// Re-apply the theme to the popup menus of this window
void TerminalWindow::applyMenusTheme(FXTheme *theme){
  applyThemeToPopup(mainmenu,theme);
  applyThemeToPopup(contextmenu,theme);
  applyThemeToPopup(encodingmenu,theme);
  applyThemeToPopup(modemenu,theme);
  applyThemeToPopup(tabmenu,theme);
  applyThemeToPopup(transparencymenu,theme);
  applyThemeToPopup(bgopacitymenu,theme);
  applyThemeToPopup(thememenu,theme);
  applyThemeToPopup(skinmenu,theme);
  applyThemeToPopup(railmenu,theme);
  }


// Set the global skin on every open window and remember it
void TerminalWindow::setSkinSettings(FXint value){
  FXint wanted=(value==SKIN_LCARS) ? SKIN_LCARS : SKIN_NORMAL;
  applySkinTheme(getApp(),wanted);
  for(size_t i=0; i<terminalwindows.size(); i++){
    terminalwindows[i]->skin=wanted;
    terminalwindows[i]->applySkin();
    terminalwindows[i]->applyMenusTheme(getApp()->getTheme());
    }
  getApp()->reg().writeStringEntry("APPEARANCE","skin",wanted==SKIN_LCARS ? "lcars" : "normal");
  getApp()->reg().write();
  showStatus(wanted==SKIN_LCARS ? "Skin: LCARS" : "Skin: Normal");
  }


// About
long TerminalWindow::onCmdAbout(FXObject*,FXSelector,void*){
  static const FXchar projecturl[]="https://github.com/majorkingleo/fox-toolkit-phase2";
  FXDialogBox dialog(this,"About FOXTerm LCARS",FXuint(DECOR_TITLE)|FXuint(DECOR_BORDER));
  FXVerticalFrame *body=new FXVerticalFrame(&dialog,FXuint(LAYOUT_FILL_X)|FXuint(LAYOUT_FILL_Y),0,0,0,0,18,18,14,14,8,8);
  FXString heading;
  heading.format("FOXTerm LCARS %s",FOXTERM_VERSION_STRING);
  new FXLabel(body,heading,nullptr,FXuint(JUSTIFY_LEFT)|FXuint(LAYOUT_FILL_X));
  new FXLabel(body,"A LCARS-styled terminal emulator built on the FOX toolkit.",nullptr,FXuint(JUSTIFY_LEFT)|FXuint(LAYOUT_FILL_X));
  new FXLabel(body,"Copyright (C) 2026 Martin Oberzalek",nullptr,FXuint(JUSTIFY_LEFT)|FXuint(LAYOUT_FILL_X));
  new FXButton(body,projecturl,nullptr,this,ID_ABOUT_URL,FXuint(BUTTON_TOOLBAR)|FXuint(JUSTIFY_LEFT)|FXuint(LAYOUT_FILL_X));
  FXHorizontalFrame *buttons=new FXHorizontalFrame(body,FXuint(LAYOUT_FILL_X)|FXuint(PACK_UNIFORM_WIDTH));
  FXButton *close=new FXButton(buttons,"&Close",nullptr,&dialog,FXDialogBox::ID_CANCEL,FXuint(BUTTON_INITIAL)|FXuint(BUTTON_DEFAULT)|FXuint(FRAME_RAISED)|FXuint(FRAME_THICK)|FXuint(LAYOUT_RIGHT));
  close->setFocus();
  dialog.execute(PLACEMENT_OWNER);
  return 1;
  }


// Open the project page from the About dialog
long TerminalWindow::onCmdAboutUrl(FXObject* sender,FXSelector sel,void*){
  static FXString url="https://github.com/majorkingleo/fox-toolkit-phase2";
  return onCmdOpenUrl(sender,sel,&url);
  }


// Destructor
TerminalWindow::~TerminalWindow(){
  for(size_t i=0; i<tabs.size(); i++){
    if(tabs[i].log){
      if(tabs[i].view) tabs[i].view->setSessionLog(nullptr);
      tabs[i].log->close(-1);
      delete tabs[i].log;
      tabs[i].log=nullptr;
      }
    }
  for(FXint i=0; i<(FXint)terminalwindows.size(); i++){
    if(terminalwindows[i]==this){ terminalwindows.erase(terminalwindows.begin()+i); break; }
    }

  // A queued chore or timer must not outlive its target
  getApp()->removeChore(this);
  getApp()->removeTimeout(this);

  // Menu panes are owned, not children; delete every one before the window
  // goes, or their commands keep a target that no longer exists
  delete tabmenu;
  delete skinmenu;
  delete thememenu;
  delete encodingmenu;
  delete modemenu;
  delete contextmenu;
  delete transparencymenu;
  transparencymenu=nullptr;
  delete bgopacitymenu;
  delete railmenu;
  delete mainmenu;
  delete smallicon;
  delete bigicon;
  }

