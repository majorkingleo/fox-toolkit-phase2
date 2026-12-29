// Mixed-DPI scale check for FoxTerm on Win32.
//
// Drives the real TerminalWindow across the attached monitors and records what
// FOX reports for the window, terminal grid, fonts and LCARS chrome, plus a
// real mouse click on the "+" button on each monitor.  Also detaches a tab and
// repeats the move on the detached window.
#include "fx.h"
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <algorithm>

// Test-only visibility into the protected application helpers so the harness
// can read the LCARS frame metrics and trigger detachTab.  No layout change.
#define protected public
#include "LcarsFrame.h"
#include "LcarsButton.h"
#include "TerminalTabBar.h"
#include "TerminalWindow.h"
#undef protected

using namespace FX;

static int failures=0;
static int checks=0;

static void checkf(bool ok,const char* what,...){
  char text[1024];
  va_list ap;
  va_start(ap,what);
  vsnprintf(text,sizeof(text),what,ap);
  va_end(ap);
  checks++;
  if(!ok) failures++;
  printf("  [%s] %s\n",ok ? "PASS" : "FAIL",text);
  }

typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
typedef HRESULT (WINAPI *GetDpiForMonitorFn)(HMONITOR,int,UINT*,UINT*);
static GetDpiForWindowFn pGetDpiForWindow=nullptr;
static GetDpiForMonitorFn pGetDpiForMonitor=nullptr;

static void loadDPIProcs(){
  HMODULE user=GetModuleHandleA("user32.dll");
  HMODULE shcore=LoadLibraryA("shcore.dll");
  if(user) pGetDpiForWindow=(GetDpiForWindowFn)(void*)GetProcAddress(user,"GetDpiForWindow");
  if(shcore) pGetDpiForMonitor=(GetDpiForMonitorFn)(void*)GetProcAddress(shcore,"GetDpiForMonitor");
  }

static int nativeDpi(HWND hwnd){
  if(pGetDpiForWindow && hwnd) return (int)pGetDpiForWindow(hwnd);
  HDC dc=GetDC(hwnd);
  int dpi=dc ? GetDeviceCaps(dc,LOGPIXELSX) : 96;
  if(dc) ReleaseDC(hwnd,dc);
  return dpi>0 ? dpi : 96;
  }

struct Monitor {
  RECT bounds;
  RECT work;
  int  dpi;
  bool primary;
  char name[64];
  };

static BOOL CALLBACK enumMonitorProc(HMONITOR hmon,HDC, LPRECT,LPARAM data){
  std::vector<Monitor> *out=(std::vector<Monitor>*)data;
  MONITORINFOEXA info;
  memset(&info,0,sizeof(info));
  info.cbSize=sizeof(info);
  if(!GetMonitorInfoA(hmon,&info)) return TRUE;
  Monitor m;
  memset(&m,0,sizeof(m));
  m.bounds=info.rcMonitor;
  m.work=info.rcWork;
  m.primary=(info.dwFlags&MONITORINFOF_PRIMARY)!=0;
  strncpy(m.name,info.szDevice,sizeof(m.name)-1);
  UINT dx=0,dy=0;
  if(pGetDpiForMonitor && SUCCEEDED(pGetDpiForMonitor(hmon,0,&dx,&dy)) && dx>0) m.dpi=dx;
  else{
    POINT pt;
    pt.x=info.rcMonitor.left+(info.rcMonitor.right-info.rcMonitor.left)/2;
    pt.y=info.rcMonitor.top+(info.rcMonitor.bottom-info.rcMonitor.top)/2;
    HWND hwnd=WindowFromPoint(pt);
    m.dpi=nativeDpi(hwnd);
    }
  out->push_back(m);
  return TRUE;
  }

static void pump(FXApp& app,int milliseconds){
  DWORD start=GetTickCount();
  do{
    app.runWhileEvents(0);
    Sleep(10);
    }while((int)(GetTickCount()-start)<milliseconds);
  app.runWhileEvents(0);
  }

struct Metrics {
  int  dpi;
  int  foxdpi;
  double scale;
  int  x,y,w,h;
  int  vdpi;
  double vscale;
  int  pad,cols,rows;
  int  fontH,ascent,descent,cellw,fontSize,fontRes;
  int  tabbarH,tabbarDefault,barFontH;
  int  header,footer,leftrail,rightrail;
  int  titleH,labelH,railH;
  double barPx,titlePx,labelPx,railPx;
  int  btnW,btnH;
  int  ruleH;
  };

static double fontPixels(FXFont* f,int sysdpi){
  int res;
  if(!f) return 0.0;
  res=f->getResolution();
  if(res<=0) res=sysdpi>0?sysdpi:96;
  return (double)f->getFontDesc().size*(double)res/720.0;
  }

static int textWidthMax(FXFont* f){
  int adv=0;
  if(!f) return 0;
  adv=FXMAX(1,f->getTextWidth("M",1));
  adv=FXMAX(adv,f->getTextWidth("W",1));
  for(char c='0'; c<='9'; c++){
    char s[2]={c,0};
    adv=FXMAX(adv,f->getTextWidth(s,1));
    }
  return adv;
  }

static FXTerminal* activeView(TerminalWindow* win){
  if(!win) return nullptr;
  if(win->current>=0 && win->current<(FXint)win->tabs.size()) return win->tabs[win->current].view;
  if(!win->tabs.empty()) return win->tabs[0].view;
  return nullptr;
  }

static Metrics snapshot(TerminalWindow* win){
  Metrics m;
  memset(&m,0,sizeof(m));
  HWND hwnd=(HWND)win->id();
  m.dpi=nativeDpi(hwnd);
  m.foxdpi=win->getWindowDPI();
  m.scale=win->getDisplayScale();
  m.x=win->getX();
  m.y=win->getY();
  m.w=win->getWidth();
  m.h=win->getHeight();
  FXTerminal* view=activeView(win);
  if(view){
    m.vdpi=view->getWindowDPI();
    m.vscale=view->getDisplayScale();
    m.pad=view->getPadding();
    m.cols=view->getColumns();
    m.rows=view->getRows();
    FXFont* f=view->getFont();
    if(f){
      m.fontH=f->getFontHeight();
      m.ascent=f->getFontAscent();
      m.descent=f->getFontDescent();
      m.cellw=textWidthMax(f);
      m.fontSize=f->getFontDesc().size;
      m.fontRes=f->getResolution();
      }
    }
  if(win->tabbar){
    m.tabbarH=win->tabbar->getHeight();
    m.tabbarDefault=win->tabbar->getDefaultHeight();
    FXFont* bf=win->tabbar->getBarFont();
    if(bf){ m.barFontH=bf->getFontHeight(); m.barPx=fontPixels(bf,win->getApp()->getDPI()); }
    }
  if(win->frame){
    m.header=win->frame->headerHeight();
    m.footer=win->frame->footerHeight();
    m.leftrail=win->frame->leftRailWidth();
    m.rightrail=win->frame->rightRailWidth();
    FXFont* tf=win->frame->getTitleFont();
    FXFont* lf=win->frame->getLabelFont();
    FXFont* rf=win->frame->getRailFont();
    int sysdpi=win->getApp()->getDPI();
    if(tf){ m.titleH=tf->getFontHeight(); m.titlePx=fontPixels(tf,sysdpi); }
    if(lf){ m.labelH=lf->getFontHeight(); m.labelPx=fontPixels(lf,sysdpi); }
    if(rf){ m.railH=rf->getFontHeight(); m.railPx=fontPixels(rf,sysdpi); }
    }
  if(win->newbutton){
    m.btnW=win->newbutton->getWidth();
    m.btnH=win->newbutton->getHeight();
    }
  if(win->rule) m.ruleH=win->rule->getHeight();
  return m;
  }

static void printMetrics(const char* label,const Metrics& m){
  printf("  %s\n",label);
  printf("    native_dpi=%d fox_dpi=%d scale=%.3f view_dpi=%d view_scale=%.3f\n",
         m.dpi,m.foxdpi,m.scale,m.vdpi,m.vscale);
  printf("    window=%dx%d at %d,%d\n",m.w,m.h,m.x,m.y);
  printf("    terminal: pad=%d cols=%d rows=%d cellw=%d fontH=%d ascent=%d descent=%d font_size=%d res=%d\n",
         m.pad,m.cols,m.rows,m.cellw,m.fontH,m.ascent,m.descent,m.fontSize,m.fontRes);
  printf("    tabbar: h=%d default=%d bar_font_h=%d\n",m.tabbarH,m.tabbarDefault,m.barFontH);
  printf("    frame: header=%d footer=%d leftrail=%d rightrail=%d titleH=%d labelH=%d railH=%d\n",
         m.header,m.footer,m.leftrail,m.rightrail,m.titleH,m.labelH,m.railH);
  printf("    font px: bar=%.2f title=%.2f label=%.2f rail=%.2f\n",m.barPx,m.titlePx,m.labelPx,m.railPx);
  printf("    newbutton=%dx%d rule_h=%d\n",m.btnW,m.btnH,m.ruleH);
  }

static int roundScale(int base,double scale){
  return FXMAX(1,(int)(base*scale+0.5));
  }

static void checkScalePair(const char* name,const Metrics& lo,const Metrics& hi,double basePad){
  // lo is the 100% monitor (96 dpi), hi the 125% monitor (120 dpi) unless the
  // monitors differ; normalize by the actual scale ratio.
  double sLo=lo.scale>0 ? lo.scale : 1.0;
  double sHi=hi.scale>0 ? hi.scale : 1.0;
  double ratio=sHi/sLo;
  printf("  -- scale comparison %s: scale %.3f -> %.3f (ratio %.3f)\n",name,sLo,sHi,ratio);
  checkf(hi.dpi!=lo.dpi,"%s: monitors have different native DPI (%d vs %d)",name,lo.dpi,hi.dpi);
  checkf(hi.foxdpi==hi.dpi,"%s: FOX window DPI matches native (%d == %d)",name,hi.foxdpi,hi.dpi);
  checkf(lo.foxdpi==lo.dpi,"%s: FOX window DPI matches native (%d == %d)",name,lo.foxdpi,lo.dpi);
  checkf(hi.vdpi==hi.foxdpi && lo.vdpi==lo.foxdpi,"%s: terminal view inherits window DPI (%d/%d, %d/%d)",name,lo.vdpi,lo.foxdpi,hi.vdpi,hi.foxdpi);
  checkf(fabs(hi.scale-ratio*lo.scale)<0.01,"%s: display scale follows DPI (%.3f -> %.3f)",name,lo.scale,hi.scale);
  checkf(fabs(hi.vscale-lo.vscale*ratio)<0.01,"%s: terminal view scale follows DPI (%.3f -> %.3f)",name,lo.vscale,hi.vscale);

  // Window geometry scales with the monitor.
  double ew=lo.w*ratio;
  double eh=lo.h*ratio;
  checkf(fabs(hi.w-ew)<=3.0,"%s: window width scales (%.0f -> %d, expected %.0f)",name,(double)lo.w,hi.w,ew);
  checkf(fabs(hi.h-eh)<=3.0,"%s: window height scales (%.0f -> %d, expected %.0f)",name,(double)lo.h,hi.h,eh);

  // Terminal cell metrics scale with the monitor; the grid keeps its logical size.
  checkf(fabs(hi.cellw-lo.cellw*ratio)<=1.0,"%s: cell pitch scales (%d -> %d, expected %.1f)",name,lo.cellw,hi.cellw,lo.cellw*ratio);
  checkf(fabs(hi.fontH-lo.fontH*ratio)<=2.0,"%s: terminal font height scales (%d -> %d, expected %.1f)",name,lo.fontH,hi.fontH,lo.fontH*ratio);
  int colTol=FXMAX(2,(int)(lo.cols*0.05));
  int rowTol=FXMAX(2,(int)(lo.rows*0.08));
  checkf(abs(hi.cols-lo.cols)<=colTol,"%s: terminal columns stay logical (%d -> %d)",name,lo.cols,hi.cols);
  checkf(abs(hi.rows-lo.rows)<=rowTol,"%s: terminal rows stay logical (%d -> %d)",name,lo.rows,hi.rows);

  // Terminal padding follows the window scale, with the minimum of 6 px.
  int expLoPad=FXMAX(6,(int)(basePad*sLo+0.5));
  int expHiPad=FXMAX(6,(int)(basePad*sHi+0.5));
  checkf(lo.pad==expLoPad,"%s: padding on low-DPI monitor follows window scale (%d, expected %d)",name,lo.pad,expLoPad);
  checkf(hi.pad==expHiPad,"%s: padding on high-DPI monitor follows window scale (%d, expected %d)",name,hi.pad,expHiPad);

  // Font pixel em sizes follow the monitor exactly (the point size stays the
  // same while the font resolution follows the window DPI).
  checkf(fabs(hi.barPx-lo.barPx*ratio)<=0.35,"%s: tab bar font pixel size scales (%.2f -> %.2f)",name,lo.barPx,hi.barPx);
  checkf(fabs(hi.titlePx-lo.titlePx*ratio)<=0.35,"LCARS title font pixel size scales (%.2f -> %.2f)",lo.titlePx,hi.titlePx);
  checkf(fabs(hi.labelPx-lo.labelPx*ratio)<=0.35,"LCARS label font pixel size scales (%.2f -> %.2f)",lo.labelPx,hi.labelPx);
  checkf(fabs(hi.railPx-lo.railPx*ratio)<=0.35,"LCARS rail font pixel size scales (%.2f -> %.2f)",lo.railPx,hi.railPx);

  // Rendered heights are quantized by GDI hinting, so allow a few pixels.
  checkf(fabs(hi.barFontH-lo.barFontH*ratio)<=FXMAX(3.0,lo.barFontH*ratio*0.08),"%s: tab bar font height scales (%d -> %d)",name,lo.barFontH,hi.barFontH);
  checkf(fabs(hi.tabbarH-lo.tabbarH*ratio)<=FXMAX(3.0,lo.tabbarH*ratio*0.08),"%s: tab bar height scales (%d -> %d)",name,lo.tabbarH,hi.tabbarH);
  checkf(fabs(hi.tabbarDefault-lo.tabbarDefault*ratio)<=FXMAX(3.0,lo.tabbarDefault*ratio*0.08),"%s: tab bar default height scales (%d -> %d)",name,lo.tabbarDefault,hi.tabbarDefault);

  // LCARS chrome metrics follow the window scale.
  checkf(hi.header==roundScale(lo.header,ratio),"LCARS header scales (%d -> %d, expected %d)",lo.header,hi.header,roundScale(lo.header,ratio));
  checkf(hi.footer==roundScale(lo.footer,ratio),"LCARS footer scales (%d -> %d, expected %d)",lo.footer,hi.footer,roundScale(lo.footer,ratio));
  checkf(hi.rightrail==roundScale(lo.rightrail,ratio),"LCARS right rail scales (%d -> %d, expected %d)",lo.rightrail,hi.rightrail,roundScale(lo.rightrail,ratio));
  checkf(fabs(hi.leftrail-lo.leftrail*ratio)<=FXMAX(5.0,lo.leftrail*ratio*0.06),"LCARS left rail scales (%d -> %d)",lo.leftrail,hi.leftrail);
  checkf(fabs(hi.titleH-lo.titleH*ratio)<=FXMAX(3.0,lo.titleH*ratio*0.08),"LCARS title font height scales (%d -> %d)",lo.titleH,hi.titleH);
  checkf(fabs(hi.labelH-lo.labelH*ratio)<=FXMAX(3.0,lo.labelH*ratio*0.08),"LCARS label font height scales (%d -> %d)",lo.labelH,hi.labelH);
  checkf(fabs(hi.railH-lo.railH*ratio)<=FXMAX(3.0,lo.railH*ratio*0.08),"LCARS rail font height scales (%d -> %d)",lo.railH,hi.railH);
  checkf(fabs(hi.btnH-lo.btnH*ratio)<=FXMAX(3.0,lo.btnH*ratio*0.08),"new button height scales (%d -> %d)",lo.btnH,hi.btnH);
  }

// Find the button screen rectangle implied by the FOX layout and compare it
// with what Win32 reports for the widget window; then click its center with the
// real mouse and verify that a new tab was created.
static void clickNewButton(FXApp& app,TerminalWindow* win,const char* where){
  if(!win || !win->newbutton){ checkf(false,"%s: no new button",where); return; }
  HWND hwnd=(HWND)win->id();
  HWND bhwnd=(HWND)win->newbutton->id();
  RECT br;
  GetWindowRect(bhwnd,&br);
  int cx=0,cy=0;
  for(FXWindow* w=win->newbutton; w && w!=win; w=w->getParent()){ cx+=w->getX(); cy+=w->getY(); }
  POINT origin={0,0};
  ClientToScreen(hwnd,&origin);
  int ex=origin.x+cx;
  int ey=origin.y+cy;
  int ew=win->newbutton->getWidth();
  int eh=win->newbutton->getHeight();
  int rw=br.right-br.left;
  int rh=br.bottom-br.top;
  checkf(abs(br.left-ex)<=2 && abs(br.top-ey)<=2,
         "%s: new button screen position matches FOX layout (%d,%d vs %d,%d)",where,br.left,br.top,ex,ey);
  checkf(abs(rw-ew)<=2 && abs(rh-eh)<=2,
         "%s: new button screen size matches FOX layout (%dx%d vs %dx%d)",where,rw,rh,ew,eh);
  int before=(int)win->tabs.size();
  SetForegroundWindow(hwnd);
  SetWindowPos(hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
  SetCursorPos((br.left+br.right)/2,(br.top+br.bottom)/2);
  Sleep(40);
  mouse_event(MOUSEEVENTF_LEFTDOWN,0,0,0,0);
  Sleep(30);
  mouse_event(MOUSEEVENTF_LEFTUP,0,0,0,0);
  pump(app,500);
  SetWindowPos(hwnd,HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
  int after=(int)win->tabs.size();
  checkf(after==before+1,"%s: real mouse click on + opens a tab (%d -> %d)",where,before,after);
  }

static bool moveToMonitor(FXApp& app,TerminalWindow* win,const Monitor& mon){
  HWND hwnd=(HWND)win->id();
  RECT wr;
  GetWindowRect(hwnd,&wr);
  int w=wr.right-wr.left;
  int h=wr.bottom-wr.top;
  int x=mon.work.left+((mon.work.right-mon.work.left)-w)/2;
  int y=mon.work.top+((mon.work.bottom-mon.work.top)-h)/2;
  if(x<mon.work.left) x=mon.work.left;
  if(y<mon.work.top) y=mon.work.top;
  SetWindowPos(hwnd,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
  DWORD start=GetTickCount();
  bool seen=false;
  while((int)(GetTickCount()-start)<2500){
    app.runWhileEvents(0);
    Sleep(10);
    if(nativeDpi(hwnd)==mon.dpi){
      if(!seen) seen=true;
      if((int)(GetTickCount()-start)>=400) break;
      }
    }
  pump(app,250);
  bool ok=seen && win->getWindowDPI()==mon.dpi;
  if(!ok){
    printf("  !! move to %s failed: native=%d fox=%d expected=%d\n",mon.name,nativeDpi(hwnd),win->getWindowDPI(),mon.dpi);
    }
  return ok;
  }

static TerminalWindow* findOtherWindow(FXApp& app,TerminalWindow* notthis){
  FXWindow *root=app.getRootWindow();
  if(!root) return nullptr;
  for(FXWindow* w=root->getFirst(); w; w=w->getNext()){
    TerminalWindow* tw=dynamic_cast<TerminalWindow*>(w);
    if(tw && tw!=notthis) return tw;
    }
  return nullptr;
  }

int main(int argc,char** argv){
  // Use a private registry location for the check so the user's FoxTerm.ini
  // is not touched.  The caller may point FOXTERM_SCALE_APPDATA at a scratch
  // directory; otherwise use the temp directory.
  char defaultdir[MAX_PATH];
  const char* appdata=getenv("FOXTERM_SCALE_APPDATA");
  if(!appdata || !appdata[0]){
    GetTempPathA(MAX_PATH,defaultdir);
    strncat(defaultdir,"foxterm-scale-check",sizeof(defaultdir)-strlen(defaultdir)-1);
    appdata=defaultdir;
    }
  CreateDirectoryA(appdata,nullptr);
  SetEnvironmentVariableA("APPDATA",appdata);
  (void)argc;

  // FXApp::init establishes per-monitor-v2 awareness; monitor DPI queries
  // must happen after it or Windows virtualizes them to 96 DPI.
  FXApp application("FoxTermScaleCheck");
  int fargc=1;
  application.init(fargc,argv);

  loadDPIProcs();
  std::vector<Monitor> monitors;
  EnumDisplayMonitors(nullptr,nullptr,enumMonitorProc,(LPARAM)&monitors);
  std::sort(monitors.begin(),monitors.end(),[](const Monitor& a,const Monitor& b){
    return a.bounds.left<b.bounds.left;
    });
  printf("Monitors:\n");
  for(size_t i=0;i<monitors.size();i++){
    printf("  [%u] %s primary=%d bounds=%ld,%ld %ldx%ld work=%ld,%ld %ldx%ld dpi=%d scale=%.2f\n",
           (unsigned)i,monitors[i].name,monitors[i].primary ? 1:0,
           monitors[i].bounds.left,monitors[i].bounds.top,
           monitors[i].bounds.right-monitors[i].bounds.left,
           monitors[i].bounds.bottom-monitors[i].bounds.top,
           monitors[i].work.left,monitors[i].work.top,
           monitors[i].work.right-monitors[i].work.left,
           monitors[i].work.bottom-monitors[i].work.top,
           monitors[i].dpi,monitors[i].dpi/96.0);
    }
  if(monitors.size()<2){
    printf("error: need at least two monitors for the mixed-DPI check\n");
    return 2;
    }
  // Pick a low-DPI and a high-DPI monitor.
  int lo=-1,hi=-1;
  for(size_t i=0;i<monitors.size();i++){
    if(lo<0 || monitors[i].dpi<monitors[lo].dpi) lo=(int)i;
    if(hi<0 || monitors[i].dpi>monitors[hi].dpi) hi=(int)i;
    }
  if(lo==hi || monitors[lo].dpi==monitors[hi].dpi){
    printf("error: no monitors with different DPI found\n");
    return 2;
    }
  printf("Using low-DPI monitor [%d] (%s, %d dpi) and high-DPI monitor [%d] (%s, %d dpi)\n",
         lo,monitors[lo].name,monitors[lo].dpi,hi,monitors[hi].name,monitors[hi].dpi);

  if(application.reg().readStringEntry("SETTINGS","theme",nullptr)==nullptr){
    FXTheme theme=*application.getTheme();
    theme.setBonaFidesDark();
    application.setTheme(theme);
    }
  TerminalWindow::registerBundledFonts();
  TerminalWindow::setSessionLogEnabled(false);
  TerminalWindow::setSessionPersistence(false);
  TerminalWindow *win=nullptr;
  {
    Profiles profiles;
    profiles.load(application.reg());
    FXint selected=profiles.find(profiles.getActive());
    if(selected<0) selected=0;
    TerminalProfile chosen=profiles.at(selected);
    FXTerminalLaunch launch=profiles.launch(chosen);
    win=new TerminalWindow(&application,launch,chosen.id,true,false);
    }
  new FXToolTip(&application,0);
  application.create();
  pump(application,1500);

  printf("\n== LCARS skin ==\n");
  printf("app-wide display scale: %.3f\n",application.getDisplayScale());
  checkf(win->tabs.size()==1,"initial tab count is 1 (%u)",(unsigned)win->tabs.size());
  checkf(win->getSkinSetting()==1,"initial skin is LCARS (%d)",win->getSkinSetting());

  moveToMonitor(application,win,monitors[lo]);
  pump(application,300);
  Metrics loM=snapshot(win);
  printMetrics("on low-DPI monitor (initial):",loM);
  clickNewButton(application,win,"low-DPI");

  moveToMonitor(application,win,monitors[hi]);
  pump(application,300);
  Metrics hiM=snapshot(win);
  printMetrics("on high-DPI monitor:",hiM);
  clickNewButton(application,win,"high-DPI");

  double lcarsBasePad=application.getTheme()->metric(METRIC_PADDING,1.0);
  checkScalePair("LCARS",loM,hiM,lcarsBasePad);

  // Back to the low-DPI monitor and back again: sizes and metrics must round-trip.
  moveToMonitor(application,win,monitors[lo]);
  pump(application,300);
  Metrics loM2=snapshot(win);
  printMetrics("back on low-DPI monitor:",loM2);
  checkf(abs(loM2.w-loM.w)<=2 && abs(loM2.h-loM.h)<=2,
         "LCARS: window size round-trips (%dx%d -> %dx%d)",loM.w,loM.h,loM2.w,loM2.h);
  checkf(abs(loM2.cellw-loM.cellw)<=1 && abs(loM2.fontH-loM.fontH)<=1,
         "LCARS: terminal metrics round-trip (cellw %d->%d fontH %d->%d)",loM.cellw,loM2.cellw,loM.fontH,loM2.fontH);
  checkf(abs(loM2.header-loM.header)<=1 && abs(loM2.footer-loM.footer)<=1,
         "LCARS: frame metrics round-trip (header %d->%d footer %d->%d)",loM.header,loM2.header,loM.footer,loM2.footer);

  // Detach the first tab into its own window; the process keeps running and
  // the detached window must follow the monitor scale on its own.
  printf("\n== detach and per-window scale ==\n");
  FXint tabcount=(FXint)win->tabs.size();
  checkf(tabcount>=2,"have at least two tabs to detach (%d)",tabcount);
  FXTerminal* detachedView=win->tabs[0].view;
  FXTerminal* stayView=win->tabs[1].view;
  FXString title=win->tabs[0].title;
  win->detachTab(0);
  pump(application,800);
  TerminalWindow* detached=findOtherWindow(application,win);
  checkf(detached!=nullptr,"detach created a new top-level window");
  if(detached){
    checkf(detached->tabs.size()==1,"detached window has the moved tab (%u)",(unsigned)detached->tabs.size());
    checkf(win->tabs.size()==(size_t)(tabcount-1),"source window kept the other tabs (%u)",(unsigned)win->tabs.size());
    checkf(detached->tabs.size()==1 && detached->tabs[0].view==detachedView,"detached window keeps the same terminal view");
    checkf(detachedView->isRunning(),"detached tab child process is still running");
    checkf(!win->tabs.empty() && win->tabs[0].view==stayView,"source window keeps its own terminal view");
    checkf(stayView->isRunning(),"source tab child process is still running");

    // Record the source window on the low-DPI monitor; moving the detached
    // window must not change it.
    moveToMonitor(application,win,monitors[lo]);
    pump(application,300);
    Metrics srcBefore=snapshot(win);

    moveToMonitor(application,detached,monitors[lo]);
    pump(application,300);
    Metrics dLo=snapshot(detached);
    printMetrics("detached window on low-DPI monitor:",dLo);
    clickNewButton(application,detached,"detached low-DPI");

    moveToMonitor(application,detached,monitors[hi]);
    pump(application,300);
    Metrics dHi=snapshot(detached);
    printMetrics("detached window on high-DPI monitor:",dHi);
    clickNewButton(application,detached,"detached high-DPI");
    checkScalePair("detached LCARS",dLo,dHi,lcarsBasePad);

    Metrics srcAfter=snapshot(win);
    checkf(srcAfter.foxdpi==srcBefore.foxdpi && srcAfter.scale==srcBefore.scale,
           "source window keeps its DPI/scale while the detached window moves (%d/%.3f -> %d/%.3f)",
           srcBefore.foxdpi,srcBefore.scale,srcAfter.foxdpi,srcAfter.scale);
    checkf(srcAfter.cellw==srcBefore.cellw && srcAfter.fontH==srcBefore.fontH && srcAfter.header==srcBefore.header,
           "source window keeps its metrics while the detached window moves (cellw %d->%d header %d->%d)",
           srcBefore.cellw,srcAfter.cellw,srcBefore.header,srcAfter.header);

    // Move the detached window back and check the round trip.
    moveToMonitor(application,detached,monitors[lo]);
    pump(application,300);
    Metrics dLo2=snapshot(detached);
    checkf(abs(dLo2.w-dLo.w)<=2 && abs(dLo2.h-dLo.h)<=2,
           "detached window size round-trips (%dx%d -> %dx%d)",dLo.w,dLo.h,dLo2.w,dLo2.h);
    checkf(abs(dLo2.cellw-dLo.cellw)<=1 && abs(dLo2.fontH-dLo.fontH)<=1,
           "detached terminal metrics round-trip (cellw %d->%d fontH %d->%d)",dLo.cellw,dLo2.cellw,dLo.fontH,dLo2.fontH);
    }

  // Normal skin: terminal padding and tab strip still follow the monitor scale.
  printf("\n== normal skin ==\n");
  win->setSkinSettings(0);
  pump(application,500);
  checkf(win->getSkinSetting()==0,"switched to normal skin");
  moveToMonitor(application,win,monitors[lo]);
  pump(application,300);
  Metrics nLo=snapshot(win);
  printMetrics("normal skin on low-DPI monitor:",nLo);
  moveToMonitor(application,win,monitors[hi]);
  pump(application,300);
  Metrics nHi=snapshot(win);
  printMetrics("normal skin on high-DPI monitor:",nHi);
  double nRatio=nHi.scale/nLo.scale;
  checkf(fabs(nHi.cellw-nLo.cellw*nRatio)<=1.0,"normal skin: cell pitch scales (%d -> %d)",nLo.cellw,nHi.cellw);
  checkf(fabs(nHi.fontH-nLo.fontH*nRatio)<=2.0,"normal skin: terminal font height scales (%d -> %d)",nLo.fontH,nHi.fontH);
  checkf(fabs(nHi.tabbarH-nLo.tabbarH*nRatio)<=3.0,"normal skin: tab bar height scales (%d -> %d)",nLo.tabbarH,nHi.tabbarH);
  // Padding: the theme metric is 6 in the BonaFides dark theme, so the expected
  // values are max(6, round(6*scale)), i.e. 6 at 100% and 8 at 125%.
  double basePad=application.getTheme()->metric(METRIC_PADDING,1.0);
  int expLo=FXMAX(6,(int)(basePad*nLo.scale+0.5));
  int expHi=FXMAX(6,(int)(basePad*nHi.scale+0.5));
  printf("  theme base padding %.1f -> expected %d at scale %.3f, %d at scale %.3f\n",
         basePad,expLo,nLo.scale,expHi,nHi.scale);
  checkf(nLo.pad==expLo,"normal skin: terminal padding on low-DPI monitor follows window scale (%d, expected %d)",nLo.pad,expLo);
  checkf(nHi.pad==expHi,"normal skin: terminal padding on high-DPI monitor follows window scale (%d, expected %d)",nHi.pad,expHi);

  printf("\n%d checks, %d failures\n",checks,failures);
  fflush(stdout);
  // Do not wait for the shells: return from main and let process teardown close
  // the ConPTY job handles.
  return failures ? 1 : 0;
  }
