#ifndef CHARTDEMOUTILS_H
#define CHARTDEMOUTILS_H

#include "fx.h"
#include "CSVReader.h"
#include <vector>

namespace FXCHARTDEMO {

using namespace FX;


FXString chartHash(const FXString& text);
FXString chartColumnKey(const FXCHART::CSVTable& table,FXint column);
FXString chartSchemaKey(const std::vector<FXString>& keys);
FXulong chartDataBufferBytes(const FXCHART::CSVTable& table);
FXString chartMemorySize(FXulong bytes);
// Shared font for the given DPI and scale; created once, owned by the cache
FXFont* makeChartFont(FXApp* app,const FXFontDesc& desc,FXint angle,FXint dpi,FXdouble scale);
// Delete a font that did not come from makeChartFont
void releaseChartFont(FXFont* font);
// Delete all fonts made by makeChartFont
void clearChartFonts();
FXString displayFileName(const FXString& filename);
// Multiply pad and spacing of every packer and top window below window (inclusive) by factor
void scaleChartLayout(FXWindow* window,FXdouble factor);

}

#endif
