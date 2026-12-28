/********************************************************************************
*                                                                               *
*                S y s t e m   F u n c t i o n s   ( W i n 3 2 )                *
*                                                                               *
*********************************************************************************
* Copyright (C) 2005,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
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
#include "xincs.h"
#include "fxver.h"
#include "fxdefs.h"
#include "fxchar.h"
#include "fxmath.h"
#include "fxascii.h"
#include "FXArray.h"
#include "FXHash.h"
#include "FXStream.h"
#include "FXString.h"
#include "FXIO.h"
#include "FXFile.h"
#include "FXPath.h"
#include "FXProcess.h"
#include "FXSystem.h"
#include "FXStat.h"

#include "fxpriv.h"

#if defined(WIN32)

/*
  Notes:

  - Platform implementation of the FXSystem members which query the user, environment, directories and commands of the running system; the portable helpers stay in FXSystem.cpp.
*/

using namespace FX;

/*******************************************************************************/

namespace FX {

// Furnish our own version
extern FXAPI FXint __snprintf(FXchar* string,FXint length,const FXchar* format,...);

static FXString fxwin32GetEnv(const TCHAR* name){
  DWORD need=GetEnvironmentVariable(name,nullptr,0);
  if(need==0) return FXString::null;
  std::vector<TCHAR> buffer(need);
  DWORD len=GetEnvironmentVariable(name,buffer.data(),need);
  if(len==0 || len>=need) return FXString::null;
  return FXString(buffer.data(),len);
  }


// Get effective user id
FXuint FXSystem::user(){
  return 0;
  }


// Get effective group id
FXuint FXSystem::group(){
  return 0;
  }


// Return owner name from uid
FXString FXSystem::userName(FXuint uid){
  FXchar result[64];
  __snprintf(result,sizeof(result),"%u",uid);
  return FXString(result);
  }


// Return group name from gid
FXString FXSystem::groupName(FXuint gid){
  FXchar result[64];
  __snprintf(result,sizeof(result),"%u",gid);
  return FXString(result);
  }


// Get current user name
FXString FXSystem::currentUserName(){
  std::vector<TCHAR> buffer(256);
  DWORD size=(DWORD)buffer.size();
  while(!GetUserName(buffer.data(),&size)){
    if(GetLastError()!=ERROR_INSUFFICIENT_BUFFER) return FXString::null;
    buffer.resize(size);
    size=(DWORD)buffer.size();
    }
  return FXString(buffer.data());
  }


// Get current effective group name
FXString FXSystem::currentGroupName(){
  return FXString::null;
  }


// Return value of environment variable name
FXString FXSystem::getEnvironment(const FXString& name){
  if(!name.empty()){
#ifdef UNICODE
    std::vector<FXnchar> variable=fxwin32Wide(name.text());
    return fxwin32GetEnv(variable.data());
#else
    return fxwin32GetEnv(name.text());
#endif
    }
  return FXString::null;
  }


// Change value of environment variable name
FXbool FXSystem::setEnvironment(const FXString& name,const FXString& value){
  if(!name.empty()){
#if defined(UNICODE)
    std::vector<FXnchar> variable=fxwin32Wide(name.text());
    if(!value.empty()){
      std::vector<FXnchar> buffer=fxwin32Wide(value.text());
      return SetEnvironmentVariableW(variable.data(),buffer.data())!=0;
      }
    return SetEnvironmentVariableW(variable.data(),nullptr)!=0;
#else
    if(!value.empty()){
      return SetEnvironmentVariableA(name.text(),value.text())!=0;
      }
    return SetEnvironmentVariableA(name.text(),nullptr)!=0;
#endif
    }
  return false;
  }


// Change current directory
FXbool FXSystem::setCurrentDirectory(const FXString& path){
  if(!path.empty()){
#if defined(UNICODE)
    std::vector<FXnchar> unipath=fxwin32Wide(path.text());
    return SetCurrentDirectory(unipath.data())!=0;
#else
    return SetCurrentDirectory(path.text())!=0;
#endif
    }
  return false;
  }


// Get current working directory
FXString FXSystem::getCurrentDirectory(){
  std::vector<TCHAR> buffer(260);
  for(;;){
    DWORD len=GetCurrentDirectory((DWORD)buffer.size(),buffer.data());
    if(len==0) return FXString::null;
    if(len<buffer.size()) return FXString(buffer.data(),len);
    buffer.resize(len+1);
    }
  }


// Change current drive prefix "a:"
// This is the same method as used in VC++ CRT.
FXbool FXSystem::setCurrentDrive(const FXString& prefix){
  FXchar buffer[3];
  if(!prefix.empty() && Ascii::isLetter(prefix[0]) && prefix[1]==':'){
    buffer[0]=prefix[0];
    buffer[1]=':';
    buffer[2]='\0';
    return SetCurrentDirectoryA(buffer)!=0;
    }
  return false;
  }

// Get current drive prefix "a:", if any
// This is the same method as used in VC++ CRT.
FXString FXSystem::getCurrentDrive(){
  FXString dir=getCurrentDirectory();
  if(2<=dir.length() && Ascii::isLetter((FXuchar)dir[0]) && dir[1]==':'){
    return dir.left(2);
    }
  return FXString::null;
  }


// Return known executable file extensions (Windows)
// Default list is:
//
//   .COM;.EXE;.BAT;.CMD;.VBS;.VBE;.JS;.JSE;.WSF;.WSH;.MSC
//
FXString FXSystem::getExecExtensions(){
  return FXSystem::getEnvironment("PATHEXT");
  }


// Get name of calling executable
FXString FXSystem::getExecFilename(){
  std::vector<TCHAR> buffer(260);
  for(;;){
    DWORD len=GetModuleFileName(nullptr,buffer.data(),(DWORD)buffer.size());
    if(len==0) return FXString::null;
    if(len<buffer.size()-1) return FXString(buffer.data(),len);
    buffer.resize(buffer.size()*2);
    }
  }


// Return the home directory for the current user.
FXString FXSystem::getHomeDirectory(){
#ifdef UNICODE
  FXString profile=fxwin32GetEnv(L"USERPROFILE");
  if(!profile.empty()) return profile;

  // Otherwise, try %HOMEDRIVE%%HOMEPATH%; this should be good for WinNT, Win2K according to MSDN
  FXString drive=fxwin32GetEnv(L"HOMEDRIVE");
  FXString path=fxwin32GetEnv(L"HOMEPATH");
  if(!drive.empty() && !path.empty()) return drive+path;
  return FXString::null;
#else
  FXString profile=fxwin32GetEnv("USERPROFILE");
  if(!profile.empty()) return profile;

  // Otherwise, try %HOMEDRIVE%%HOMEPATH%; this should be good for WinNT, Win2K according to MSDN
  FXString drive=fxwin32GetEnv("HOMEDRIVE");
  FXString path=fxwin32GetEnv("HOMEPATH");
  if(!drive.empty() && !path.empty()) return drive+path;
  return FXString::null;
#endif
  }


// Return the per-user state directory (%LOCALAPPDATA%)
FXString FXSystem::getStateDirectory(){
#ifdef UNICODE
  FXString path=fxwin32GetEnv(L"LOCALAPPDATA");
#else
  FXString path=fxwin32GetEnv("LOCALAPPDATA");
#endif
  if(!path.empty()) return path;
  FXString home=getHomeDirectory();
  if(!home.empty()) return home+"\\AppData\\Local";
  return FXString::null;
  }


// Return temporary directory.
FXString FXSystem::getTempDirectory(){
  std::vector<TCHAR> buffer(260);
  for(;;){
    DWORD len=GetTempPath((DWORD)buffer.size(),buffer.data());
    if(len==0) return FXString::null;
    if(len<buffer.size()){
      if(1<len && ISPATHSEP(buffer[len-1]) && !ISPATHSEP(buffer[len-2])) len--;
      return FXString(buffer.data(),len);
      }
    buffer.resize(len+1);
    }
  }


// Return system directory
FXString FXSystem::getSystemDirectory(){
  std::vector<TCHAR> buffer(260);
  for(;;){
    DWORD len=GetSystemDirectory(buffer.data(),(DWORD)buffer.size());
    if(len==0) return FXString::null;
    if(len<buffer.size()) return FXString(buffer.data(),len);
    buffer.resize(len+1);
    }
  }

#ifdef UNICODE

static FXString getUserSID(const FXString& user){
  FXnchar usr[512],sid[512],dom[512];
  DWORD sidsize=ARRAYNUMBER(sid);
  DWORD domsize=ARRAYNUMBER(dom);
  SID_NAME_USE sidnameuse;
  utf2ncs(usr,user.text(),ARRAYNUMBER(usr));
  if(LookupAccountNameW(nullptr,usr,(SID*)sid,&sidsize,dom,&domsize,&sidnameuse)){
    FXnchar* str=nullptr;
    if(ConvertSidToStringSidW((SID*)sid,&str)){
      FXString result(str);
      LocalFree(str);
      return result;
      }
    }
  return FXString::null;
  }

#else

static FXString getUserSID(const FXString& user){
  FXchar sid[512],dom[512];
  DWORD sidsize=ARRAYNUMBER(sid);
  DWORD domsize=ARRAYNUMBER(dom);
  SID_NAME_USE sidnameuse;
  if(LookupAccountNameA(nullptr,user.text(),(SID*)sid,&sidsize,dom,&domsize,&sidnameuse)){
    FXchar* str=nullptr;
    if(ConvertSidToStringSidA((SID*)sid,&str)){
      FXString result(str);
      LocalFree(str);
      return result;
      }
    }
  return FXString::null;
  }

#endif

// Return the default directory for a given user
// On Windows, first obtain the SID string from the user account, via LookupAccountName().
// Next, we need to open registry key "HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\ProfileList\<SID>".
// Under this key, we'll find the ProfileImagePath, which is the user's home directory.
// On Linux, things are substantially easier.
FXString FXSystem::getUserDirectory(const FXString& user){
  if(!user.empty()){
    FXString sid=getUserSID(user);
    FXString profile("SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\ProfileList\\"+sid);
    HKEY     key;
    if(RegOpenKeyExA(HKEY_LOCAL_MACHINE,profile.text(),0,KEY_READ,&key)==ERROR_SUCCESS){
#ifdef UNICODE
      DWORD pathlen=0;
      if(RegQueryValueExW(key,L"ProfileImagePath",nullptr,nullptr,nullptr,&pathlen)==ERROR_SUCCESS && pathlen>0){
        std::vector<FXnchar> path(pathlen/sizeof(FXnchar)+1,0);
        if(RegQueryValueExW(key,L"ProfileImagePath",nullptr,nullptr,(LPBYTE)path.data(),&pathlen)==ERROR_SUCCESS){
          RegCloseKey(key);
          return FXString(path.data());
          }
        }
#else
      DWORD pathlen=0;
      if(RegQueryValueExA(key,"ProfileImagePath",nullptr,nullptr,nullptr,&pathlen)==ERROR_SUCCESS && pathlen>0){
        std::vector<FXchar> path(pathlen+1,0);
        if(RegQueryValueExA(key,"ProfileImagePath",nullptr,nullptr,(LPBYTE)path.data(),&pathlen)==ERROR_SUCCESS){
          RegCloseKey(key);
          return FXString(path.data());
          }
        }
#endif
      RegCloseKey(key);
      }
    }
  return FXString::null;
  }


// Kick off a command to the system
// Note, this version launches cmd.exe w/o creating a terminal window.
FXint FXSystem::system(const FXString& cmd){
  FXint res=-1;
  if(!cmd.empty()){
#if defined(UNICODE)
    FXnchar* cmd_arg;
    if(callocElms(cmd_arg,cmd.length()+4)){
      FXString cmdexe=fxwin32GetEnv(L"COMSPEC");
      if(cmdexe.empty()) cmdexe="cmd.exe";
      std::vector<FXnchar> cmd_exe=fxwin32Wide(cmdexe.text());
      PROCESS_INFORMATION pi;
      STARTUPINFO si;

      // Zero out process info and startup info
      clearElms(&pi,1);
      clearElms(&si,1);

      // Init startup info
      si.cb=sizeof(si);

      // Also suggested; not sure if this is better than CREATE_NO_WINDOW
      // for dwCreationFlags...
//      si.dwFlags=STARTF_USESHOWWINDOW;
//      si.wShowWindow=SW_HIDE;

      // Option for cmd.exe
      cmd_arg[0]='/';
      cmd_arg[1]='c';
      cmd_arg[2]=' ';

      // Copy command
      utf2ncs(&cmd_arg[3],cmd.text(),cmd.length());

      // Probably required
      _flushall();

      // Kick off command
      DWORD dwCreationFlags = !GetConsoleWindow() ? CREATE_NO_WINDOW : 0;
      if(CreateProcessW(cmd_exe.data(),cmd_arg,nullptr,nullptr,false,dwCreationFlags,nullptr,nullptr,&si,&pi)){
        WaitForSingleObject(pi.hProcess,INFINITE);
        GetExitCodeProcess(pi.hProcess,(DWORD*)&res);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        }

      // Free argument
      freeElms(cmd_arg);
      }
#else
    FXchar* cmd_arg;
    if(callocElms(cmd_arg,cmd.length()+4)){
      FXString cmdexe=fxwin32GetEnv("COMSPEC");
      if(cmdexe.empty()) cmdexe="cmd.exe";
      PROCESS_INFORMATION pi;
      STARTUPINFO si;

      // Zero out process info and startup info
      clearElms(&pi,1);
      clearElms(&si,1);

      // Init startup info
      si.cb=sizeof(si);

      // Also suggested:
//      si.dwFlags=STARTF_USESHOWWINDOW;
//      si.wShowWindow=SW_HIDE;

      // Option for cmd.exe
      cmd_arg[0]='/';
      cmd_arg[1]='c';
      cmd_arg[2]=' ';

      // Copy command
      copyElms(&cmd_arg[3],cmd.text(),cmd.length());

      // Probably required
     _flushall();

      // Kick off command
      DWORD dwCreationFlags = !GetConsoleWindow() ? CREATE_NO_WINDOW : 0;
      if(CreateProcessA(cmdexe.text(),cmd_arg,nullptr,nullptr,false,dwCreationFlags,nullptr,nullptr,&si,&pi)){
        WaitForSingleObject(pi.hProcess,INFINITE);
        GetExitCodeProcess(pi.hProcess,(DWORD*)&res);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        }

      // Free argument
      freeElms(cmd_arg);
      }
#endif
    }
  return res;
  }


// Determine if UTF8 locale in effect
FXbool FXSystem::localeIsUTF8(){
  return GetACP()==CP_UTF8;
  }


// Get DLL name for given base name
FXString FXSystem::dllName(const FXString& name){
  return name+".dll";
  }

}

#endif
