#include "fx.h"
#include "ChartInfoDialog.h"
#include "ChartDemoUtils.h"

namespace FXCHARTDEMO {


// Logical column widths: color, series, minimum, maximum, mean, samples
static const FXint columnWidths[6]={100,180,100,100,100,80};


FXIMPLEMENT(ChartInfoDialog,FXDialogBox,nullptr,0)


ChartInfoDialog::ChartInfoDialog(FXWindow* owner,const FXString& title):FXDialogBox(owner,title,DECOR_TITLE|DECOR_BORDER|DECOR_RESIZE|DECOR_CLOSE,0,0,720,320,12,12,12,12,8,6),rangeLabel(nullptr),list(nullptr),layoutScale(1.0),swatchWidth(0),swatchHeight(0){
  FXHorizontalFrame* buttons=new FXHorizontalFrame(this,LAYOUT_SIDE_BOTTOM|FRAME_NONE|LAYOUT_FILL_X|PACK_UNIFORM_WIDTH,0,0,0,0,8,8,4,4,6,0);
  new FXButton(buttons,"&Close",nullptr,this,FXDialogBox::ID_CANCEL,BUTTON_DEFAULT|BUTTON_INITIAL|FRAME_RAISED|FRAME_THICK|LAYOUT_RIGHT|LAYOUT_CENTER_Y,0,0,0,0,8,8,4,4);
  new FXHorizontalSeparator(this,LAYOUT_SIDE_BOTTOM|LAYOUT_FILL_X|SEPARATOR_GROOVE);
  FXVerticalFrame* body=new FXVerticalFrame(this,LAYOUT_SIDE_TOP|LAYOUT_FILL_X|LAYOUT_FILL_Y,0,0,0,0,2,2,2,2,6,6);
  rangeLabel=new FXLabel(body,FXString::null,nullptr,JUSTIFY_LEFT|LAYOUT_FILL_X);
  FXHorizontalFrame* listFrame=new FXHorizontalFrame(body,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X|LAYOUT_FILL_Y,0,0,0,0,0,0,0,0);
  list=new FXIconList(listFrame,nullptr,0,ICONLIST_SINGLESELECT|LAYOUT_FILL_X|LAYOUT_FILL_Y);
  list->appendHeader("Color",nullptr,columnWidths[0]);
  list->appendHeader("Series",nullptr,columnWidths[1]);
  list->appendHeader("Minimum",nullptr,columnWidths[2]);
  list->appendHeader("Maximum",nullptr,columnWidths[3]);
  list->appendHeader("Mean",nullptr,columnWidths[4]);
  list->appendHeader("Samples",nullptr,columnWidths[5]);
  applyLayoutScale(getDisplayScale());
  setWidth((FXint)(getWidth()*layoutScale+0.5));
  setHeight((FXint)(getHeight()*layoutScale+0.5));
  }


// Scale pads, spacing and the column widths by factor
void ChartInfoDialog::applyLayoutScale(FXdouble factor){
  if(factor<=0.0) return;
  scaleChartLayout(this,factor);
  layoutScale*=factor;
  applyColumnWidths();
  recalc();
  layout();
  }


void ChartInfoDialog::applyColumnWidths(){
  for(FXint i=0; i<6; i++) list->setHeaderSize(i,(FXint)(columnWidths[i]*layoutScale+0.5));
  }


ChartInfoDialog::~ChartInfoDialog(){
  clearSwatches();
  }


// Create a small filled rectangle icon showing a series color
FXIcon* ChartInfoDialog::makeSwatch(FXColor color){
  FXIcon* icon=new FXIcon(getApp(),nullptr,0,IMAGE_OWNED|IMAGE_KEEP,swatchWidth,swatchHeight);
  FXColor* pixels=icon->getData();
  FXColor border=FXRGB(96,96,96);
  for(FXint y=0; y<swatchHeight; y++){
    for(FXint x=0; x<swatchWidth; x++){
      FXbool edge=(x==0 || y==0 || x==swatchWidth-1 || y==swatchHeight-1);
      pixels[y*swatchWidth+x]=edge?border:(color|0xff000000);
      }
    }
  icon->create();
  return icon;
  }


void ChartInfoDialog::clearSwatches(){
  for(FXuval i=0; i<swatches.size(); i++) delete swatches[i];
  swatches.clear();
  swatchColors.clear();
  }


// Follow the monitor DPI of the dialog
void ChartInfoDialog::applyTheme(FXTheme* theme){
  FXDialogBox::applyTheme(theme);
  FXdouble currentScale=getDisplayScale();
  if(currentScale>0.0 && layoutScale>0.0 && currentScale!=layoutScale) applyLayoutScale(currentScale/layoutScale);
  }


static FXString formatValue(FXdouble value){
  return FXString::value("%.8g",value);
  }


// Replace the shown statistics; existing rows are updated in place to keep the scroll position
void ChartInfoDialog::setStats(const FXString& range,const std::vector<ChartSeriesStats>& stats){
  FXbool inplace=list->getNumItems()==(FXint)stats.size();
  FXint width=(FXint)(18*layoutScale+0.5);
  FXint height=(FXint)(10*layoutScale+0.5);
  if(width!=swatchWidth || height!=swatchHeight){
    inplace=false;
    swatchWidth=width;
    swatchHeight=height;
    }
  rangeLabel->setText(range);
  if(!inplace){
    list->clearItems();
    clearSwatches();
    }
  for(FXuval i=0; i<stats.size(); i++){
    FXString name=stats[i].name;
    name.substitute('\t',' ',true);
    name.substitute('\n',' ',true);
    FXColor color=stats[i].color|0xff000000;
    FXString hex=FXString::value("#%02x%02x%02x",FXREDVAL(color),FXGREENVAL(color),FXBLUEVAL(color));
    FXString text;
    if(stats[i].count>0) text=hex+"\t"+name+"\t"+formatValue(stats[i].minimum)+"\t"+formatValue(stats[i].maximum)+"\t"+formatValue(stats[i].mean)+"\t"+FXString::value("%d",stats[i].count);
    else text=hex+"\t"+name+"\t-\t-\t-\t0";
    if(!inplace){
      swatches.push_back(makeSwatch(color));
      swatchColors.push_back(color);
      list->appendItem(text,nullptr,swatches[i]);
      }
    else{
      if(swatchColors[i]!=color){
        FXIcon* old=swatches[i];
        swatches[i]=makeSwatch(color);
        swatchColors[i]=color;
        list->setItemMiniIcon((FXint)i,swatches[i]);
        delete old;
        }
      if(list->getItemText((FXint)i)!=text) list->setItemText((FXint)i,text);
      }
    }
  }

}
