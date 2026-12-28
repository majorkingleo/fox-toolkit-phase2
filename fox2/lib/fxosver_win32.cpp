/********************************************************************************
*                                                                               *
*                O p e r a t i n g   S y s t e m   V e r s i o n                *
*                                                                               *
*********************************************************************************
* Copyright (C) 2022,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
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

#if defined(WIN32)


/*
  Notes:
  - Platform implementation of fxosversion().
*/

#define TOPIC_DETAIL    1002

using namespace FX;

/*******************************************************************************/

namespace FX {

extern FXAPI FXint __snprintf(FXchar* string,FXint length,const FXchar* format,...);


// RtlGetVersion grabs the version information use it because
// GetVersionEx is now deprecated.
typedef LONG (WINAPI *PFN_RTLGETVERSION)(OSVERSIONINFOEXW*);

// Declare the stub function
static LONG WINAPI RtlGetVersionStub(OSVERSIONINFOEXW* osv);

// Pointer to RtlGetVersion, initially pointing to the stub function
static PFN_RTLGETVERSION fxRtlGetVersion=RtlGetVersionStub;

// Low-level routine to grab OS version
static LONG WINAPI RtlGetVersionStub(OSVERSIONINFOEXW* osv){
  if(fxRtlGetVersion==RtlGetVersionStub){
    HMODULE ntdllDll=GetModuleHandleA("ntdll.dll");
    FXASSERT(ntdllDll);
    fxRtlGetVersion=(PFN_RTLGETVERSION)GetProcAddress(ntdllDll,"RtlGetVersion");
    FXASSERT(fxRtlGetVersion);
    }
  return fxRtlGetVersion(osv);
  }


// Get operating system version string
FXival fxosversion(FXchar version[],FXival len){
  if(0<len){
    OSVERSIONINFOEXW osv;
    osv.dwOSVersionInfoSize=sizeof(osv);
    if(fxRtlGetVersion(&osv)==0){
      FXTRACE(TOPIC_DETAIL,"fxosversion: dwMajorVersion=%d\n",osv.dwMajorVersion);
      FXTRACE(TOPIC_DETAIL,"fxosversion: dwMinorVersion=%d\n",osv.dwMinorVersion);
      FXTRACE(TOPIC_DETAIL,"fxosversion: dwBuildNumber=%d\n",osv.dwBuildNumber);
      FXTRACE(TOPIC_DETAIL,"fxosversion: dwPlatformId=%d\n",osv.dwPlatformId);
      FXTRACE(TOPIC_DETAIL,"fxosversion: wServicePackMajor=%d\n",osv.wServicePackMajor);
      FXTRACE(TOPIC_DETAIL,"fxosversion: wServicePackMinor=%d\n",osv.wServicePackMinor);
      FXTRACE(TOPIC_DETAIL,"fxosversion: wSuiteMask=%d\n",osv.wSuiteMask);
      FXTRACE(TOPIC_DETAIL,"fxosversion: wProductType=%d\n",osv.wProductType);
      return __snprintf(version,len,"%d.%d.%d.%d",osv.dwMajorVersion,osv.dwMinorVersion,osv.dwBuildNumber,osv.dwPlatformId);
      }
    version[0]='\0';
    }
  return 0;
  }


#if 0

FXival fxosversion(FXchar version[],FXival len){
  if(0<len){
    std::vector<TCHAR> filename(260);
    DWORD n=GetSystemDirectoryW(filename.data(),(DWORD)filename.size());
    if(0<n){
      DWORD handle;
      wcscpy(filename+n,L"\\kernel32.dll");
      if(GetFileVersionInfoSizeW(filename,&handle)){
        VS_FIXEDFILEINFO ffi;
        if(GetFileVersionInfoW(filename,handle,size,data)){



VERSIONHELPERAPI IsWindowsVersionOrGreater(WORD wMajorVersion, WORD wMinorVersion, WORD wServicePackMajor){
  OSVERSIONINFOEXW osvi;
  DWORDLONG dwlConditionMask = VerSetConditionMask(VerSetConditionMask(VerSetConditionMask(0,VER_MAJORVERSION,VER_GREATER_EQUAL),VER_MINORVERSION,VER_GREATER_EQUAL),VER_SERVICEPACKMAJOR,VER_GREATER_EQUAL);
  osvi.dwOSVersionInfoSize=sizeof(osvi);
  osvi.dwMajorVersion=wMajorVersion;
  osvi.dwMinorVersion=wMinorVersion;
  osvi.wServicePackMajor=wServicePackMajor;
  return VerifyVersionInfoW(&osvi,VER_MAJORVERSION|VER_MINORVERSION|VER_SERVICEPACKMAJOR,dwlConditionMask)!=FALSE;
  }





bool GetOSVersionString(WCHAR* version,size_t maxlen){
  std::vector<WCHAR> path(260);
  for(;;){
    UINT n=GetSystemDirectoryW(path.data(),(DWORD)path.size());
    if(n==0) return false;
    if(n<path.size()){
      path.resize(n+1);
      path[n]=0;
      break;
      }
    path.resize(n+1);
    }
  static const WCHAR suffix[]=L"\\kernel32.dll";
  path.insert(path.end()-1,suffix,suffix+ARRAYNUMBER(suffix)-1);

  //
  // Based on example code from this article
  // http://support.microsoft.com/kb/167597
  //

  DWORD handle;
#if (_WIN32_WINNT >= _WIN32_WINNT_VISTA)
  DWORD len=GetFileVersionInfoSizeExW(FILE_VER_GET_NEUTRAL,path.data(),&handle);
#else
  DWORD len=GetFileVersionInfoSizeW(path.data(),&handle);
#endif
  if(!len) return false;

  std::unique_ptr<uint8_t> buff( new (std::nothrow) uint8_t[ len ] );

  if(!buff) return false;

#if (_WIN32_WINNT >= _WIN32_WINNT_VISTA)
  if(!GetFileVersionInfoExW(FILE_VER_GET_NEUTRAL,path.data(),0,len,buff.get() ) ) return false;
#else
  if(!GetFileVersionInfoW( path.data(), 0, len, buff.get() ) ) return false;
#endif

  VS_FIXEDFILEINFO *vInfo=nullptr;
  UINT infoSize;

  if(!VerQueryValueW(buff.get(),L"\\",reinterpret_cast<LPVOID*>(&vInfo),&infoSize)) return false;

  if(!infoSize) return false;

  swprintf_s( version, maxlen, L"%u.%u.%u.%u",HIWORD( vInfo->dwFileVersionMS ),LOWORD(vInfo->dwFileVersionMS),HIWORD(vInfo->dwFileVersionLS),LOWORD(vInfo->dwFileVersionLS) );

  return true;
  }

#endif


}

#endif
