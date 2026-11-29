#pragma once
// The game as the screens see it (docs/detail-build-test.md section 0, UD-24; docs/detail-ui.md U0). ui/ includes this header,
// never world/state.h: the Game is opaque here.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "belief/beliefs.h"
#include "belief/experiment.h"
#include "books/goals.h"
#include "observe/obs_log.h"
#include "world/public.h"

namespace sm {

class Game;
// tasks/m2: Basic is the MVP; Causal adds the hidden events, the hints, the experiments and the beliefs' updates.
enum class GameMode { Basic, Causal };
struct GameDeleter { void operator()(Game* game) const; };   // Game is opaque here
using GamePtr = std::unique_ptr<Game, GameDeleter>;
enum class AdvanceMode { OneDay, ToWeekEnd, ToNextNotice };
enum class CommandError { None, NotMorning, Locked, BadValue, TooSmall, NoMoney, Unknown, TooLarge, NoRoom, NoSupply };
struct CommandReceipt { bool accepted = false; CommandError error = CommandError::None; };
struct Notice { int day = 0; std::string text; bool stop = false; };   // UTF-8

GamePtr newGame(const GameData& data, std::uint64_t seed, GameMode mode = GameMode::Basic);
// A new game whose world seed comes from the clock: the screens never hold the world's seed (docs/detail-world-model.md 3.5).
GamePtr newGameFromClock(const GameData& data, GameMode mode = GameMode::Basic);
// The fixed game of the capture scenes (docs/detail-ui.md U6): its seed stays in sim/ like every world seed.
GamePtr newSceneGame(const GameData& data, GameMode mode = GameMode::Basic);
// Saves to file (write .tmp, then replace). False with a reason.
bool saveGame(const Game& game, const std::string& file, std::string& error);
// Loads a save made with the same data (rulesFingerprint) and save version; nullptr with a reason otherwise. The file is untouched.
GamePtr loadGame(const GameData& data, const std::string& file, std::string& error);

const GameData& gameData(const Game& game);
VisibleStore visibleStore(const Game& game);
const ObsLog& observations(const Game& game);
const Beliefs& beliefs(const Game& game);
const std::vector<Notice>& notices(const Game& game);   // newest last
std::uint64_t beliefSeed(const Game& game);              // deriveSeed(world seed, "belief")
std::uint64_t stateHash(const Game& game);               // FNV-1a 64 of the canonical save body (tests D and S)

CommandReceipt setPrice(Game& game, const std::string& productId, Yen price);
// An order of the product from supplierId (tasks/m3-supply): its main supplier or its altSupplier ("" the main one; another
// supplier: BadValue). The unit cost is the supplier's of the day (costFactor and price rises) and is paid now. A supplier in a
// stockout: NoSupply.
CommandReceipt placeOrder(Game& game, const std::string& productId, int qty, const std::string& supplierId = std::string());
// The business hours (tasks/m1-staff): opening 0..720, closing 1020..1440, in steps of 15 minutes (else BadValue). TooLarge when
// the registers can no longer be staffed in the new hours. Morning only.
CommandReceipt setBusinessHours(Game& game, int openMinute, int closeMinute);
// The staff at the registers in a band (0..2): negative or a band outside BadValue, more than the staff can work TooLarge
// (minStaffNeeded over staffCount). 0 is allowed: nobody buys in that band. Morning only.
CommandReceipt setRegisters(Game& game, int band, int count);
// The stocking staff in a band (tasks/m1-staff-ui): the same checks as setRegisters, the registers and the stocking of a band
// counted together.
CommandReceipt setStockers(Game& game, int band, int count);
// The markdown before closing of a category (tasks/m1-markdown): 0..kMaxMarkdown % (else BadValue; 0 is none), an unknown
// category Unknown. Morning only. It stays until changed.
constexpr int kMaxMarkdown = 90;
// The flyer for the week from next Monday (tasks/m1-flyer), replacing the one planned. No items and no districts: none. Items
// without districts or the other way round, a repeated item or district, or a price outside 1 yen and the price ratios of
// store.json: BadValue. More items than flyerMaxItems: TooLarge. An unknown product or district: Unknown. A cost (the
// districts' households x flyerCostPerHousehold) above the cash: NoMoney. A product under a running experiment (causal mode)
// or off the shelf (tasks/m1-assort): Locked. Morning only. Paid at the closing of its first day.
struct FlyerPlan { std::vector<FlyerItem> items; std::vector<std::string> districts; };
CommandReceipt setFlyer(Game& game, const FlyerPlan& plan);
// The scenario (tasks/m1-goals). The month results and the end are worked out from the log and the cash, never saved.
enum class GameEnd { None, CashOut, Won, Lost };
GameEnd gameEnd(const Game& game);
struct MonthResult { int year = 0, month = 0; GoalCheck check; };
MonthGoals monthGoals(const GameData& data);
// One per closed month, in time order.
std::vector<MonthResult> monthResults(const Game& game);
// The month not closed yet, so far; days 0 on its first morning.
struct MonthSoFar { int year = 0, month = 0; LedgerTotals totals; GoalCheck check; };
MonthSoFar monthSoFar(const Game& game);
// The first morning's guidance (docs/detail-ui.md U5, tasks/m1-guide). The cards are seen on day 0 only, until closed; a card
// is done when a command of its kind went through or its own button was pressed. Nothing forces them: any can be skipped.
// A card carries doneWhen, the kind of command that marks it done (tasks/m1-sweep B18): the button of the card done by a
// passing day advances one day instead of marking it done.
struct GuideCard { std::string title, body, open, doneWhen; bool done = false; };
struct GuideView { bool visible = false; std::vector<GuideCard> cards; };
GuideView guide(const Game& game);
// 「見た」「今日はこのままでよい」: marks the card done. BadValue outside the cards, Locked when the cards are not seen.
CommandReceipt acknowledgeGuide(Game& game, int step);
// 「導きを閉じる」. Locked when the cards are not seen.
CommandReceipt closeGuide(Game& game);
// The first day of the week a flyer planned today would run: the next Monday after today.
int nextFlyerStart(const Game& game);
// What a flyer to these districts costs (0 for an unknown one).
Yen flyerCost(const GameData& data, const std::vector<std::string>& districts);
CommandReceipt setMarkdown(Game& game, const std::string& categoryId, int percent);
// Puts the product on its category's shelf or takes it off (tasks/m1-assort). Putting it on a shelf whose slots are all used:
// NoRoom. The state it already has goes through and changes nothing. Taking off the running experiment's product (causal
// mode) or a product on this week's or next week's flyer: Locked. An unknown product: Unknown. Morning only. Its lots stay off the shelf until they expire; the orders and the
// price tag of a product off the shelf are taken as for any other.
CommandReceipt setShelved(Game& game, const std::string& productId, bool on);
// Runs whole days (docs/detail-world-model.md section 2.2). Returns the days run. Stops at game over.
int advance(Game& game, AdvanceMode mode);

// --- The causal mode (tasks/m2). In the basic mode every command below answers Locked and every list is empty. ---
GameMode gameMode(const Game& game);
// The problems of the causal mode's own data (events.json); empty: the causal mode can start. The screens and the headless run
// refuse the causal mode with the first problem (independent review P2).
std::vector<std::string> causalDataProblems(const GameData& data);
// 「聞き込み」: once a morning. A hint may reveal a hidden effect (or a decoy) into the beliefs; the result is a notice.
CommandReceipt inquire(Game& game);
// Starts a price experiment from today (the plan's id, basePrice and startDay are set here). One at a time; the product's price
// tag cannot be changed by hand while it runs. A product on this week's or next week's flyer or off the shelf: Locked.
CommandReceipt startExperiment(Game& game, ExperimentPlan plan);
const std::vector<ExperimentPlan>& experiments(const Game& game);   // oldest first
bool experimentFinished(const Game& game, const std::string& id);
ExperimentResult experimentResult(const Game& game, const std::string& id);
// Takes a finished experiment's estimate into the beliefs (once per experiment).
CommandReceipt adoptEstimate(Game& game, const std::string& id);
const std::vector<Evidence>& adoptedEvidence(const Game& game);

}  // namespace sm
