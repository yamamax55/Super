#pragma once
// A nearby competitor (docs/requirements.md M1: it only has a price table; its AI is M3). assets/competitors.json.
#include <map>
#include <string>
#include <vector>

namespace sm {

struct CompetitorDef {
    std::string id, name, strategy, note;      // UTF-8; name is the shown name
    double distanceKm = 0.0;                   // from our store, shown only
    std::map<std::string, double> districtKm;  // district id -> km from the district (tasks/m3-compete)
    double baseAttraction = 0.0;               // its attraction before distance and price moves
    double priceIndex = 1.0;                   // its prices against our standard prices
    std::vector<std::string> categories;       // the categories it sells; empty: all
    std::map<std::string, double> categoryIndex;   // category id -> a further index (default 1)
    std::string policy = "steady";   // follow | weekly_sale | discount | premium | react | steady (tasks/m3-rivals)
    int minIndex = 1000;             // the lowest price index it goes to, per mille
    int openDay = 0;                 // the day it opens (0: open from the start)
    int closeDay = -1;               // the day it closes for good (-1: never; tasks/m3-close)
};

}  // namespace sm
