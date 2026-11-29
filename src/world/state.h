#pragma once
// The true world's state (docs/detail-world-model.md sections 1, 5). Only world/, sim/ and observe/record include this header
// (scripts/check_layers.py). The true coefficients are in world/true_params.h.
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "core/game_data.h"
#include "world/public.h"
#include "world/rivals.h"

namespace sm {

struct Lot { std::string productId; int qty = 0; int receivedDay = 0; int expiryDay = 0; Yen unitCost = 0; };
// An order (tasks/m3-supply: the supplier it went to and the unit cost paid on the day it was placed; the lot keeps that cost).
struct Order {
    int orderNo = 0; std::string productId; int qty = 0; int placedDay = 0; int arriveDay = 0;
    // The lot keeps unitCost as paid, 0 too; only an order made without a supplier (no supplierId) takes the product's
    // standard cost (tasks/m3-sweep B26).
    std::string supplierId; Yen unitCost = 0;
};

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
    std::array<int, 3> stockers{};                     // the stocking staff by band (tasks/m1-staff-ui)
    std::map<std::string, double> shelfGapPrev;        // categoryId -> yesterday's shelf gap (0..1), only those above 0
    std::map<std::string, int> markdown;               // categoryId -> the markdown before closing, 1..90 % (tasks/m1-markdown)
    Flyer flyerNow, flyerNext;                         // this week's flyer and next Monday's (tasks/m1-flyer)
    // The products taken off the shelf (tasks/m1-assort): none of them is chosen or marked down; their lots stay until they
    // expire. Empty: every product is on the shelf.
    std::set<std::string> offShelf;
    // The competitors' price indexes and this week's sales (tasks/m3-rivals), competitor id -> state. Decided each Monday
    // morning; whether one is open comes from the day and its openDay (not kept).
    std::map<std::string, RivalState> rivals;
    bool gameOver = false;
};

int stockOf(const WorldState& w, const std::string& productId);
bool onShelf(const WorldState& w, const std::string& productId);   // not taken off the shelf (tasks/m1-assort)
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

}  // namespace sm
