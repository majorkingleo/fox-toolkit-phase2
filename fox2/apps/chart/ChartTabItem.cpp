#include "ChartTabItem.h"

namespace FXCHARTDEMO {

using namespace FX;


FXDEFMAP(ChartTabItem) ChartTabItemMap[]={
  FXMAPFUNC(SEL_ENTER,0,ChartTabItem::onEnter),
  FXMAPFUNC(SEL_LEAVE,0,ChartTabItem::onLeave),
  FXMAPFUNC(SEL_UNGRABBED,0,ChartTabItem::onUngrabbed),
  FXMAPFUNC(SEL_MOTION,0,ChartTabItem::onMotion),
  FXMAPFUNC(SEL_LEFTBUTTONPRESS,0,ChartTabItem::onLeftBtnPress),
  FXMAPFUNC(SEL_LEFTBUTTONRELEASE,0,ChartTabItem::onLeftBtnRelease),
  };

FXIMPLEMENT(ChartTabItem,FXTabItem,ChartTabItemMap,ARRAYNUMBER(ChartTabItemMap))


ChartTabItem::ChartTabItem(FXTabBar* p,const FXString& text,FXIcon* normal,FXIcon* hover,FXIcon* pressed,FXIcon* close,FXIcon* closeHover,FXIcon* closeDown,FXObject* tgt,FXSelector selector,FXSelector closeSel):FXTabItem(p,text,normal,(TAB_TOP_NORMAL&~ICON_BEFORE_TEXT)|ICON_AFTER_TEXT){
  normalIcon=normal;
  hoverIcon=hover;
  pressedIcon=pressed;
  closeIcon=close;
  closeHoverIcon=closeHover;
  closePressedIcon=closeDown;
  closeSelector=closeSel;
  iconHot=false;
  iconPressed=false;
  closeHot=false;
  closePressed=false;
  setTarget(tgt);
  setSelector(selector);
  setTipText("Detach chart into a new window; close chart");
  }


void ChartTabItem::setDetachIcons(FXIcon* normal,FXIcon* hover,FXIcon* pressed){
  normalIcon=normal;
  hoverIcon=hover;
  pressedIcon=pressed;
  updateDetachIcon();
  }


void ChartTabItem::setCloseIcons(FXIcon* normal,FXIcon* hover,FXIcon* pressed){
  closeIcon=normal;
  closeHoverIcon=hover;
  closePressedIcon=pressed;
  update();
  }


FXint ChartTabItem::getDefaultWidth(){
  return FXTabItem::getDefaultWidth()+scale(28);
  }


FXint ChartTabItem::getMinWidth(){
  return FXTabItem::getMinWidth()+scale(28);
  }


void ChartTabItem::paintTab(FXDCWindow& dc,FXEvent* ev){
  FXTabItem::paintTab(dc,ev);
  if(closeIcon){
    FXIcon* stateIcon=closePressed?closePressedIcon:(closeHot?closeHoverIcon:closeIcon);
    FXIcon* scaled=getScaledIcon(stateIcon);
    dc.drawIcon(scaled,width-scale(20),(height-scaled->getHeight())/2);
    }
  }


FXbool ChartTabItem::overDetachIcon(FXint x,FXint y) const {
  return x>=width-scale(44) && x<width-scale(22) && y>=0 && y<height;
  }


FXbool ChartTabItem::overCloseIcon(FXint x,FXint y) const {
  return x>=width-scale(22) && x<width && y>=0 && y<height;
  }


void ChartTabItem::updateDetachIcon(){
  FXIcon* nextIcon=iconPressed?pressedIcon:(iconHot?hoverIcon:normalIcon);
  // The icons have the same size: repaint only, no relayout of the tab bar
  if(icon!=nextIcon){
    icon=nextIcon;
    update();
    }
  }


long ChartTabItem::onEnter(FXObject* sender,FXSelector sel,void* ptr){
  FXTabItem::onEnter(sender,sel,ptr);
  FXEvent* event=(FXEvent*)ptr;
  FXbool wasCloseHot=closeHot;
  iconHot=overDetachIcon(event->win_x,event->win_y);
  closeHot=overCloseIcon(event->win_x,event->win_y);
  updateDetachIcon();
  if(wasCloseHot!=closeHot) update();
  return 1;
  }


long ChartTabItem::onLeave(FXObject* sender,FXSelector sel,void* ptr){
  FXTabItem::onLeave(sender,sel,ptr);
  FXbool wasCloseHot=closeHot;
  iconHot=false;
  closeHot=false;
  updateDetachIcon();
  if(wasCloseHot) update();
  return 1;
  }


long ChartTabItem::onUngrabbed(FXObject* sender,FXSelector sel,void* ptr){
  if(iconPressed || closePressed){
    iconPressed=false;
    closePressed=false;
    iconHot=false;
    closeHot=false;
    updateDetachIcon();
    update();
    return 1;
    }
  return FXTabItem::onUngrabbed(sender,sel,ptr);
  }


long ChartTabItem::onMotion(FXObject*,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  FXbool wasCloseHot=closeHot;
  iconHot=overDetachIcon(event->win_x,event->win_y);
  closeHot=overCloseIcon(event->win_x,event->win_y);
  updateDetachIcon();
  if(wasCloseHot!=closeHot) update();
  return iconHot || iconPressed || closeHot || closePressed;
  }


long ChartTabItem::onLeftBtnPress(FXObject* sender,FXSelector sel,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(isEnabled() && overCloseIcon(event->win_x,event->win_y)){
    grab();
    closeHot=true;
    closePressed=true;
    update();
    return 1;
    }
  if(isEnabled() && overDetachIcon(event->win_x,event->win_y)){
    grab();
    iconHot=true;
    iconPressed=true;
    updateDetachIcon();
    return 1;
    }
  return FXTabItem::onLeftBtnPress(sender,sel,ptr);
  }


long ChartTabItem::onLeftBtnRelease(FXObject* sender,FXSelector sel,void* ptr){
  if(closePressed){
    FXEvent* event=(FXEvent*)ptr;
    FXbool click=overCloseIcon(event->win_x,event->win_y);
    ungrab();
    closePressed=false;
    closeHot=click;
    update();
    if(click && target) target->tryHandle(this,FXSEL(SEL_COMMAND,closeSelector),nullptr);
    return 1;
    }
  if(iconPressed){
    FXEvent* event=(FXEvent*)ptr;
    FXbool click=overDetachIcon(event->win_x,event->win_y);
    ungrab();
    iconPressed=false;
    iconHot=click;
    updateDetachIcon();
    if(click && target) target->tryHandle(this,FXSEL(SEL_COMMAND,message),nullptr);
    return 1;
    }
  return FXTabItem::onLeftBtnRelease(sender,sel,ptr);
  }

}
