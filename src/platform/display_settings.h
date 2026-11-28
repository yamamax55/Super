#pragma once

// The display settings of this PC (tasks/display-settings; D19 section 2, S12): the borderless full screen and the size of
// the text. Kept in display.txt beside imgui.ini in the user's settings folder ("key=value" lines), never in a save. Header
// only: the values and the file's lines; the window itself is app_main.cpp's.
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace sm {

// The steps of the text size, in percent of the window font. Up to 200: on a 4K monitor the managed windows are twice as
// many pixels (they are laid out in parts of the screen), and the DPI awareness leaves the font at its pixel size.
inline constexpr std::array<int,6> DisplayFontScales{100,115,130,150,175,200};

struct DisplaySettings {
    bool fullscreen=false;   // the borderless full screen on the monitor the window is on
    int fontScale=100;       // one of DisplayFontScales
};

// The step nearest to percent (the smaller of two equally near); below the first or above the last, that one.
inline int nearestDisplayFontScale(int percent) {
    int best=DisplayFontScales.front();
    for(const int step:DisplayFontScales)
        if(std::abs(step-percent)<std::abs(best-percent)) best=step;
    return best;
}

// The step for a monitor's DPI on the first start (96 is 100 percent); 0 or less (unknown): 100.
inline int displayFontScaleForDpi(int dpi) {
    return dpi<=0?100:nearestDisplayFontScale(dpi*100/96);
}

// One line of the file into settings. False (settings unchanged) for an unknown key or a value that is not a whole number;
// fullscreen takes 0 or 1 only, fontScale goes to its nearest step.
inline bool parseDisplaySettingLine(const std::string& line,DisplaySettings& settings) {
    const std::size_t eq=line.find('=');
    if(eq==std::string::npos || eq+1>=line.size()) return false;
    const std::string key=line.substr(0,eq), text=line.substr(eq+1);
    if(text.size()>4) return false;
    int value=0;
    for(const char c:text) {
        if(c<'0' || c>'9') return false;
        value=value*10+(c-'0');
    }
    if(key=="fullscreen") {
        if(value>1) return false;
        settings.fullscreen=value==1;
        return true;
    }
    if(key=="fontScale") {
        settings.fontScale=nearestDisplayFontScale(value);
        return true;
    }
    return false;
}

inline std::vector<std::string> displaySettingLines(const DisplaySettings& settings) {
    return {std::string("fullscreen=")+(settings.fullscreen?"1":"0"),"fontScale="+std::to_string(settings.fontScale)};
}

// The file's settings; the defaults for a missing or unreadable file (found then false) and for every line that is not a
// setting.
inline DisplaySettings loadDisplaySettings(const std::filesystem::path& file,bool* found=nullptr) {
    DisplaySettings settings;
    if(found) *found=false;
    if(file.empty()) return settings;
    std::ifstream in(file);
    if(!in) return settings;
    if(found) *found=true;
    std::string line;
    while(std::getline(in,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        parseDisplaySettingLine(line,settings);
    }
    return settings;
}

inline void saveDisplaySettings(const std::filesystem::path& file,const DisplaySettings& settings) {
    if(file.empty()) return;
    std::ofstream out(file,std::ios::trunc);
    for(const std::string& line:displaySettingLines(settings)) out<<line<<"\n";
}

}  // namespace sm
