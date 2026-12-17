#ifndef CHARTTABITEM_H
#define CHARTTABITEM_H

#include "fx.h"
#include "FXDCWindow.h"

namespace FXCHARTDEMO {

using namespace FX;


class ChartTabItem : public FXTabItem {
  FXDECLARE(ChartTabItem)
protected:
  FXIcon* normalIcon;
  FXIcon* hoverIcon;
  FXIcon* pressedIcon;
  FXIcon* closeIcon;
  FXIcon* closeHoverIcon;
  FXIcon* closePressedIcon;
  FXSelector closeSelector;
  FXbool iconHot;
  FXbool iconPressed;
  FXbool closeHot;
  FXbool closePressed;
protected:
  ChartTabItem(){ }
  FXbool overDetachIcon(FXint x,FXint y) const;
  FXbool overCloseIcon(FXint x,FXint y) const;
  void updateDetachIcon();
  virtual void paintTab(FXDCWindow& dc,FXEvent* ev) override;
private:
  ChartTabItem(const ChartTabItem&);
  ChartTabItem& operator=(const ChartTabItem&);
public:
  long onEnter(FXObject*,FXSelector,void*);
  long onLeave(FXObject*,FXSelector,void*);
  long onUngrabbed(FXObject*,FXSelector,void*);
  long onMotion(FXObject*,FXSelector,void*);
  long onLeftBtnPress(FXObject*,FXSelector,void*);
  long onLeftBtnRelease(FXObject*,FXSelector,void*);
  virtual FXint getDefaultWidth() override;
  virtual FXint getMinWidth() override;
  ChartTabItem(FXTabBar* p,const FXString& text,FXIcon* normal,FXIcon* hover,FXIcon* pressed,FXIcon* close,FXIcon* closeHover,FXIcon* closeDown,FXObject* target,FXSelector selector,FXSelector closeSel);
    void setDetachIcons(FXIcon* normal,FXIcon* hover,FXIcon* pressed);
    void setCloseIcons(FXIcon* normal,FXIcon* hover,FXIcon* pressed);
  };

}

#endif
