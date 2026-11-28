#pragma once
// What the player may see of the store (docs/detail-world-model.md section 1; docs/detail-ui.md U0 U-01). belief/ and ui/
// include this header and never world/state.h or world/true_params.h. No true coefficient, hidden cause or expected value here.
#include <map>
#include <string>
#include <vector>
#include "core/game_data.h"

namespace sm {

struct OrderView { int orderNo = 0; std::string productId; int qty = 0; int arriveDay = 0; };
struct VisibleStore {
    int day = 0;
    std::string dateText;              // UTF-8
    Yen cash = 0;
    int reputationStars = 3;           // 1..5 (the shown level of the reputation)
    std::map<std::string, Yen> prices; // productId -> price tag
    std::map<std::string, int> stock;  // productId -> units on the shelf
    std::vector<OrderView> orders;     // orderNo order
    bool gameOver = false;
};

}  // namespace sm
