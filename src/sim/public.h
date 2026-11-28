#pragma once
// The game as the screens see it (docs/detail-build-test.md section 0, UD-24; docs/detail-ui.md U0). ui/ includes this header,
// never world/state.h: the Game is opaque here.
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "belief/beliefs.h"
#include "observe/obs_log.h"
#include "world/public.h"

namespace sm {

class Game;
struct GameDeleter { void operator()(Game* game) const; };   // Game is opaque here
using GamePtr = std::unique_ptr<Game, GameDeleter>;
enum class AdvanceMode { OneDay, ToWeekEnd, ToNextNotice };
enum class CommandError { None, NotMorning, Locked, BadValue, TooSmall, NoMoney, Unknown };
struct CommandReceipt { bool accepted = false; CommandError error = CommandError::None; };
struct Notice { int day = 0; std::string text; bool stop = false; };   // UTF-8

GamePtr newGame(const GameData& data, std::uint64_t seed);
// A new game whose world seed comes from the clock: the screens never hold the world's seed (docs/detail-world-model.md 3.5).
GamePtr newGameFromClock(const GameData& data);
// The fixed game of the capture scenes (docs/detail-ui.md U6): its seed stays in sim/ like every world seed.
GamePtr newSceneGame(const GameData& data);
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
CommandReceipt placeOrder(Game& game, const std::string& productId, int qty);
// Runs whole days (docs/detail-world-model.md section 2.2). Returns the days run. Stops at game over.
int advance(Game& game, AdvanceMode mode);

}  // namespace sm
