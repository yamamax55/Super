#pragma once
// What the player may see of the store (docs/detail-world-model.md section 1; docs/detail-ui.md U0 U-01). belief/ and ui/
// include this header and never world/state.h or world/true_params.h. No true coefficient, hidden cause or expected value here.
#include <map>
#include <set>
#include <string>
#include <vector>
#include "core/game_data.h"

namespace sm {

struct OrderView {
    int orderNo = 0; std::string productId; int qty = 0; int arriveDay = 0;
    std::string supplierId; Yen unitCost = 0;   // tasks/m3-supply
};
// A weekly flyer (tasks/m1-flyer): seven days from startDay (a Monday), the sale prices and the districts it goes to.
struct FlyerItem { std::string productId; Yen price = 0; };
struct Flyer {
    int startDay = -1;                    // -1: none
    std::vector<FlyerItem> items;
    std::vector<std::string> districts;
    Yen cost = 0;                         // paid at the closing of startDay
    bool on(int day) const { return startDay >= 0 && day >= startDay && day < startDay + 7; }
};
// A nearby store as the player sees it (tasks/m3-rivals): its price index per mille, this week's sale ("" none), open or not.
struct RivalView { int indexPermille = 1000; std::string saleCategory; bool open = true; };
struct VisibleStore {
    int day = 0;
    std::string dateText;              // UTF-8
    Yen cash = 0;
    int reputationStars = 3;           // 1..5 (the shown level of the reputation)
    std::map<std::string, Yen> prices; // productId -> price tag
    std::map<std::string, int> stock;  // productId -> units on the shelf
    std::vector<OrderView> orders;     // orderNo order
    int openMinute = 0, closeMinute = 0;   // the business hours (tasks/m1-staff)
    int registers[3] = {0, 0, 0};          // the staff at the registers by band
    int stockers[3] = {0, 0, 0};           // the stocking staff by band (tasks/m1-staff-ui)
    std::map<std::string, double> shelfGaps;   // categoryId -> yesterday's shelf gap above 0 (observed as shelf.gap[c])
    std::map<std::string, int> markdown;       // categoryId -> the markdown before closing, 1..90 % (tasks/m1-markdown)
    Flyer flyerNow, flyerNext;                 // this week's flyer and the one planned for next Monday (tasks/m1-flyer)
    std::set<std::string> offShelf;            // the products taken off the shelf (tasks/m1-assort)
    std::map<std::string, RivalView> rivals;   // competitor id -> what it does this week (tasks/m3-rivals)
    int staffCount = 0, maxHoursPerDay = 0;
    bool gameOver = false;
};

}  // namespace sm
