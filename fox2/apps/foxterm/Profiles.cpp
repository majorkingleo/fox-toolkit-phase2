/********************************************************************************
*                                                                               *
*                         T e r m i n a l   P r o f i l e s                     *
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
#include "Profiles.h"

using namespace FX;

/*******************************************************************************/

Profiles::Profiles():active("default"){
  TerminalProfile def;
  def.id="default";
  def.name="Default";
  def.shell=defaultShell();
  def.term="xterm-256color";
  def.encoding="UTF-8";
  def.fontFace=FXString::null;
  def.kind=TERMINAL_XTERM;
  def.scrollback=10000;
  def.cursor=0;
  def.confirmClose=true;
  def.closeOnExit=true;
  def.logSessions=true;
  entries.push_back(def);
  }


// Return platform default shell
FXString Profiles::defaultShell(){
  FXString comspec=FXSystem::getEnvironment("COMSPEC");
  FXString shell=FXSystem::getEnvironment("SHELL");
  if(!comspec.empty()) return comspec;
  if(!shell.empty()) return shell;
  return FXString("/bin/sh");
  }


// Load known profile fields
void Profiles::load(FXRegistry& reg){
  FXString id;
  FXString key;
  // Discover profiles stored in [PROFILE.<id>] sections; the built-in default
  // always exists even when the registry has no profile section yet.
  for(FXival i=0; i<reg.no(); i++){
    if(reg.empty(i)) continue;
    FXString section=reg.key(i);
    if(section.length()<=8 || section.left(8)!="PROFILE.") continue;
    id=section.mid(8,section.length()-8);
    if(id.empty() || find(id)>=0 || entries.size()>=64) continue;
    TerminalProfile profile=entries[0];
    profile.id=id;
    profile.name=id;
    entries.push_back(profile);
    }
  for(FXint i=0; i<(FXint)entries.size(); i++){
    id=entries[i].id;
    key="PROFILE."+id;
    entries[i].name=reg.readStringEntry(key,"name",entries[i].name.text());
    entries[i].shell=reg.readStringEntry(key,"shell",entries[i].shell.text());
    entries[i].arguments=reg.readStringEntry(key,"args",entries[i].arguments.text());
    entries[i].directory=reg.readStringEntry(key,"dir",entries[i].directory.text());
    entries[i].term=reg.readStringEntry(key,"term",entries[i].term.text());
    entries[i].encoding=reg.readStringEntry(key,"encoding",entries[i].encoding.text());
    if(FXTerminal::findEncoding(entries[i].encoding)<0) entries[i].encoding="UTF-8";
    entries[i].fontFace=reg.readStringEntry(key,"font",entries[i].fontFace.text());
    entries[i].kind=reg.readIntEntry(key,"kind",entries[i].kind)==TERMINAL_VT100 ? TERMINAL_VT100 : TERMINAL_XTERM;
    if(entries[i].kind==TERMINAL_VT100 && entries[i].term.find("vt100")<0) entries[i].term="vt100";
    if(entries[i].kind==TERMINAL_XTERM && entries[i].term.empty()) entries[i].term="xterm-256color";
    entries[i].scrollback=FXCLAMP(0,reg.readIntEntry(key,"scrollback",entries[i].scrollback),100000);
    entries[i].cursor=FXCLAMP(0,reg.readIntEntry(key,"cursor",entries[i].cursor),6);
    entries[i].confirmClose=reg.readBoolEntry(key,"confirm",entries[i].confirmClose);
    entries[i].closeOnExit=reg.readBoolEntry(key,"closeonexit",entries[i].closeOnExit);
    entries[i].logSessions=reg.readBoolEntry(key,"log",entries[i].logSessions);
    }
  active=reg.readStringEntry("SETTINGS","activeProfile","default");
  if(find(active)<0) active="default";
  }


// Save all profile fields
void Profiles::save(FXRegistry& reg) const {
  FXString key;
  std::vector<FXString> stale;
  for(FXival i=0; i<reg.no(); i++){
    if(reg.empty(i)) continue;
    FXString section=reg.key(i);
    if(section.length()>8 && section.left(8)=="PROFILE."){
      FXString id=section.mid(8,section.length()-8);
      if(find(id)<0) stale.push_back(section);
      }
    }
  for(size_t i=0; i<stale.size(); i++) reg.deleteSection(stale[i]);
  for(FXint i=0; i<(FXint)entries.size(); i++){
    key="PROFILE."+entries[i].id;
    reg.writeStringEntry(key,"name",entries[i].name.text());
    reg.writeStringEntry(key,"shell",entries[i].shell.text());
    reg.writeStringEntry(key,"args",entries[i].arguments.text());
    reg.writeStringEntry(key,"dir",entries[i].directory.text());
    reg.writeStringEntry(key,"term",entries[i].term.text());
    reg.writeStringEntry(key,"encoding",entries[i].encoding.text());
    reg.writeStringEntry(key,"font",entries[i].fontFace.text());
    reg.writeIntEntry(key,"kind",entries[i].kind);
    reg.writeIntEntry(key,"scrollback",entries[i].scrollback);
    reg.writeIntEntry(key,"cursor",entries[i].cursor);
    reg.writeBoolEntry(key,"confirm",entries[i].confirmClose);
    reg.writeBoolEntry(key,"closeonexit",entries[i].closeOnExit);
    reg.writeBoolEntry(key,"log",entries[i].logSessions);
    }
  reg.writeStringEntry("SETTINGS","activeProfile",active.text());
  }


// Find a profile
FXint Profiles::find(const FXString& id) const {
  for(FXint i=0; i<(FXint)entries.size(); i++) if(entries[i].id==id) return i;
  return -1;
  }


// Set active profile
void Profiles::setActive(const FXString& id){
  if(find(id)>=0) active=id;
  }


// Add one profile, replacing any existing profile with the same id
FXint Profiles::add(const TerminalProfile& profile){
  FXint index=find(profile.id);
  if(index>=0){
    entries[index]=profile;
    return index;
    }
  entries.push_back(profile);
  return (FXint)entries.size()-1;
  }


// Remove one profile; the built-in default profile is kept
FXbool Profiles::remove(const FXString& id){
  FXint index=find(id);
  if(index<=0) return false;
  entries.erase(entries.begin()+index);
  if(active==id) active="default";
  return true;
  }


// Build launch
FXTerminalLaunch Profiles::launch(const TerminalProfile& profile) const {
  FXTerminalLaunch launch;
  launch.shell=profile.shell;
  launch.arguments=profile.arguments;
  launch.directory=profile.directory;
  if(launch.directory.empty()){
    FXString current=FXSystem::getCurrentDirectory();
    if(!current.empty() && FXStat::isDirectory(current)) launch.directory=current;
    else launch.directory=FXSystem::getHomeDirectory();
    }
  launch.term=profile.term;
  launch.kind=profile.kind;
  launch.columns=80;
  launch.rows=24;
  return launch;
  }

/*******************************************************************************/
