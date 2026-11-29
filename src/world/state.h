#pragma once
// The true world's state (docs/detail-world-model.md sections 1, 5). Only world/, sim/ and observe/record include this header
// (scripts/check_layers.py). The true coefficients are in world/true_params.h.
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "core/game_data.h"

namespace sm {

struct Lot { std::string productId; int qty = 0; int receivedDay = 0; int expiryDay = 0; Yen unitCost = 0; };
struct Order { int orderNo = 0; std::string productId; int qty = 0; int placedDay = 0; int arriveDay = 0; };

struct WorldState {
    int day = 0;
    int phase = 0;                          // 0 morning (the desk), 1 business, 2 closing
    Yen cash = 0;
    int reputation = 500;                   // 0..1000
    double reputationCarry = 0.0;           // the part of the reputation's moves below one point, kept for the next day
    std::map<std::string, Yen> prices;      // productId -> price tag
    std::vector<Lot> lots;                  // productId, then receivedDay order
    std::vector<Order> orders;              // orderNo order
    int nextOrderNo = 1;
    std::map<std::string, int> stockoutBandsPrev;   // productId -> bands out of stock yesterday (0..3)
    int openMinute = 9 * 60, closeMinute = 21 * 60;   // the business hours (tasks/m1-staff)
    std::array<int, 3> registers{};                    // the staff at the registers by band
    bool gameOver = false;
};

int stockOf(const WorldState& w, const std::string& productId);
// Morning step 1: the orders arriving today become lots (expiryDay = day + shelfLife, or INT_MAX for 0), in orderNo order.
void receiveOrders(const GameData& data, WorldState& w);
// Morning step 2: lots with expiryDay < day are discarded. Returns the discarded units and their cost per product.
struct Discard { std::string productId; int qty = 0; Yen cost = 0; };
std::vector<Discard> discardExpired(WorldState& w);
// Takes up to qty units, oldest lots first (FIFO). Returns the units taken and adds their cost to costOut.
int takeUnits(WorldState& w, const std::string& productId, int qty, Yen& costOut);
// The unit cost of a product: round(basePrice * costRate).
Yen unitCost(const ProductDef& p);
// The band's hours under the world's business hours.
double worldBandHours(const WorldState& w, int band);
// The fewest staff who can work the registers by band when one works at most maxHoursPerDay hours in a day and stays the
// whole of each band worked (tasks/m1-staff). A band of 0 hours needs nobody. INT_MAX when a band alone is longer than
// maxHoursPerDay and has a register.
int minStaffNeeded(const std::array<int, 3>& registers, const std::array<double, 3>& hours, int maxHoursPerDay);

}  // namespace sm
