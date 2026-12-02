#include "fx.h"
#include "ChartAssignmentDialog.h"

namespace FXCHARTDEMO {


class ChartAssignmentContent : public FXVerticalFrame {
  FXDECLARE(ChartAssignmentContent)
public:
  ChartAssignmentContent(){ }
  ChartAssignmentContent(FXComposite* p,FXuint opts,FXint x,FXint y,FXint w,FXint h,FXint pl,FXint pr,FXint pt,FXint pb,FXint hs,FXint vs):FXVerticalFrame(p,opts,x,y,w,h,pl,pr,pt,pb,hs,vs){ }
  virtual void applyTheme(FXTheme* theme) override;
  };


FXIMPLEMENT(ChartAssignmentContent,FXVerticalFrame,nullptr,0)


void ChartAssignmentContent::applyTheme(FXTheme* theme){
  FXVerticalFrame::applyTheme(theme);
  setBackColor(theme->color(ROLE_SURFACE));
  }


FXDEFMAP(ChartAssignmentDialog) ChartAssignmentDialogMap[]={
  FXMAPFUNC(SEL_CHANGED,ChartAssignmentDialog::ID_SERIES_FILTER,ChartAssignmentDialog::onSeriesFilter),
  FXMAPFUNC(SEL_CHANGED,ChartAssignmentDialog::ID_CHART_FILTER,ChartAssignmentDialog::onChartFilter),
  FXMAPFUNC(SEL_BEGINDRAG,ChartAssignmentDialog::ID_SERIES_LIST,ChartAssignmentDialog::onBeginDrag),
  FXMAPFUNC(SEL_BEGINDRAG,ChartAssignmentDialog::ID_CHART_LIST,ChartAssignmentDialog::onBeginDrag),
  FXMAPFUNC(SEL_DRAGGED,ChartAssignmentDialog::ID_SERIES_LIST,ChartAssignmentDialog::onDragged),
  FXMAPFUNC(SEL_DRAGGED,ChartAssignmentDialog::ID_CHART_LIST,ChartAssignmentDialog::onDragged),
  FXMAPFUNC(SEL_ENDDRAG,ChartAssignmentDialog::ID_SERIES_LIST,ChartAssignmentDialog::onEndDrag),
  FXMAPFUNC(SEL_ENDDRAG,ChartAssignmentDialog::ID_CHART_LIST,ChartAssignmentDialog::onEndDrag),
  FXMAPFUNC(SEL_DND_REQUEST,ChartAssignmentDialog::ID_SERIES_LIST,ChartAssignmentDialog::onDNDRequest),
  FXMAPFUNC(SEL_DND_REQUEST,ChartAssignmentDialog::ID_CHART_LIST,ChartAssignmentDialog::onDNDRequest),
  FXMAPFUNC(SEL_DND_ENTER,ChartAssignmentDialog::ID_CHART_LIST,ChartAssignmentDialog::onDNDEnter),
  FXMAPFUNC(SEL_DND_MOTION,ChartAssignmentDialog::ID_CHART_LIST,ChartAssignmentDialog::onDNDMotion),
  FXMAPFUNC(SEL_DND_DROP,ChartAssignmentDialog::ID_CHART_LIST,ChartAssignmentDialog::onDNDDrop),
  FXMAPFUNC(SEL_COMMAND,ChartAssignmentDialog::ID_ADD_PLOT,ChartAssignmentDialog::onAddPlot),
  FXMAPFUNC(SEL_COMMAND,ChartAssignmentDialog::ID_REMOVE_PLOT,ChartAssignmentDialog::onRemovePlot),
  FXMAPFUNC(SEL_COMMAND,ChartAssignmentDialog::ID_CLEAR_PLOT,ChartAssignmentDialog::onClearPlot),
  FXMAPFUNC(SEL_COMMAND,ChartAssignmentDialog::ID_ADD_ALL,ChartAssignmentDialog::onAddAll),
  FXMAPFUNC(SEL_COMMAND,FXDialogBox::ID_ACCEPT,ChartAssignmentDialog::onAccept),
  };

FXIMPLEMENT(ChartAssignmentDialog,FXDialogBox,ChartAssignmentDialogMap,ARRAYNUMBER(ChartAssignmentDialogMap))


ChartAssignmentDialog::ChartAssignmentDialog(FXWindow* owner,const CSVTable& source,const std::vector<FXint>& seriesColumns,FXint xaxis,const std::vector<FXint>& currentAssignment,const std::vector<FXbool>& currentRight,const std::vector<ChartLayoutInfo>& currentCharts,FXint currentPlotCount):FXDialogBox(owner,"Assign Series to Charts",DECOR_TITLE|DECOR_BORDER|DECOR_RESIZE|DECOR_CLOSE,0,0,1000,700,12,12,12,12,8,6),series(nullptr),seriesFilter(nullptr),seriesPane(nullptr),chartContainer(nullptr),chartScroll(nullptr),columns(seriesColumns),assignment(currentAssignment),rightAxis(currentRight),chartInfos(currentCharts),table(&source),seriesDragType(0),xcolumn(xaxis),plotCount(FXMAX(1,currentPlotCount)),layoutScale(1.0),broomIcon(nullptr){
  FXbool dark=(FXREDVAL(getBackColor())*299+FXGREENVAL(getBackColor())*587+FXBLUEVAL(getBackColor())*114)<128000;
  broomIcon=new FXSVGIcon(getApp(),(const FXuchar*)(dark?chart_dark_broom:chart_broom),FXRGB(192,192,192),0,20,20);
  broomIcon->create();
  seriesDragType=getApp()->registerDragType("application/x-fox-chart-series");
  for(FXuval i=0; i<columns.size(); i++){
    if(columns[i]==xcolumn) continue;
    if(i<assignment.size()) plotCount=FXMAX(plotCount,assignment[i]+1);
    }
  FXHorizontalFrame* buttons=new FXHorizontalFrame(this,LAYOUT_SIDE_BOTTOM|FRAME_NONE|LAYOUT_FILL_X|PACK_UNIFORM_WIDTH,0,0,0,0,8,8,4,4,6,0);
  new FXButton(buttons,"&Apply",nullptr,this,FXDialogBox::ID_ACCEPT,BUTTON_DEFAULT|BUTTON_INITIAL|FRAME_RAISED|FRAME_THICK|LAYOUT_RIGHT|LAYOUT_CENTER_Y,0,0,0,0,8,8,4,4);
  new FXButton(buttons,"&Cancel",nullptr,this,FXDialogBox::ID_CANCEL,BUTTON_DEFAULT|FRAME_RAISED|FRAME_THICK|LAYOUT_RIGHT|LAYOUT_CENTER_Y,0,0,0,0,8,8,4,4);
  new FXHorizontalSeparator(this,LAYOUT_SIDE_BOTTOM|LAYOUT_FILL_X|SEPARATOR_GROOVE);
  FXVerticalFrame* body=new FXVerticalFrame(this,LAYOUT_SIDE_TOP|LAYOUT_FILL_X|LAYOUT_FILL_Y,0,0,0,0,2,2,2,2,6,6);
  new FXLabel(body,"Drag series onto the left or right axis list of a chart. The right axis has its own scale and only appears when it has series. Ctrl-click toggles selection; Shift-click selects a range.",nullptr,JUSTIFY_LEFT|LAYOUT_FILL_X);
  FXHorizontalFrame* workspace=new FXHorizontalFrame(body,LAYOUT_SIDE_TOP|LAYOUT_FILL_X|LAYOUT_FILL_Y,0,0,0,0,0,0,0,0,8,0);
  seriesPane=new FXVerticalFrame(workspace,LAYOUT_FIX_WIDTH|LAYOUT_FILL_Y|FRAME_GROOVE,0,0,280,0,6,6,6,6,4,4);
  new FXLabel(seriesPane,"Series",nullptr,JUSTIFY_LEFT|LAYOUT_FILL_X);
  FXHorizontalFrame* filterRow=new FXHorizontalFrame(seriesPane,LAYOUT_FILL_X,0,0,0,0,0,0,0,0,4,0);
  new FXLabel(filterRow,"Filter:",nullptr,LAYOUT_CENTER_Y);
  seriesFilter=new FXTextField(filterRow,18,this,ID_SERIES_FILTER,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X);
  seriesFilter->setHelpText("Filter series by name");
  FXHorizontalFrame* seriesBox=new FXHorizontalFrame(seriesPane,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X|LAYOUT_FILL_Y,0,0,0,0,0,0,0,0);
  series=new FXList(seriesBox,this,ID_SERIES_LIST,LIST_EXTENDEDSELECT|LAYOUT_FILL_X|LAYOUT_FILL_Y);
  series->setNumVisible(20);
  FXVerticalFrame* chartPane=new FXVerticalFrame(workspace,LAYOUT_FILL_X|LAYOUT_FILL_Y,0,0,0,0,0,0,0,0,4,4);
  FXHorizontalFrame* chartHeader=new FXHorizontalFrame(chartPane,LAYOUT_SIDE_TOP|LAYOUT_FILL_X,0,0,0,0,0,0,0,0,4,0);
  new FXLabel(chartHeader,"Charts (drop series here)",nullptr,JUSTIFY_LEFT|LAYOUT_FILL_X|LAYOUT_CENTER_Y);
  new FXButton(chartHeader,"Add chart",nullptr,this,ID_ADD_PLOT,FRAME_RAISED|LAYOUT_CENTER_Y);
  chartScroll=new FXScrollWindow(chartPane,LAYOUT_FILL_X|LAYOUT_FILL_Y|VSCROLLING_ON|FRAME_SUNKEN|FRAME_THICK);
  chartContainer=new ChartAssignmentContent(chartScroll,LAYOUT_FILL_X|LAYOUT_FILL_Y,0,0,0,0,4,4,4,4,4,4);
  ensureChartViews();
  refreshSeries();
  applyLayoutScale(getDisplayScale());
  setWidth((FXint)(getWidth()*layoutScale+0.5));
  setHeight((FXint)(getHeight()*layoutScale+0.5));
  }


void ChartAssignmentDialog::scaleLayout(FXWindow* window,FXdouble factor){
  FXPacker* packer=dynamic_cast<FXPacker*>(window);
  if(packer){
    packer->setPadLeft((FXint)(packer->getPadLeft()*factor+0.5));
    packer->setPadRight((FXint)(packer->getPadRight()*factor+0.5));
    packer->setPadTop((FXint)(packer->getPadTop()*factor+0.5));
    packer->setPadBottom((FXint)(packer->getPadBottom()*factor+0.5));
    packer->setHSpacing((FXint)(packer->getHSpacing()*factor+0.5));
    packer->setVSpacing((FXint)(packer->getVSpacing()*factor+0.5));
    }
  FXTopWindow* top=dynamic_cast<FXTopWindow*>(window);
  if(top){
    top->setPadLeft((FXint)(top->getPadLeft()*factor+0.5));
    top->setPadRight((FXint)(top->getPadRight()*factor+0.5));
    top->setPadTop((FXint)(top->getPadTop()*factor+0.5));
    top->setPadBottom((FXint)(top->getPadBottom()*factor+0.5));
    top->setHSpacing((FXint)(top->getHSpacing()*factor+0.5));
    top->setVSpacing((FXint)(top->getVSpacing()*factor+0.5));
    }
  for(FXWindow* child=window->getFirst(); child; child=child->getNext()) scaleLayout(child,factor);
  }


void ChartAssignmentDialog::applyLayoutScale(FXdouble factor){
  if(factor<=0.0) return;
  scaleLayout(this,factor);
  layoutScale*=factor;
  if(seriesPane) seriesPane->setWidth((FXint)(280*layoutScale+0.5));
  for(FXuval i=0; i<chartRemoveButtons.size(); i++){
    chartRemoveButtons[i]->setWidth((FXint)(24*layoutScale+0.5));
    chartRemoveButtons[i]->setHeight((FXint)(20*layoutScale+0.5));
    }
  recalc();
  layout();
  }


void ChartAssignmentDialog::applyTheme(FXTheme* theme){
  FXDialogBox::applyTheme(theme);
  FXdouble currentScale=getDisplayScale();
  if(currentScale>0.0 && layoutScale>0.0 && currentScale!=layoutScale) applyLayoutScale(currentScale/layoutScale);
  }


void ChartAssignmentDialog::ensureChartViews(){
  while((FXint)chartGroups.size()>plotCount){
    chartFilters.pop_back();
    leftTitles.pop_back();
    rightTitles.pop_back();
    zeroChecks.pop_back();
    chartLists.pop_back();
    rightLists.pop_back();
    chartAddButtons.pop_back();
    chartClearButtons.pop_back();
    chartRemoveButtons.pop_back();
    delete chartGroups.back();
    chartGroups.pop_back();
    }
  while((FXint)chartGroups.size()<plotCount){
    FXint index=(FXint)chartGroups.size();
    FXGroupBox* group=new FXGroupBox(chartContainer,FXString::value("Chart %d",index+1),FRAME_GROOVE|LAYOUT_FILL_X,0,0,0,0,6,6,14,6,4,4);
    FXHorizontalFrame* header=new FXHorizontalFrame(group,LAYOUT_SIDE_TOP|LAYOUT_FILL_X,0,0,0,0,0,0,0,0,0,0);
    new FXLabel(header,"",nullptr,LAYOUT_FILL_X);
    FXButton* add=new FXButton(header,"Add all",nullptr,this,ID_ADD_ALL,FRAME_RAISED|LAYOUT_CENTER_Y);
    add->setUserData((FXptr)(FXuval)(index+1));
    FXButton* clear=new FXButton(header,"Remove all",broomIcon,this,ID_CLEAR_PLOT,FRAME_RAISED|LAYOUT_CENTER_Y|ICON_BEFORE_TEXT);
    clear->setUserData((FXptr)(FXuval)(index+1));
    FXButton* remove=new FXButton(header,"X",nullptr,this,ID_REMOVE_PLOT,FRAME_RAISED|LAYOUT_FIX_WIDTH|LAYOUT_FIX_HEIGHT|LAYOUT_CENTER_Y,0,0,24,20);
    remove->setWidth((FXint)(24*layoutScale+0.5));
    remove->setHeight((FXint)(20*layoutScale+0.5));
    remove->setUserData((FXptr)(FXuval)(index+1));
    ChartLayoutInfo info=index<(FXint)chartInfos.size()?chartInfos[index]:ChartLayoutInfo();
    FXHorizontalFrame* titles=new FXHorizontalFrame(group,LAYOUT_SIDE_TOP|LAYOUT_FILL_X,0,0,0,0,0,0,2,2,4,0);
    new FXLabel(titles,"Left title:",nullptr,LAYOUT_CENTER_Y);
    FXTextField* lefttitle=new FXTextField(titles,8,nullptr,0,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X);
    lefttitle->setText(info.leftTitle.empty()?FXString("Value"):info.leftTitle);
    new FXLabel(titles,"Right title:",nullptr,LAYOUT_CENTER_Y);
    FXTextField* righttitle=new FXTextField(titles,8,nullptr,0,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X);
    righttitle->setText(info.rightTitle.empty()?FXString("Value 2"):info.rightTitle);
    FXHorizontalFrame* options=new FXHorizontalFrame(group,LAYOUT_SIDE_TOP|LAYOUT_FILL_X,0,0,0,0,0,0,0,2,4,0);
    new FXLabel(options,"Filter:",nullptr,LAYOUT_CENTER_Y);
    FXTextField* filter=new FXTextField(options,18,this,ID_CHART_FILTER,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X|LAYOUT_CENTER_Y);
    filter->setHelpText("Filter chart series by name");
    FXCheckButton* zero=new FXCheckButton(options,"Y axes start at zero",nullptr,0,CHECKBUTTON_NORMAL|LAYOUT_CENTER_Y);
    zero->setCheck(info.yFromZero);
    zero->setTipText("Auto-fit keeps zero inside the Y range instead of zooming in on the data");
    FXHorizontalFrame* axes=new FXHorizontalFrame(group,LAYOUT_SIDE_TOP|LAYOUT_FILL_X|PACK_UNIFORM_WIDTH,0,0,0,0,0,0,0,0,6,0);
    FXVerticalFrame* leftColumn=new FXVerticalFrame(axes,LAYOUT_FILL_X,0,0,0,0,0,0,0,0,0,2);
    new FXLabel(leftColumn,"Left axis",nullptr,JUSTIFY_LEFT|LAYOUT_FILL_X);
    FXHorizontalFrame* leftFrame=new FXHorizontalFrame(leftColumn,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X,0,0,0,0,0,0,0,0);
    FXList* list=new FXList(leftFrame,this,ID_CHART_LIST,LIST_EXTENDEDSELECT|LAYOUT_FILL_X|LAYOUT_FILL_Y);
    list->setNumVisible(5);
    list->dropEnable();
    FXVerticalFrame* rightColumn=new FXVerticalFrame(axes,LAYOUT_FILL_X,0,0,0,0,0,0,0,0,0,2);
    new FXLabel(rightColumn,"Right axis",nullptr,JUSTIFY_LEFT|LAYOUT_FILL_X);
    FXHorizontalFrame* rightFrame=new FXHorizontalFrame(rightColumn,FRAME_SUNKEN|FRAME_THICK|LAYOUT_FILL_X,0,0,0,0,0,0,0,0);
    FXList* rightList=new FXList(rightFrame,this,ID_CHART_LIST,LIST_EXTENDEDSELECT|LAYOUT_FILL_X|LAYOUT_FILL_Y);
    rightList->setNumVisible(5);
    rightList->dropEnable();
    if(chartContainer->id()) group->create();
    scaleLayout(group,layoutScale);
    chartGroups.push_back(group);
    chartFilters.push_back(filter);
    leftTitles.push_back(lefttitle);
    rightTitles.push_back(righttitle);
    zeroChecks.push_back(zero);
    chartLists.push_back(list);
    rightLists.push_back(rightList);
    chartAddButtons.push_back(add);
    chartClearButtons.push_back(clear);
    chartRemoveButtons.push_back(remove);
    }
  for(FXuval i=0; i<chartGroups.size(); i++){
    chartGroups[i]->setText(FXString::value("Chart %d",(FXint)i+1));
    chartAddButtons[i]->setUserData((FXptr)(FXuval)(i+1));
    chartClearButtons[i]->setUserData((FXptr)(FXuval)(i+1));
    chartRemoveButtons[i]->setUserData((FXptr)(FXuval)(i+1));
    if(chartLists[i]->getNumItems()>0 || rightLists[i]->getNumItems()>0) chartClearButtons[i]->enable();
    else chartClearButtons[i]->disable();
    if(plotCount>1) chartRemoveButtons[i]->enable();
    else chartRemoveButtons[i]->disable();
    }
  chartContainer->recalc();
  chartContainer->layout();
  chartScroll->recalc();
  chartScroll->layout();
  }


void ChartAssignmentDialog::refreshSeries(){
  series->clearItems();
  for(FXuval p=0; p<chartLists.size(); p++){
    chartLists[p]->clearItems();
    rightLists[p]->clearItems();
    }
  if(assignment.size()<columns.size()) assignment.resize(columns.size(),0);
  if(rightAxis.size()<columns.size()) rightAxis.resize(columns.size(),false);
  FXString filter=seriesFilter->getText();
  filter.lower();
  std::vector<FXString> plotFilters(chartFilters.size());
  std::vector<FXbool> hasSeries(chartFilters.size(),false);
  for(FXuval p=0; p<chartFilters.size(); p++){
    plotFilters[p]=chartFilters[p]->getText();
    plotFilters[p].lower();
    }
  for(FXuval i=0; i<columns.size(); i++){
    FXint column=columns[i];
    if(column==xcolumn) continue;
    FXString name=table->columns[column].name;
    FXString lowername=name;
    lowername.lower();
    if(filter.empty() || lowername.find(filter)>=0){
      FXString label=name;
      if(assignment[i]>=0) label+=FXString::value("   [Chart %d, %s]",FXCLAMP(0,assignment[i],plotCount-1)+1,rightAxis[i]?"right":"left");
      series->appendItem(label,nullptr,(FXptr)(FXuval)(i+1));
      series->getItem(series->getNumItems()-1)->setDraggable(true);
      }
    if(assignment[i]<0) continue;
    FXint plot=FXCLAMP(0,assignment[i],plotCount-1);
    hasSeries[plot]=true;
    if(plotFilters[plot].empty() || lowername.find(plotFilters[plot])>=0){
      FXList* target=rightAxis[i]?rightLists[plot]:chartLists[plot];
      target->appendItem(name,nullptr,(FXptr)(FXuval)(i+1));
      target->getItem(target->getNumItems()-1)->setDraggable(true);
      }
    }
  series->recalc();
  series->update();
  for(FXuval p=0; p<chartLists.size(); p++){
    chartLists[p]->recalc();
    chartLists[p]->update();
    rightLists[p]->recalc();
    rightLists[p]->update();
    if(hasSeries[p]) chartClearButtons[p]->enable();
    else chartClearButtons[p]->disable();
    }
  }


long ChartAssignmentDialog::onSeriesFilter(FXObject*,FXSelector,void*){
  refreshSeries();
  return 1;
  }


long ChartAssignmentDialog::onChartFilter(FXObject*,FXSelector,void*){
  refreshSeries();
  return 1;
  }


long ChartAssignmentDialog::onBeginDrag(FXObject* sender,FXSelector,void*){
  FXList* list=(FXList*)sender;
  FXint current=list->getCurrentItem();
  draggedSeries.clear();
  for(FXint i=0; i<list->getNumItems(); i++){
    if(list->isItemSelected(i)){
      FXuval index=(FXuval)list->getItemData(i);
      if(index>0 && index<=columns.size()) draggedSeries.push_back((FXint)index-1);
      }
    }
  if(draggedSeries.empty() && current>=0 && current<list->getNumItems()){
    FXuval index=(FXuval)list->getItemData(current);
    if(index>0 && index<=columns.size()) draggedSeries.push_back((FXint)index-1);
    }
  if(draggedSeries.empty()) return 0;
  FXDragType types[1]={seriesDragType};
  return list->beginDrag(types,1)?1:0;
  }


long ChartAssignmentDialog::onDragged(FXObject* sender,FXSelector,void* ptr){
  FXList* list=(FXList*)sender;
  FXEvent* event=(FXEvent*)ptr;
  list->handleDrag(event->root_x,event->root_y,DRAG_MOVE);
  FXDragAction action=list->didAccept();
  if(action==DRAG_MOVE) list->setDragCursor(getApp()->getDefaultCursor(DEF_DNDMOVE_CURSOR));
  else list->setDragCursor(getApp()->getDefaultCursor(DEF_DNDSTOP_CURSOR));
  return 1;
  }


long ChartAssignmentDialog::onEndDrag(FXObject* sender,FXSelector,void*){
  ((FXList*)sender)->endDrag(true);
  return 1;
  }


long ChartAssignmentDialog::onDNDRequest(FXObject* sender,FXSelector,void* ptr){
  FXEvent* event=(FXEvent*)ptr;
  if(event->target!=seriesDragType || draggedSeries.empty()) return 0;
  FXString data;
  for(FXuval i=0; i<draggedSeries.size(); i++){
    if(i) data+=",";
    data+=FXString::value("%d",draggedSeries[i]);
    }
  return ((FXWindow*)sender)->setDNDData(FROM_DRAGNDROP,seriesDragType,data)?1:0;
  }


long ChartAssignmentDialog::onDNDEnter(FXObject* sender,FXSelector,void* ptr){
  FXWindow* target=(FXWindow*)sender;
  if(!target->offeredDNDType(FROM_DRAGNDROP,seriesDragType)) return 0;
  ((FXEvent*)ptr)->target=seriesDragType;
  target->acceptDrop(DRAG_MOVE);
  return 1;
  }


long ChartAssignmentDialog::onDNDMotion(FXObject* sender,FXSelector,void*){
  FXWindow* target=(FXWindow*)sender;
  if(!target->offeredDNDType(FROM_DRAGNDROP,seriesDragType)) return 0;
  target->acceptDrop(DRAG_MOVE);
  return 1;
  }


long ChartAssignmentDialog::onDNDDrop(FXObject* sender,FXSelector,void*){
  FXList* target=(FXList*)sender;
  FXint destination=-1;
  FXbool right=false;
  for(FXuval i=0; i<chartLists.size(); i++){
    if(chartLists[i]==target){ destination=(FXint)i; right=false; }
    else if(rightLists[i]==target){ destination=(FXint)i; right=true; }
    }
  if(destination<0) return 0;
  target->acceptDrop(DRAG_MOVE);
  FXString text;
  if(!target->getDNDData(FROM_DRAGNDROP,seriesDragType,text)) return 0;
  FXint start=0;
  while(start<text.length()){
    FXint end=text.find(',',start);
    if(end<0) end=text.length();
    FXint index=text.mid(start,end-start).toInt();
    if(index>=0 && index<(FXint)assignment.size()){
      assignment[index]=destination;
      rightAxis[index]=right;
      }
    start=end+1;
    }
  target->dropFinished(DRAG_MOVE);
  refreshSeries();
  return 1;
  }


long ChartAssignmentDialog::onAddPlot(FXObject*,FXSelector,void*){
  plotCount++;
  ensureChartViews();
  refreshSeries();
  return 1;
  }


long ChartAssignmentDialog::onClearPlot(FXObject* sender,FXSelector,void*){
  FXint cleared=(FXint)(FXuval)((FXButton*)sender)->getUserData()-1;
  if(cleared<0 || cleared>=plotCount) return 1;
  for(FXuval i=0; i<assignment.size(); i++) if(assignment[i]==cleared) assignment[i]=-1;
  refreshSeries();
  return 1;
  }


long ChartAssignmentDialog::onAddAll(FXObject* sender,FXSelector,void*){
  FXint destination=(FXint)(FXuval)((FXButton*)sender)->getUserData()-1;
  if(destination<0 || destination>=plotCount) return 1;
  for(FXuval i=0; i<columns.size(); i++) if(columns[i]!=xcolumn){
    assignment[i]=destination;
    rightAxis[i]=false;
    }
  refreshSeries();
  return 1;
  }


long ChartAssignmentDialog::onRemovePlot(FXObject* sender,FXSelector,void*){
  if(plotCount<=1) return 1;
  FXint removed=(FXint)(FXuval)((FXButton*)sender)->getUserData()-1;
  if(removed<0 || removed>=plotCount) return 1;
  for(FXuval i=0; i<assignment.size(); i++){
    if(assignment[i]==removed) assignment[i]=0;
    else if(assignment[i]>removed) assignment[i]--;
    }
  delete chartGroups[removed];
  chartGroups.erase(chartGroups.begin()+removed);
  chartFilters.erase(chartFilters.begin()+removed);
  leftTitles.erase(leftTitles.begin()+removed);
  rightTitles.erase(rightTitles.begin()+removed);
  zeroChecks.erase(zeroChecks.begin()+removed);
  chartLists.erase(chartLists.begin()+removed);
  rightLists.erase(rightLists.begin()+removed);
  if(removed<(FXint)chartInfos.size()) chartInfos.erase(chartInfos.begin()+removed);
  chartAddButtons.erase(chartAddButtons.begin()+removed);
  chartClearButtons.erase(chartClearButtons.begin()+removed);
  chartRemoveButtons.erase(chartRemoveButtons.begin()+removed);
  plotCount--;
  ensureChartViews();
  refreshSeries();
  return 1;
  }


long ChartAssignmentDialog::onAccept(FXObject*,FXSelector,void*){
  return FXDialogBox::onCmdAccept(this,FXSEL(SEL_COMMAND,ID_ACCEPT),nullptr);
  }


void ChartAssignmentDialog::getAssignment(std::vector<FXint>& result,std::vector<FXbool>& right,std::vector<ChartLayoutInfo>& charts,FXint& count) const {
  result=assignment;
  if(result.size()<columns.size()) result.resize(columns.size(),0);
  right=rightAxis;
  if(right.size()<columns.size()) right.resize(columns.size(),false);
  count=plotCount;
  charts.assign(plotCount,ChartLayoutInfo());
  for(FXuval p=0; p<chartGroups.size() && (FXint)p<plotCount; p++){
    charts[p].leftTitle=leftTitles[p]->getText();
    charts[p].rightTitle=rightTitles[p]->getText();
    charts[p].yFromZero=zeroChecks[p]->getCheck()!=0;
    }
  }


}
