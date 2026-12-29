/********************************************************************************
*                                                                               *
*                    R a i l   S h e l l s   ( W i n 3 2 )                      *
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

#if defined(WIN32)

#include <windows.h>
#include <string.h>

namespace FX {

static FXbool shellFileExists(const FXString& path){
  if(path.empty()) return false;
  DWORD attr=GetFileAttributesA(path.text());
  return attr!=INVALID_FILE_ATTRIBUTES && !(attr&FILE_ATTRIBUTE_DIRECTORY);
  }


static FXbool directoryHasFiles(const FXString& path){
  WIN32_FIND_DATAA data;
  HANDLE find;
  FXbool found=false;
  if(path.empty()) return false;
  find=FindFirstFileA((path+"\\*").text(),&data);
  if(find==INVALID_HANDLE_VALUE) return false;
  do{
    if(strcmp(data.cFileName,".")!=0 && strcmp(data.cFileName,"..")!=0 && !(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){
      found=true;
      break;
      }
    }
  while(FindNextFileA(find,&data));
  FindClose(find);
  return found;
  }


static FXString shellQuote(const FXString& path){
  if(path.find(' ')<0 && path.find('\t')<0) return path;
  return "\""+path+"\"";
  }


struct ShellCandidate {
  FXString label;
  FXString command;
  FXString key;
  };


static void addShellCommand(std::vector<ShellCandidate>& out,const FXString& label,const FXString& exe,const FXString& args){
  if(!shellFileExists(exe)) return;
  FXString key=exe+"\n"+args;
  key.lower();
  for(size_t i=0; i<out.size(); i++){
    if(out[i].key==key) return;
    }
  ShellCandidate c;
  c.label=label;
  c.command=args.empty() ? shellQuote(exe) : shellQuote(exe)+" "+args;
  c.key=key;
  out.push_back(c);
  }


static void addShellCandidate(std::vector<ShellCandidate>& out,const FXString& label,const FXString& exe){
  addShellCommand(out,label,exe,"--login -i");
  }


static void addWslCandidate(std::vector<ShellCandidate>& out,const FXString& label,const FXString& command){
  FXString key="wsl:"+command;
  key.lower();
  for(size_t i=0; i<out.size(); i++){
    if(out[i].key==key) return;
    }
  ShellCandidate c;
  c.label=label;
  c.command=command;
  c.key=key;
  out.push_back(c);
  }


// Read a REG_SZ or REG_EXPAND_SZ value; empty when missing
static FXString readRegString(HKEY root,const FXchar* subkey,const FXchar* name,REGSAM view){
  HKEY key=nullptr;
  if(RegOpenKeyExA(root,subkey,0,KEY_READ|view,&key)!=ERROR_SUCCESS) return FXString::null;
  FXchar buffer[1024];
  DWORD size=sizeof(buffer);
  DWORD type=0;
  FXString result;
  if(RegQueryValueExA(key,(name && *name) ? name : nullptr,nullptr,&type,(LPBYTE)buffer,&size)==ERROR_SUCCESS && (type==REG_SZ || type==REG_EXPAND_SZ)){
    buffer[sizeof(buffer)-1]=0;
    if(type==REG_EXPAND_SZ){
      FXchar expanded[2048];
      if(ExpandEnvironmentStringsA(buffer,expanded,sizeof(expanded))>0) result=expanded;
      else result=buffer;
      }
    else{
      result=buffer;
      }
    }
  RegCloseKey(key);
  return result;
  }


// Enumerate the values of a registry key; each value holds an installation path
static void readRegInstallPaths(HKEY root,const FXchar* subkey,REGSAM view,std::vector<FXString>& paths){
  HKEY key=nullptr;
  if(RegOpenKeyExA(root,subkey,0,KEY_READ|view,&key)!=ERROR_SUCCESS) return;
  for(DWORD index=0; ; index++){
    FXchar name[512];
    DWORD namesize=sizeof(name);
    FXchar data[1024];
    DWORD datasize=sizeof(data);
    DWORD type=0;
    LSTATUS status=RegEnumValueA(key,index,name,&namesize,nullptr,&type,(LPBYTE)data,&datasize);
    if(status==ERROR_NO_MORE_ITEMS) break;
    if(status!=ERROR_SUCCESS) continue;
    FXString path;
    if(type==REG_SZ && datasize>0){
      data[sizeof(data)-1]=0;
      path=data;
      }
    else{
      path=name;
      }
    if(path.left(4)=="\\??\\") path=path.mid(4,path.length()-4);
    while(!path.empty() && (path[path.length()-1]=='\\' || path[path.length()-1]=='/')) path.trunc(path.length()-1);
    if(!path.empty()) paths.push_back(path);
    }
  RegCloseKey(key);
  }


static FXString windowsDirectory(){
  std::vector<FXchar> buffer(260);
  for(;;){
    UINT len=GetWindowsDirectoryA(buffer.data(),(UINT)buffer.size());
    if(len==0) return FXString();
    if(len<buffer.size()) return FXString(buffer.data(),len);
    buffer.resize(len+1);
    }
  }


// Enumerate the installed WSL distributions
static void scanWsl(std::vector<ShellCandidate>& shells){
  FXString windir=windowsDirectory();
  if(windir.empty()) return;
  FXString wsl=windir+"\\System32\\wsl.exe";
  if(!shellFileExists(wsl)) return;
  HKEY key=nullptr;
  if(RegOpenKeyExA(HKEY_CURRENT_USER,"Software\\Microsoft\\Windows\\CurrentVersion\\Lxss",0,KEY_READ,&key)==ERROR_SUCCESS){
    for(DWORD index=0; ; index++){
      FXchar subname[512];
      DWORD subnamesize=sizeof(subname);
      LSTATUS status=RegEnumKeyExA(key,index,subname,&subnamesize,nullptr,nullptr,nullptr,nullptr);
      if(status==ERROR_NO_MORE_ITEMS) break;
      if(status!=ERROR_SUCCESS) continue;
      FXString subkey=FXString("Software\\Microsoft\\Windows\\CurrentVersion\\Lxss\\")+subname;
      FXString distro=readRegString(HKEY_CURRENT_USER,subkey.text(),"DistributionName",0);
      if(distro.empty()) continue;
      // wsl.exe takes the distribution name unquoted; quotes are kept as
      // part of the name and fail with WSL_E_DISTRO_NOT_FOUND
      FXString command="wsl.exe -d "+distro;
      addWslCandidate(shells,"WSL "+distro,command);
      }
    RegCloseKey(key);
    }
  }


static void scanCygwin(std::vector<ShellCandidate>& shells){
  std::vector<FXString> paths;
  readRegInstallPaths(HKEY_LOCAL_MACHINE,"SOFTWARE\\Cygwin\\Installations",KEY_WOW64_64KEY,paths);
  readRegInstallPaths(HKEY_LOCAL_MACHINE,"SOFTWARE\\Cygwin\\Installations",KEY_WOW64_32KEY,paths);
  readRegInstallPaths(HKEY_CURRENT_USER,"Software\\Cygwin\\Installations",KEY_WOW64_64KEY,paths);
  readRegInstallPaths(HKEY_CURRENT_USER,"Software\\Cygwin\\Installations",KEY_WOW64_32KEY,paths);
  paths.push_back("C:\\cygwin64");
  paths.push_back("C:\\cygwin");
  for(size_t i=0; i<paths.size(); i++) addShellCandidate(shells,"CYGWIN",paths[i]+"\\bin\\bash.exe");
  }


static void scanMsys2Root(std::vector<ShellCandidate>& shells,const FXString& root){
  struct MsysVariant {
    const FXchar *label;
    const FXchar *dir;
    const FXchar *flag;
    };
  static const MsysVariant variants[]={
    {"MSYS2",          "",          "msys"},
    {"MSYS2 MINGW64",  "\\mingw64",  "mingw64"},
    {"MSYS2 MINGW32",  "\\mingw32",  "mingw32"},
    {"MSYS2 UCRT64",   "\\ucrt64",   "ucrt64"},
    {"MSYS2 CLANG64",  "\\clang64",  "clang64"},
    {"MSYS2 CLANGARM64","\\clangarm64","clangarm64"}
    };
  FXString base=root;
  FXString bash;
  FXString launcher;
  while(!base.empty() && (base[base.length()-1]=='\\' || base[base.length()-1]=='/')) base.trunc(base.length()-1);
  if(base.empty()) return;
  bash=base+"\\usr\\bin\\bash.exe";
  if(!shellFileExists(bash)) return;
  launcher=base+"\\msys2_shell.cmd";
  if(!shellFileExists(launcher)) launcher=base+"\\msys2_shell.bat";
  if(!shellFileExists(launcher)){
    addShellCandidate(shells,variants[0].label,bash);
    return;
    }
  for(FXuint i=0; i<ARRAYNUMBER(variants); i++){
    if(variants[i].dir[0]){
      if(!directoryHasFiles(base+variants[i].dir+"\\bin")) continue;
      }
    addShellCommand(shells,variants[i].label,launcher,FXString("-defterm -here -no-start -")+variants[i].flag);
    }
  }


static void scanMsys2(std::vector<ShellCandidate>& shells){
  std::vector<FXString> roots;
  const FXchar* rootenv=getenv("MSYS2_ROOT");
  if(rootenv && *rootenv) roots.push_back(rootenv);
  FXchar drives[512];
  if(GetLogicalDriveStringsA(sizeof(drives)-1,drives)>0){
    const FXchar* drive=drives;
    while(*drive){
      if(GetDriveTypeA(drive)==DRIVE_FIXED){
        roots.push_back(FXString(drive)+"msys64");
        roots.push_back(FXString(drive)+"msys32");
        roots.push_back(FXString(drive)+"msys2");
        }
      drive+=strlen(drive)+1;
      }
    }
  for(size_t i=0; i<roots.size(); i++) scanMsys2Root(shells,roots[i]);
  }


static void scanGit(std::vector<ShellCandidate>& shells){
  std::vector<FXString> paths;
  FXString install=readRegString(HKEY_LOCAL_MACHINE,"SOFTWARE\\GitForWindows","InstallPath",KEY_WOW64_64KEY);
  if(!install.empty()) paths.push_back(install);
  install=readRegString(HKEY_LOCAL_MACHINE,"SOFTWARE\\GitForWindows","InstallPath",KEY_WOW64_32KEY);
  if(!install.empty()) paths.push_back(install);
  install=readRegString(HKEY_CURRENT_USER,"SOFTWARE\\GitForWindows","InstallPath",0);
  if(!install.empty()) paths.push_back(install);
  const FXchar* programfiles=getenv("ProgramFiles");
  if(programfiles && *programfiles) paths.push_back(FXString(programfiles)+"\\Git");
  const FXchar* programfiles86=getenv("ProgramFiles(x86)");
  if(programfiles86 && *programfiles86) paths.push_back(FXString(programfiles86)+"\\Git");
  const FXchar* localappdata=getenv("LOCALAPPDATA");
  if(localappdata && *localappdata) paths.push_back(FXString(localappdata)+"\\Programs\\Git");
  for(size_t i=0; i<paths.size(); i++){
    FXString root=paths[i];
    while(!root.empty() && root[root.length()-1]=='\\') root.trunc(root.length()-1);
    if(root.empty()) continue;
    FXString bash=root+"\\bin\\bash.exe";
    if(!shellFileExists(bash)) bash=root+"\\usr\\bin\\bash.exe";
    addShellCandidate(shells,"GIT BASH",bash);
    }
  }


static void addPowerShellPath(std::vector<ShellCandidate>& shells,const FXString& exe){
  FXString lower=exe;
  if(exe.empty()) return;
  lower.lower();
  const FXchar* label=(lower.find("pwsh.exe")>=0) ? "POWERSHELL 7" : "POWERSHELL";
  addShellCommand(shells,label,exe,"-NoLogo");
  }


static void scanPowerShellRegistry(std::vector<ShellCandidate>& shells){
  static const FXchar* appnames[]={"pwsh.exe","powershell.exe"};
  static const HKEY roots[]={HKEY_LOCAL_MACHINE,HKEY_CURRENT_USER};
  // App Paths covers MSI and Store installs, including a PowerShell 7 in a
  // versioned or redirected installation directory
  for(FXuint r=0; r<ARRAYNUMBER(roots); r++){
    for(FXuint i=0; i<ARRAYNUMBER(appnames); i++){
      FXString subkey=FXString("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\")+appnames[i];
      addPowerShellPath(shells,readRegString(roots[r],subkey.text(),"",0));
      }
    }
  // PowerShellCore MSI installs keep one subkey per installed version
  for(FXuint r=0; r<ARRAYNUMBER(roots); r++){
    HKEY key=nullptr;
    const FXchar* subkey="SOFTWARE\\Microsoft\\PowerShellCore\\InstalledVersions";
    if(RegOpenKeyExA(roots[r],subkey,0,KEY_READ,&key)!=ERROR_SUCCESS) continue;
    for(DWORD index=0; ; index++){
      FXchar name[512];
      DWORD namesize=sizeof(name);
      if(RegEnumKeyExA(key,index,name,&namesize,nullptr,nullptr,nullptr,nullptr)!=ERROR_SUCCESS) break;
      FXString full=FXString(subkey)+"\\"+name;
      FXString dir=readRegString(roots[r],full.text(),"InstallDir",0);
      while(!dir.empty() && (dir[dir.length()-1]=='\\' || dir[dir.length()-1]=='/')) dir.trunc(dir.length()-1);
      if(!dir.empty()) addPowerShellPath(shells,dir+"\\pwsh.exe");
      }
    RegCloseKey(key);
    }
  // Windows PowerShell records its own executable in its ShellIds key
  addPowerShellPath(shells,readRegString(HKEY_LOCAL_MACHINE,"SOFTWARE\\Microsoft\\PowerShell\\1\\ShellIds\\Microsoft.PowerShell","Path",0));
  }


static void scanPowerShell(std::vector<ShellCandidate>& shells){
  FXString windir=windowsDirectory();
  if(!windir.empty()){
    addShellCommand(shells,"POWERSHELL",windir+"\\System32\\WindowsPowerShell\\v1.0\\powershell.exe","-NoLogo");
    }
  const FXchar* programfiles=getenv("ProgramFiles");
  if(programfiles && *programfiles){
    addShellCommand(shells,"POWERSHELL 7",FXString(programfiles)+"\\PowerShell\\7\\pwsh.exe","-NoLogo");
    }
  scanPowerShellRegistry(shells);
  }


void scanRailShells(std::vector<LcarsRailEntry>& entries){
  std::vector<ShellCandidate> shells;
  scanCygwin(shells);
  scanWsl(shells);
  scanMsys2(shells);
  scanGit(shells);
  scanPowerShell(shells);
  for(size_t i=0; i<shells.size(); i++){
    LcarsRailEntry entry;
    entry.type=LCARS_RAIL_COMMAND;
    entry.label=shells[i].label;
    entry.command=shells[i].command;
    entries.push_back(entry);
    }
  }

}

#endif
