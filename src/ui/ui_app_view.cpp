// The game's screens (docs/detail-ui.md): the title screen, and one game behind it with a menu bar, the morning desk and four
// windows. The causal mode (tasks/m2), chosen at the title, adds 「聞き込み」 to the desk and three windows: the experiments,
// 「もし〜なら」 and the beliefs. The basic mode's screens are the same as before. Drawing only: the lists come from
// ui/ui_models.h and every rule is a command behind sim/public.h, which answers with a CommandError. world/state.h is never
// included here (the information wall, scripts/check_layers.py).
#include "ui/ui_app.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#include "platform/ui_style.h"
#include "sim/autoplay.h"
#include "sim/public.h"
#include "ui/ui_models.h"
#include "vendor/imgui/imgui.h"
#include "vendor/implot/implot.h"

namespace sm {
namespace {

constexpr int kSceneDays = 30;
constexpr int kResultSceneDays = 16;      // the mornings the scene experiment-result runs (a 14-day experiment is over by then)
constexpr int kExperimentRowsShown = 6;   // the rows of the experiments list before it scrolls
constexpr int kNoticesShown = 10;
constexpr float kMinTableHeight = 120.0f;   // a table is at least this high (the window scrolls when it has less room)
constexpr float kPendingHeight = 110.0f;    // the list of the orders not arrived yet
constexpr float kTitleKept = 80.0f;         // at least this much of a window's title bar stays on the display

enum class Window { Desk, Products, Orders, Books, Why, Staff, Flyer, Competitors, Experiments, WhatIf, Beliefs, Count };
constexpr int kWindowCount = static_cast<int>(Window::Count);
constexpr int kCausalWindowCount = 3;      // the windows only the causal mode has (tasks/m2): the last three of the list

const char* const kTitles[kWindowCount] = {"朝の机###desk", "商品と値札###products", "発注###orders", "帳簿###books", "なぜ？###why",
                                           "人の配置###staff", "チラシ###flyer", "競合の値段###competitors", "実験###experiments",
                                           "もし〜なら###whatif",
                                           "仮説の図###beliefs"};
const char* const kMenuLabels[kWindowCount] = {"朝の机", "商品と値札", "発注", "帳簿", "なぜ？", "人の配置", "チラシ", "競合の値段", "実験",
                                               "もし〜なら", "仮説の図"};

// A window's default place: left, top, width and height as shares of the display (1920x1080 is the base, detail-ui.md U1.3).
// The three columns do not overlap: the products and the orders on the left, the books and 「なぜ？」 in the middle, the desk
// on the right. All of them are below the menu bar. The numbers are for the eye to adjust.
// The causal mode's windows take the places of windows that are closed by default, except the experiments, which cover the
// products while it is open. None of them covers the desk.
struct RectF { float x, y, w, h; };
constexpr RectF kRects[kWindowCount] = {
    {0.7448f, 0.0444f, 0.2500f, 0.9481f},   // the desk
    {0.0042f, 0.0444f, 0.4802f, 0.4074f},   // the products
    {0.0042f, 0.4630f, 0.4802f, 0.5296f},   // the orders
    {0.4917f, 0.0444f, 0.2490f, 0.4074f},   // the books
    {0.4917f, 0.4630f, 0.2490f, 0.5296f},   // why
    {0.4917f, 0.0444f, 0.2490f, 0.4074f},   // the staff (the books' place; tasks/m1-staff-ui)
    {0.0042f, 0.4630f, 0.4802f, 0.5296f},   // the flyer (the orders' place; tasks/m1-flyer)
    {0.0042f, 0.4630f, 0.4802f, 0.5296f},   // the competitors (the orders' place, under the products; tasks/m1-compprice)
    {0.0042f, 0.0444f, 0.4802f, 0.6200f},   // the experiments (the products' place, and taller)
    {0.4917f, 0.4630f, 0.2490f, 0.5296f},   // the what-if (why's place)
    {0.4917f, 0.0444f, 0.2490f, 0.4074f},   // the beliefs (the books' place)
};

// The checked causes of a new experiment at first (kExperimentCovariates's order): the rain and the weekend.
constexpr std::array<bool, std::size(kExperimentCovariates)> kDefaultCauses = {true, false, true, false};

size_t indexOf(Window window) { return static_cast<size_t>(window); }

// The texts of the screens. The marks are drawn as shapes and every letter is one of the Japanese font's (no "★", no "→").

std::string yenText(Yen yen) {
    // The size as an unsigned number (the sign is put back in front): -(yen + 1) is safe for the smallest Yen too.
    const bool negative = yen < 0;
    const unsigned long long magnitude = negative ? static_cast<unsigned long long>(-(yen + 1)) + 1ULL
                                                  : static_cast<unsigned long long>(yen);
    unsigned long long rest = magnitude;
    std::string out;
    int count = 0;
    do {
        if (count > 0 && count % 3 == 0) out.insert(0, 1, ',');
        out.insert(0, 1, static_cast<char>('0' + rest % 10));
        rest /= 10;
        ++count;
    } while (rest > 0);
    if (negative) out.insert(0, 1, '-');
    return out;
}
std::string numberText(double value) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.0f", value);
    return std::string(buffer);
}
// A share as text: "+3.2%", "-1.0%", or "0.0%" when there is no change.
std::string percentText(double percent, int sign) {
    char buffer[48];
    if (sign == 0) std::snprintf(buffer, sizeof(buffer), "0.0%%");
    else std::snprintf(buffer, sizeof(buffer), "%+.1f%%", percent);
    return std::string(buffer);
}
// A quantity with one decimal: "812.4".
std::string decimalText(double value) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.1f", value);
    return std::string(buffer);
}
std::string dayLabel(int day) { return std::to_string(day + 1) + "日目"; }
// What 「もし〜なら」 was computed from, as one text: the beliefs' rows (the outlook is made again when they change).
std::string beliefsKey(const Beliefs& beliefs) {
    std::string out;
    for (const BeliefRow& row : beliefs.rows) {
        char buffer[192];
        std::snprintf(buffer, sizeof(buffer), "%s|%.17g|%.17g|%d;", row.effectId.c_str(), row.mean, row.sd, row.evidence);
        out += buffer;
    }
    return out;
}
// "a ・ b ・ c" of the parts that are there; a full-width space when none is (the line keeps its height).
std::string joined(const std::string& a, const std::string& b, const std::string& c) {
    std::string out;
    const std::string* parts[3] = {&a, &b, &c};
    for (const std::string* part : parts) {
        if (part->empty()) continue;
        if (!out.empty()) out += " ・ ";
        out += *part;
    }
    return out.empty() ? std::string("　") : out;
}

// The plot's money axis: whole yen below 10,000, man yen (万) from there.
int yenTickText(double value, char* buffer, int size, void*) {
    const int written = std::fabs(value) >= 10000.0
        ? std::snprintf(buffer, static_cast<size_t>(size), "%.1f万", value / 10000.0)
        : std::snprintf(buffer, static_cast<size_t>(size), "%.0f", value);
    return written > 0 ? written : 0;
}

// True when the input just drawn was left with Enter (which sends), not with a click somewhere else (which keeps the text only).
bool leftWithEnter() {
    return ImGui::IsItemDeactivated()
        && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false));
}

void drawStars(ImDrawList& draw, ImVec2 at, float height, int stars) {
    const float radius = height * 0.26f;
    const float step = height * 0.95f;
    const int full = (std::max)(0, (std::min)(5, stars));
    for (int i = 0; i < 5; ++i) {
        const ImVec2 centre(at.x + radius + step * static_cast<float>(i), at.y + height * 0.5f);
        if (i < full) draw.AddCircleFilled(centre, radius, uiTone(UiTone::Star));
        else draw.AddCircle(centre, radius, uiTone(UiTone::Muted));
    }
}

// One bar of the window 「なぜ？」: the row's share, to the right of the middle when the cause raises the value and to the left
// when it lowers it. scale is the largest share of the window (percent), so the bars can be compared.
void drawBar(const WhyRow& row, float scale, ImU32 colour) {
    const float height = ImGui::GetTextLineHeight();
    const float width = (std::max)(1.0f, ImGui::GetContentRegionAvail().x);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList& draw = *ImGui::GetWindowDrawList();
    const float middle = at.y + height * 0.5f;
    const float zero = at.x + width * 0.5f;
    const float size = width * 0.5f * (std::min)(1.0f, static_cast<float>(std::fabs(row.percent) / scale));
    draw.AddLine(ImVec2(zero, at.y + 3.0f), ImVec2(zero, at.y + height - 3.0f), uiTone(UiTone::Line));
    const float half = height * 0.3f;
    if (size >= 0.5f) {
        if (row.sign >= 0) draw.AddRectFilled(ImVec2(zero, middle - half), ImVec2(zero + size, middle + half), colour);
        else draw.AddRectFilled(ImVec2(zero - size, middle - half), ImVec2(zero, middle + half), colour);
    }
    ImGui::Dummy(ImVec2(width, height));   // the cell is as high as a line of text
}

struct Draft { int base = 0; int value = 0; };   // what was typed in an input, and the list's value it started from

class App final : public UiApp {
public:
    App(UiAppConfig config, GameData data) : config_(std::move(config)), data_(std::move(data)) { refreshAutoSave(); }

    void frame() override {
        drawn_.fill(false);
        if (game_) drawGame();
        else drawTitle();
    }

    // The capture's scenes (docs/detail-ui.md U6). A scene never writes the save folder: only the player's clicks do.
    bool prepareScene(const std::string& scene, std::string& error) override {
        resetUi();
        if (scene == "title") {
            game_.reset();
            return true;
        }
        if (scene == "desk-day1") {
            startGame(newSceneGame(data_));
            open_.fill(false);
            for (int w = 0; w < kWindowCount - kCausalWindowCount; ++w) open_[static_cast<size_t>(w)] = true;   // the basic mode's
            open_[indexOf(Window::Staff)] = false;   // five: the staff window takes the books' place (its own scene staff-day2)
            open_[indexOf(Window::Flyer)] = false;   // and the flyer the orders' (its own scene flyer-week)
            open_[indexOf(Window::Competitors)] = false;   // and the competitors too (competitors-day1)
            if (game_) return true;
            error = "scene desk-day1: the game could not be made";
        } else if (scene == "game-month") {
            startGame(newSceneGame(data_));
            if (game_) {
                for (int i = 0; i < kSceneDays; ++i) {
                    autoMorning(*game_, false, beliefSeed(*game_));
                    advance(*game_, AdvanceMode::OneDay);
                }
                open_[indexOf(Window::Books)] = true;
                open_[indexOf(Window::Why)] = true;
                whyProduct_ = topSeller();
                booksMonthFirst_ = true;   // the month of April is closed on day 30: its profit and loss
                return true;
            }
            error = "scene game-month: the game could not be made";
        } else if (scene == "markdown-week") {
            // A week with the fresh categories marked down 20% before closing; the products window shows the vegetables.
            startGame(newSceneGame(data_));
            if (game_) {
                for (const char* category : {"vegetable", "fruit", "meat", "fish", "deli", "dairy", "chilled", "bread"})
                    setMarkdown(*game_, category, 20);
                for (int i = 0; i < 7; ++i) {
                    autoMorning(*game_, true, beliefSeed(*game_));
                    advance(*game_, AdvanceMode::OneDay);
                }
                productsCategory_ = "vegetable";
                return true;
            }
            error = "scene markdown-week: the game could not be made";
        } else if (scene == "assort-day2") {
            // The second morning after a swap on the vegetables' shelf (tasks/m1-assort): the cabbage off, the leeks on and
            // ordered on day 0, so that they are in stock; the products window shows the vegetables.
            startGame(newSceneGame(data_));
            if (game_) {
                sceneSwapped_ = setShelved(*game_, "u_001", false).accepted && setShelved(*game_, "u_008", true).accepted
                             && placeOrder(*game_, "u_008", 40).accepted;
                autoMorning(*game_, true, beliefSeed(*game_));
                advance(*game_, AdvanceMode::OneDay);
                productsCategory_ = "vegetable";
                return true;
            }
            error = "scene assort-day2: the game could not be made";
        } else if (scene == "competitors-day1") {
            // The first morning: the competitors window on the beverages (all five stores sell them) under the products.
            startGame(newSceneGame(data_));
            if (game_) {
                open_[indexOf(Window::Orders)] = false;
                open_[indexOf(Window::Competitors)] = true;
                competitorsCategory_ = "beverage";
                productsCategory_ = "beverage";
                return true;
            }
            error = "scene competitors-day1: the game could not be made";
        } else if (scene == "supply-day61") {
            // The second morning of the fresh suppliers' price rise (days 60-120, tasks/m3-supply): the orders window shows the
            // risen cost and the button to the second supplier.
            startGame(newSceneGame(data_));
            if (game_) {
                for (int i = 0; i < 61; ++i) {
                    autoMorning(*game_, false, beliefSeed(*game_));
                    advance(*game_, AdvanceMode::OneDay);
                }
                return true;
            }
            error = "scene supply-day61: the game could not be made";
        } else if (scene == "supply-day201") {
            // The second morning of the processed foods' stockout (days 200-203, m3-supply review P1): their rows offer the
            // second supplier only.
            startGame(newSceneGame(data_));
            if (game_) {
                for (int i = 0; i < 201; ++i) {
                    autoMorning(*game_, false, beliefSeed(*game_));
                    advance(*game_, AdvanceMode::OneDay);
                }
                open_[indexOf(Window::Products)] = false;   // the orders window gets the whole column
                return true;
            }
            error = "scene supply-day201: the game could not be made";
        } else if (scene == "goals-month") {
            // The morning of day 61 (June 1): April and May closed, the goals tab of the books.
            startGame(newSceneGame(data_));
            if (game_) {
                for (int i = 0; i < 61; ++i) {
                    autoMorning(*game_, false, beliefSeed(*game_));
                    advance(*game_, AdvanceMode::OneDay);
                }
                open_[indexOf(Window::Books)] = true;
                booksGoalsFirst_ = true;
                return true;
            }
            error = "scene goals-month: the game could not be made";
        } else if (scene == "flyer-week") {
            // The middle of a flyer week: five sale items to two districts, planned on day 0 for days 4..10, seen on day 7.
            startGame(newSceneGame(data_));
            if (game_) {
                FlyerPlan plan;
                for (const ProductDef& p : data_.products) {
                    if (plan.items.size() == 5) break;
                    if (p.category == "meat" || p.category == "snack") plan.items.push_back(FlyerItem{p.id, p.basePrice * 85 / 100});
                }
                plan.districts = {data_.districts[0].id, data_.districts[1].id};
                sceneFlyerSent_ = setFlyer(*game_, plan).accepted;
                for (int i = 0; i < 7; ++i) {
                    autoMorning(*game_, true, beliefSeed(*game_));
                    advance(*game_, AdvanceMode::OneDay);
                }
                open_[indexOf(Window::Orders)] = false;
                open_[indexOf(Window::Flyer)] = true;
                return true;
            }
            error = "scene flyer-week: the game could not be made";
        } else if (scene == "staff-day2") {
            // The second morning: the staff window with yesterday's waits, beside the products and the orders.
            startGame(newSceneGame(data_));
            if (game_) {
                autoMorning(*game_, false, beliefSeed(*game_));
                advance(*game_, AdvanceMode::OneDay);
                open_[indexOf(Window::Staff)] = true;
                return true;
            }
            error = "scene staff-day2: the game could not be made";
        } else if (scene == "causal-day1") {
            // The first morning of the causal mode: the desk and its three windows, after one 「聞き込み」.
            startGame(newSceneGame(data_, GameMode::Causal));
            if (game_) {
                openCausalScene();
                sceneInquired_ = inquire(*game_).accepted;
                return true;
            }
            error = "scene causal-day1: the game could not be made";
        } else if (scene == "experiment-result") {
            startGame(newSceneGame(data_, GameMode::Causal));
            if (game_) {
                prepareExperimentResult();
                openCausalScene();
                return true;
            }
            error = "scene experiment-result: the game could not be made";
        } else {
            error = "scene not built yet: " + scene;
        }
        return false;
    }

    // A scene's own check after it was drawn. Empty: passed.
    std::vector<std::string> checkScene(const std::string& scene) override {
        std::vector<std::string> problems;
        const bool desk = scene == "desk-day1";
        const bool month = scene == "game-month";
        const bool causalDay = scene == "causal-day1";
        const bool result = scene == "experiment-result";
        const bool staff = scene == "staff-day2";
        const bool markdown = scene == "markdown-week";
        const bool flyer = scene == "flyer-week";
        const bool goals = scene == "goals-month";
        const bool assort = scene == "assort-day2";
        const bool rivals = scene == "competitors-day1";
        const bool supply = scene == "supply-day61";
        const bool stockout = scene == "supply-day201";
        if (!desk && !month && !causalDay && !result && !staff && !markdown && !flyer && !goals && !assort && !rivals && !supply && !stockout) return problems;
        if (!game_) {
            problems.push_back(scene + ": there is no game");
            return problems;
        }
        for (size_t w = 0; w < static_cast<size_t>(kWindowCount); ++w)
            if (open_[w] && !drawn_[w]) problems.push_back(scene + ": the window was not drawn: " + kTitles[w]);
        if ((desk || causalDay) && visibleStore(*game_).day != 0) problems.push_back(scene + ": the day is not the first one");
        if (desk && (!guide(*game_).visible || guide(*game_).cards.size() != 5u)) problems.push_back("desk-day1: the five guidance cards are not seen");
        if ((causalDay || result) && gameMode(*game_) != GameMode::Causal)
            problems.push_back(scene + ": the game is not in the causal mode");
        if (causalDay && !sceneInquired_) problems.push_back("causal-day1: the inquiry was refused");
        if (goals && monthResults(*game_).size() != 2u) problems.push_back("goals-month: April and May are not both closed");
        if (stockout) {
            // Every row of a product whose main supplier has the stockout picks the second supplier (never the stopped one).
            int rows = 0;
            bool stopped = false;
            for (const OrderRow& row : orderRows(data_, visibleStore(*game_), observations(*game_))) {
                if (row.choices.size() < 2 || !row.choices.front().stopped) continue;
                ++rows;
                const auto it = orderSupplier_.find(row.productId);
                stopped = stopped || row.choices[supplierIndex(row, it != orderSupplier_.end() ? it->second : 0)].stopped;
            }
            if (visibleStore(*game_).gameOver || visibleStore(*game_).day != 201 || rows == 0 || stopped)
                problems.push_back("supply-day201: the rows of the stopped supplier do not pick the second one");
        }
        if (supply) {
            // The vegetables' main supplier costs more than the standard, and the second supplier is offered.
            bool risen = false;
            for (const OrderRow& row : orderRows(data_, visibleStore(*game_), observations(*game_))) {
                const ProductDef* p = data_.product(row.productId);
                if (!p || p->supplier != "s01" || row.choices.size() < 2) continue;
                risen = risen || row.choices.front().unitCost > static_cast<Yen>(std::llround(static_cast<double>(p->basePrice) * p->costRate));
            }
            if (visibleStore(*game_).day != 61 || !risen) problems.push_back("supply-day61: the fresh suppliers' price rise is not seen");
        }
        if (rivals) {
            const CompetitorTable table = competitorTable(data_, visibleStore(*game_), "beverage");
            int cheaper = 0;
            for (const CompetitorPriceRow& row : table.rows) cheaper += row.cheaperStores;
            if (table.columns.size() != data_.competitors.size() || table.rows.empty() || cheaper == 0)
                problems.push_back("competitors-day1: the table has not every store, no product or no price below ours");
        }
        if (assort) {
            const VisibleStore store = visibleStore(*game_);
            if (!sceneSwapped_) problems.push_back("assort-day2: the swap was refused");
            if (store.offShelf.count("u_001") == 0 || store.offShelf.count("u_008") != 0 || store.stock.at("u_008") <= 0)
                problems.push_back("assort-day2: the cabbage is not off or the leeks are not on the shelf with stock");
        }
        if (flyer) {
            if (!sceneFlyerSent_) problems.push_back("flyer-week: the flyer was refused");
            if (visibleStore(*game_).flyerNow.startDay != 4) problems.push_back("flyer-week: no flyer this week");
        }
        if (markdown) {
            int sold = 0;
            for (const ProductDay& row : observations(*game_).products) sold += row.markdownSold;
            if (sold <= 0) problems.push_back("markdown-week: nothing was sold at the markdown");
            if (visibleStore(*game_).markdown.count("vegetable") == 0) problems.push_back("markdown-week: the vegetables have no markdown");
        }
        if (staff) {
            if (visibleStore(*game_).day != 1) problems.push_back("staff-day2: the day is not the second one");
            if (!staffModel(data_, visibleStore(*game_), observations(*game_)).hasYesterday)
                problems.push_back("staff-day2: there is no yesterday to show");
        }
        if (result) {
            const std::vector<ExperimentPlan>& plans = experiments(*game_);
            if (plans.empty()) {
                problems.push_back("experiment-result: there is no experiment");
            } else {
                // The experiment the scene began is the oldest one.
                const ExperimentPlan& plan = plans.front();
                if (!experimentFinished(*game_, plan.id)) problems.push_back("experiment-result: the experiment is not finished");
                if (!experimentResult(*game_, plan.id).ok) problems.push_back("experiment-result: the experiment has no result");
            }
        }
        if (month) {
            const ObsLog& obs = observations(*game_);
            const int days = static_cast<int>(obs.days.size());
            if (days != kSceneDays) problems.push_back("game-month: the log has " + std::to_string(days) + " days, not 30");
            const int lastDay = obs.days.empty() ? 0 : obs.days.back().day;
            if (!whyModel(data_, beliefs(*game_), obs, lastDay, std::string()).customers.available)
                problems.push_back("game-month: the customers' change cannot be explained");
            const LedgerTable month = monthTable(data_, obs);
            if (month.columns.empty() || month.columns.front() != "4月") problems.push_back("game-month: April is not closed");
        }
        return problems;
    }

    bool quitRequested() const override { return quit_; }

private:
    std::filesystem::path autoSavePath() const { return config_.saveDir / "auto.json"; }
    std::string autoSaveFile() const { return autoSavePath().u8string(); }

    void refreshAutoSave() {
        std::error_code ec;
        const bool found = std::filesystem::exists(autoSavePath(), ec);
        hasAutoSave_ = found && !ec;
    }

    // The open windows, the pickers and the drafts are the screens' own state: they start over with every game.
    void resetUi() {
        open_.fill(false);
        open_[indexOf(Window::Desk)] = true;
        open_[indexOf(Window::Products)] = true;
        open_[indexOf(Window::Orders)] = true;
        productsCategory_.clear();
        whyProduct_.clear();
        priceDrafts_.clear();
        orderDrafts_.clear();
        titleMessage_.clear();
        productsMessage_.clear();
        ordersMessage_.clear();
        deskMessage_.clear();
        staffMessage_.clear();
        flyerMessage_.clear();
        flyerDraft_.clear();
        flyerDistricts_.clear();
        flyerCategory_.clear();
        competitorsCategory_.clear();
        orderSupplier_.clear();
        flyerProduct_.clear();
        flyerPrice_ = 0;
        // The causal mode's windows (their forms are never shown in the basic mode).
        experimentsCategory_.clear();
        experimentsProduct_.clear();
        experimentPrice_ = Draft{};
        experimentDays_ = 14;
        experimentLottery_ = true;
        experimentCauses_ = kDefaultCauses;
        selectedExperiment_.clear();
        experimentsMessage_.clear();
        whatIfProduct_.clear();
        whatIfPrice_ = Draft{};
        whatIfKey_.clear();
        whatIfResult_ = WhatIfResult{};
        sceneInquired_ = false;
        sceneFlyerSent_ = false;
        sceneSwapped_ = false;
    }
    void startGame(GamePtr game) {
        game_ = std::move(game);
        resetUi();
    }
    void toTitle() {
        game_.reset();
        resetUi();
        refreshAutoSave();
    }

    void showOnDesk(const std::string& text, bool error) {
        deskMessage_ = text;
        deskError_ = error;
    }
    // A window's last line: the answer to the last command.
    void show(const std::string& text, bool error) const {
        if (text.empty()) return;
        if (error) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
        ImGui::TextWrapped("%s", text.c_str());
        if (error) ImGui::PopStyleColor();
    }

    // Saves to <saveDir>/auto.json: after a day ran, or from the menu. False with the reason on the desk. A save that cannot be
    // read is never replaced: the game only starts from a save that was read (loadAutoSave).
    bool save() {
        std::error_code ec;
        std::filesystem::create_directories(config_.saveDir, ec);
        std::string error;
        // A save this run did not read (another version, other data, broken) is never overwritten (AGENTS.md section 3): before
        // the first write it is moved aside to auto.unreadable-<n>.json.
        if (!autoSaveChecked_) {
            if (std::filesystem::exists(autoSavePath(), ec) && !loadGame(data_, autoSaveFile(), error)) {
                bool moved = false;
                for (int n = 1; n < 1000 && !moved; ++n) {
                    const auto aside = config_.saveDir / ("auto.unreadable-" + std::to_string(n) + ".json");
                    if (std::filesystem::exists(aside, ec)) continue;
                    std::filesystem::rename(autoSavePath(), aside, ec);
                    if (ec) break;
                    showOnDesk("読めない保存を " + aside.filename().u8string() + " に移しました。", false);
                    moved = true;
                }
                if (!moved) { showOnDesk("読めない保存を移せないため、保存しませんでした。", true); return false; }
            }
            autoSaveChecked_ = true;
            error.clear();
        }
        if (saveGame(*game_, autoSaveFile(), error)) {
            hasAutoSave_ = true;
            return true;
        }
        showOnDesk("保存ができませんでした。" + error, true);
        return false;
    }

    void advanceGame(AdvanceMode mode) {
        const int days = advance(*game_, mode);
        if (days > 0) save();
        else if (!visibleStore(*game_).gameOver) showOnDesk("進みませんでした。", false);
    }

    void autoOrder() {
        autoMorning(*game_, false, beliefSeed(*game_));
        showOnDesk("おまかせで発注しました。", false);
    }

    // --- The causal mode (tasks/m2). The basic mode never calls these. ---

    void openCausalScene() {
        open_.fill(false);
        open_[indexOf(Window::Desk)] = true;
        open_[indexOf(Window::Experiments)] = true;
        open_[indexOf(Window::WhatIf)] = true;
        open_[indexOf(Window::Beliefs)] = true;
    }

    // The product of a category that seems to sell the most: the most units per buyer, then the highest base appeal, then the
    // first in product id order (products.json). For the first morning, when no day is recorded yet. Empty: no such product.
    std::string promisingProduct(const std::string& categoryId) const {
        const ProductDef* best = nullptr;
        for (const ProductDef& product : data_.products) {
            if (product.category != categoryId) continue;
            const bool better = !best || product.unitsPerBuyer > best->unitsPerBuyer
                                || (product.unitsPerBuyer == best->unitsPerBuyer && product.baseUtility > best->baseUtility);
            if (better) best = &product;
        }
        return best ? best->id : std::string();
    }

    // The scene experiment-result (docs/detail-ui.md U6.3): on the first morning an experiment on the chilled product that
    // seems to sell the most (0.8 of its price tag, 14 days, by lottery, with the rain and the weekend), then 16 mornings like
    // a player's (the automatic orders, 「聞き込み」, one day), and the estimate taken into the beliefs.
    void prepareExperimentResult() {
        const std::string product = promisingProduct("chilled");
        const ProductDef* def = data_.product(product);
        if (!def) return;
        const Yen price = priceTagOf(visibleStore(*game_), *def);
        ExperimentPlan plan;
        plan.productId = product;
        plan.testPrice = priceTimes(price, 8);
        plan.days = 14;
        plan.assignment = Assignment::Lottery;
        plan.covariates = {kExperimentCovariates[0], kExperimentCovariates[2]};   // the rain and the weekend (kDefaultCauses)
        startExperiment(*game_, plan);
        for (int i = 0; i < kResultSceneDays; ++i) {
            autoMorning(*game_, false, beliefSeed(*game_));
            inquire(*game_);
            advance(*game_, AdvanceMode::OneDay);
        }
        const std::vector<ExperimentPlan>& plans = experiments(*game_);
        if (!plans.empty()) {
            selectedExperiment_ = plans.front().id;   // the experiment the scene began is the oldest one
            adoptEstimate(*game_, plans.front().id);
        }
        // The form of a new experiment and 「もし〜なら」 (at 0.9 of the price tag) show the same product.
        experimentsCategory_ = def->category;
        experimentsProduct_ = product;
        whatIfProduct_ = product;
        const Yen now = priceTagOf(visibleStore(*game_), *def);
        whatIfPrice_.base = static_cast<int>(now);
        whatIfPrice_.value = static_cast<int>(priceTimes(now, 9));
    }

    // 「聞き込み」: the answer is a notice on the desk; a refusal is the desk's last line.
    void inquireNow() {
        const CommandReceipt receipt = inquire(*game_);
        showOnDesk(receipt.accepted ? std::string("聞き込みました。") : refusal(receipt.error), !receipt.accepted);
    }

    // Sends the form of a new experiment. The game sets its id, its first day and the price it starts from.
    void sendExperiment() {
        ExperimentPlan plan;
        plan.productId = experimentsProduct_;
        plan.testPrice = experimentPrice_.value;
        plan.days = experimentDays_;
        plan.assignment = experimentLottery_ ? Assignment::Lottery : Assignment::Alternate;
        for (size_t i = 0; i < experimentCauses_.size(); ++i) {
            if (experimentCauses_[i]) plan.covariates.push_back(kExperimentCovariates[i]);
        }
        const CommandReceipt receipt = startExperiment(*game_, plan);
        experimentsError_ = !receipt.accepted;
        if (receipt.accepted) {
            selectedExperiment_.clear();   // the list then follows the newest experiment, this one
            experimentsMessage_ = "実験を始めました。";
        } else {
            experimentsMessage_ = refusal(receipt.error);
        }
    }

    // 「仮説の図に取り込む」: once per finished experiment (the game refuses every other case).
    void takeEstimate(const std::string& id) {
        const CommandReceipt receipt = adoptEstimate(*game_, id);
        experimentsError_ = !receipt.accepted;
        experimentsMessage_ = receipt.accepted ? std::string("仮説の図に取り込みました。") : refusal(receipt.error);
    }

    // The combo that chooses a product: 「商品を選んでください」 until one is. categoryId: only the products of that category
    // (empty: every product). picked is the chosen product's id. True when it was just changed.
    bool productCombo(const char* id, std::string& picked, const std::string& categoryId) {
        const float em = ImGui::GetFontSize();
        const ProductDef* chosen = picked.empty() ? nullptr : data_.product(picked);
        const char* preview = "商品を選んでください";
        std::string label;
        if (chosen) {
            label = chosen->name.empty() ? chosen->id : chosen->name;
            preview = label.c_str();
        }
        ImGui::SetNextItemWidth((std::min)(ImGui::GetContentRegionAvail().x, em * 20.0f));
        if (!ImGui::BeginCombo(id, preview)) return false;
        bool changed = false;
        for (const ProductDef& product : data_.products) {
            if (!categoryId.empty() && product.category != categoryId) continue;
            const std::string text = std::string(product.name.empty() ? product.id : product.name) + "##" + product.id;
            if (ImGui::Selectable(text.c_str(), chosen == &product) && product.id != picked) {
                picked = product.id;
                changed = true;
            }
        }
        ImGui::EndCombo();
        return changed;
    }

    // The reason of a refused command, never empty.
    std::string refusal(CommandError error) const {
        const std::string text = commandErrorText(error);
        return text.empty() ? std::string("できませんでした。") : text;
    }

    // Sends a typed price. The draft goes back to the price tag whatever the answer (docs/detail-ui.md U1.4).
    void sendPrice(const std::string& productId, Draft& draft, Yen priceTag) {
        const Yen sent = static_cast<Yen>(draft.value);
        const CommandReceipt receipt = setPrice(*game_, productId, sent);
        const Yen now = receipt.accepted ? sent : priceTag;
        draft.base = static_cast<int>(now);
        draft.value = static_cast<int>(now);
        productsMessage_ = receipt.accepted ? std::string("決まりました。") : refusal(receipt.error);
        productsError_ = !receipt.accepted;
    }

    // Sends a typed order. The draft goes back to the suggestion.
    // The supplier picked for the row (tasks/m3-supply): the main one unless the player switched to the second.
    const SupplierChoice* pickedSupplier(const OrderRow& row) const {
        if (row.choices.empty()) return nullptr;
        const auto it = orderSupplier_.find(row.productId);
        return &row.choices[supplierIndex(row, it != orderSupplier_.end() ? it->second : 0)];   // never one in a stockout
    }
    void sendOrder(const OrderRow& row, Draft& draft) {
        const SupplierChoice* supplier = pickedSupplier(row);
        const CommandReceipt receipt = placeOrder(*game_, row.productId, draft.value, supplier ? supplier->id : std::string());
        const int minQty = supplier ? supplier->minQty : row.minQty;
        ordersError_ = !receipt.accepted;
        if (receipt.accepted) {
            ordersMessage_ = "発注しました。";
        } else if ((receipt.error == CommandError::TooSmall || receipt.error == CommandError::BadValue) && minQty > 1) {
            ordersMessage_ = refusal(receipt.error) + "この品は " + std::to_string(minQty) + " 個ずつで発注できます。";
        } else {
            ordersMessage_ = refusal(receipt.error);
        }
        draft.base = suggestFor(row, supplier);
        draft.value = draft.base;
    }

    // Begins a window at its default place the first time it is drawn (a share of the display, detail-ui.md U1.3); the place
    // is the player's afterwards (imgui.ini). End it with ImGui::End().
    bool beginWindow(Window window) {
        const size_t w = indexOf(window);
        const RectF& r = kRects[w];
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        const float width = (std::min)(std::floor(r.w * display.x), display.x);
        const float height = (std::min)(std::floor(r.h * display.y), display.y);
        const float x = (std::max)(0.0f, (std::min)(std::floor(r.x * display.x), display.x - kTitleKept));
        const float y = (std::max)(0.0f, (std::min)(std::floor(r.y * display.y), display.y - kTitleKept));
        ImGui::SetNextWindowPos(ImVec2(x, y), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_FirstUseEver);
        drawn_[w] = true;
        return uiBegin(kTitles[w], &open_[w]);
    }

    // The title screen: begin in the basic mode or in the causal mode (a new game with the clock as its seed), go on (the
    // automatic save), or quit.
    void drawTitle() {
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(size);
        ImGui::Begin("題名###title", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground);
        ImGui::PushFont(uiTitleFont(), 96.0f);   // without the title face: the main face at 96 px
        const char* title = "Super";
        const ImVec2 t = ImGui::CalcTextSize(title);
        ImGui::SetCursorPos(ImVec2((size.x - t.x) * 0.5f, size.y * 0.30f));
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(uiGold()), "%s", title);
        ImGui::PopFont();
        const char* sub = "スーパーマーケット経営シミュレーション";
        const ImVec2 s = ImGui::CalcTextSize(sub);
        ImGui::SetCursorPos(ImVec2((size.x - s.x) * 0.5f, size.y * 0.30f + t.y + 16.0f));
        ImGui::TextUnformatted(sub);

        const float w = 280.0f;
        const float buttonHeight = 44.0f;
        float row = size.y * 0.56f;
        const auto begin = [&](const char* label, GameMode mode) {
            ImGui::SetCursorPos(ImVec2((size.x - w) * 0.5f, row));
            row += buttonHeight + 10.0f;
            if (ImGui::Button(label, ImVec2(w, buttonHeight))) {
                if (mode == GameMode::Causal) {
                    const auto problems = causalDataProblems(data_);
                    if (!problems.empty()) { titleMessage_ = "因果モードのデータに問題があります。" + problems.front(); return; }
                }
                startGame(newGameFromClock(data_, mode));
                if (!game_) titleMessage_ = "ゲームを始められませんでした。";
            }
        };
        begin("はじめる（基本モード）", GameMode::Basic);
        begin("はじめる（因果モード）", GameMode::Causal);
        ImGui::SetCursorPos(ImVec2((size.x - w) * 0.5f, row));
        ImGui::BeginDisabled(!hasAutoSave_);
        if (ImGui::Button("つづきから", ImVec2(w, buttonHeight))) loadAutoSave();
        ImGui::EndDisabled();
        row += buttonHeight + 10.0f;
        if (!titleMessage_.empty()) {
            ImGui::SetCursorPos(ImVec2((size.x - w * 1.5f) * 0.5f, row));
            show(titleMessage_, true);
            row += ImGui::GetTextLineHeightWithSpacing() * 2.0f;
        }
        ImGui::SetCursorPos(ImVec2((size.x - w) * 0.5f, row));
        if (ImGui::Button("終わる", ImVec2(w, buttonHeight))) quit_ = true;
        ImGui::End();
    }

    // 「つづきから」: the game starts only when the automatic save was read. The save is left as it is when it was not.
    void loadAutoSave() {
        std::string error;
        GamePtr game = loadGame(data_, autoSaveFile(), error);
        if (game) {
            autoSaveChecked_ = true;
            startGame(std::move(game));
            titleMessage_.clear();
        } else {
            titleMessage_ = "つづきからを読めませんでした。" + error;
        }
    }

    // The product that sold the most units on the latest recorded day and is on the shelf now (ties: the first in product id
    // order; with nothing on the shelf that sold, the best seller of all). The scene game-month shows its breakdown.
    std::string topSeller() const {
        const std::vector<ProductRow> rows = productRows(data_, visibleStore(*game_), observations(*game_), std::string());
        std::string best, bestStocked;
        int bestSold = -1;
        int bestStockedSold = -1;
        for (const ProductRow& row : rows) {
            if (row.soldYesterday > bestSold) {
                bestSold = row.soldYesterday;
                best = row.productId;
            }
            if (row.stock > 0 && row.soldYesterday > bestStockedSold) {
                bestStockedSold = row.soldYesterday;
                bestStocked = row.productId;
            }
        }
        return bestStocked.empty() ? best : bestStocked;
    }

    // False: the player went back to the title and the game is gone.
    bool drawMenuBar() {
        if (!ImGui::BeginMainMenuBar()) return true;
        if (ImGui::BeginMenu("窓")) {
            // The causal mode's windows (the last ones of the list) are offered there only.
            const size_t count = gameMode(*game_) == GameMode::Causal
                                    ? static_cast<size_t>(kWindowCount)
                                    : static_cast<size_t>(kWindowCount - kCausalWindowCount);
            for (size_t w = 0; w < count; ++w) ImGui::MenuItem(kMenuLabels[w], nullptr, &open_[w]);
            ImGui::EndMenu();
        }
        if (ImGui::MenuItem("保存")) {
            if (save()) showOnDesk("保存しました。", false);
        }
        const bool leave = ImGui::MenuItem("題名へ");
        ImGui::EndMainMenuBar();
        if (!leave) return true;
        toTitle();
        return false;
    }

    void drawGame() {
        if (!drawMenuBar()) return;
        // The desk is drawn last, so it is in front of the others when the player drags one of them onto it.
        const VisibleStore store = visibleStore(*game_);
        const ObsLog& obs = observations(*game_);
        if (open_[indexOf(Window::Products)]) drawProducts(store, obs);
        if (open_[indexOf(Window::Orders)]) drawOrders(store, obs);
        if (open_[indexOf(Window::Books)]) drawBooks(obs);
        if (open_[indexOf(Window::Why)]) drawWhy(obs);
        if (open_[indexOf(Window::Staff)]) drawStaff(store, obs);
        if (open_[indexOf(Window::Flyer)]) drawFlyer(store);
        if (open_[indexOf(Window::Competitors)]) drawCompetitors(store);
        // The causal mode's windows. The menu does not offer them and no scene opens them in the basic mode; the mode is
        // asked all the same, so they are never drawn there.
        if (gameMode(*game_) == GameMode::Causal) {
            if (open_[indexOf(Window::Experiments)]) drawExperiments(store);
            if (open_[indexOf(Window::WhatIf)]) drawWhatIf(store, obs);
            if (open_[indexOf(Window::Beliefs)]) drawBeliefs();
        }
        if (open_[indexOf(Window::Desk)]) drawDesk(store);
    }

    // 朝の机 (detail-ui.md U2.1): the day, the money, the reputation, the day's buttons, and the notices (the newest first).
    // The causal mode (tasks/m2) shows its name under the date and adds 「聞き込み」.
    void drawDesk(const VisibleStore& store) {
        if (beginWindow(Window::Desk)) {
            const bool causal = gameMode(*game_) == GameMode::Causal;
            ImGui::TextUnformatted(store.dateText.c_str());
            if (causal) ImGui::TextUnformatted("因果モード");
            const bool broke = store.cash <= 0;
            if (broke) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
            ImGui::Text("資金 %s 円", yenText(store.cash).c_str());
            if (broke) ImGui::PopStyleColor();
            const float lineHeight = ImGui::GetTextLineHeight();
            ImGui::TextUnformatted("評判");
            ImGui::SameLine();
            drawStars(*ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), lineHeight, store.reputationStars);
            ImGui::Dummy(ImVec2(lineHeight * 5.2f, lineHeight));
            ImGui::Separator();

            if (store.gameOver) {
                ImGui::TextUnformatted("経営は終わりです");
                const std::string ending = goalsModel(*game_).end;   // the scenario's end or the cash (tasks/m1-goals)
                if (!ending.empty()) ImGui::TextWrapped("%s", ending.c_str());
                if (ImGui::Button("題名へ", ImVec2(-FLT_MIN, ImGui::GetFrameHeight()))) {
                    toTitle();
                    ImGui::End();
                    return;
                }
            } else {
                if (ImGui::Button("1日進める")) advanceGame(AdvanceMode::OneDay);
                ImGui::SameLine();
                if (ImGui::Button("週末まで")) advanceGame(AdvanceMode::ToWeekEnd);
                ImGui::SameLine();
                if (ImGui::Button("次の知らせまで")) advanceGame(AdvanceMode::ToNextNotice);
                if (ImGui::Button("おまかせ発注", ImVec2(-FLT_MIN, ImGui::GetFrameHeight()))) autoOrder();
                if (ImGui::Button("人の配置", ImVec2(-FLT_MIN, ImGui::GetFrameHeight()))) open_[indexOf(Window::Staff)] = true;
                if (ImGui::Button("チラシ", ImVec2(-FLT_MIN, ImGui::GetFrameHeight()))) {
                    open_[indexOf(Window::Flyer)] = true;
                    open_[indexOf(Window::Orders)] = false;   // the two share a place
                    open_[indexOf(Window::Competitors)] = false;
                }
                if (ImGui::Button("競合の値段", ImVec2(-FLT_MIN, ImGui::GetFrameHeight()))) {
                    open_[indexOf(Window::Competitors)] = true;
                    open_[indexOf(Window::Orders)] = false;   // the three share a place
                    open_[indexOf(Window::Flyer)] = false;
                }
                // Once a morning (the game refuses the second time).
                if (causal && ImGui::Button("聞き込み", ImVec2(-FLT_MIN, ImGui::GetFrameHeight()))) inquireNow();
            }
            show(deskMessage_, deskError_);
            drawGuide();

            ImGui::Separator();
            ImGui::TextUnformatted("今日の知らせ");
            const std::vector<Notice>& all = notices(*game_);
            if (all.empty()) {
                ImGui::TextDisabled("今日の知らせはありません");
            } else {
                int shown = 0;
                for (auto it = all.rbegin(); it != all.rend() && shown < kNoticesShown; ++it, ++shown) {
                    if (it->stop) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Amber));
                    ImGui::TextWrapped("%s  %s", dayLabel(it->day).c_str(), it->text.c_str());
                    if (it->stop) ImGui::PopStyleColor();
                }
                const int rest = static_cast<int>(all.size()) - shown;
                if (rest > 0) ImGui::TextDisabled("（ほかに %d 件）", rest);
            }
        }
        ImGui::End();
    }

    // 人の配置 (detail-ui.md U2.5, tasks/m1-staff-ui): the business hours, the people by band and role with buttons to change
    // them, the day's labor, and yesterday's waits and shelf gaps. Every change is a command; a refusal is said in the window.
    void drawStaff(const VisibleStore& store, const ObsLog& obs) {
        const bool visible = beginWindow(Window::Staff);
        if (visible) {
            const StaffModel model = staffModel(data_, store, obs);
            const auto answer = [this](CommandReceipt receipt) {
                staffMessage_ = receipt.accepted ? std::string() : commandErrorText(receipt.error);
            };
            ImGui::TextUnformatted("営業の時間");
            ImGui::SameLine();
            const float comboWidth = ImGui::GetFontSize() * 5.0f;
            ImGui::SetNextItemWidth(comboWidth);
            if (ImGui::BeginCombo("##open", clockText(model.openMinute).c_str())) {
                for (int minute : model.openChoices)
                    if (ImGui::Selectable(clockText(minute).c_str(), minute == model.openMinute))
                        answer(setBusinessHours(*game_, minute, model.closeMinute));
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            ImGui::TextUnformatted("〜");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(comboWidth);
            if (ImGui::BeginCombo("##close", clockText(model.closeMinute).c_str())) {
                for (int minute : model.closeChoices)
                    if (ImGui::Selectable(clockText(minute).c_str(), minute == model.closeMinute))
                        answer(setBusinessHours(*game_, model.openMinute, minute));
                ImGui::EndCombo();
            }

            if (ImGui::BeginTable("staff", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("時間帯");
                ImGui::TableSetupColumn("レジ");
                ImGui::TableSetupColumn("品出し");
                ImGui::TableHeadersRow();
                for (int b = 0; b < 3; ++b) {
                    const StaffBand& band = model.bands[b];
                    ImGui::PushID(b);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(band.label.c_str());
                    for (int role = 0; role < 2; ++role) {
                        ImGui::TableNextColumn();
                        ImGui::PushID(role);
                        const int count = role == 0 ? band.registers : band.stockers;
                        const auto set = [&](int to) {
                            answer(role == 0 ? setRegisters(*game_, b, to) : setStockers(*game_, b, to));
                        };
                        if (ImGui::SmallButton("-") && count > 0) set(count - 1);
                        ImGui::SameLine();
                        const bool red = role == 0 && band.noRegister;
                        if (red) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
                        ImGui::Text("%d 人", count);
                        if (red) ImGui::PopStyleColor();
                        ImGui::SameLine();
                        if (ImGui::SmallButton("+")) set(count + 1);
                        ImGui::PopID();
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            const bool noRegister = model.bands[0].noRegister || model.bands[1].noRegister || model.bands[2].noRegister;
            if (noRegister) {
                ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
                ImGui::TextWrapped("レジが0人の時間帯があります。その時間帯は誰も買えません。");
                ImGui::PopStyleColor();
            }
            ImGui::Text("この配置に要る人数 %d 人（従業員 %d 人、1人1日 %d 時間まで）", model.peopleNeeded, model.staffCount,
                        store.maxHoursPerDay);
            ImGui::Text("今日の人件費の見込み %s 円", yenText(model.laborToday).c_str());
            show(staffMessage_, true);

            ImGui::Separator();
            if (!model.hasYesterday) {
                ImGui::TextDisabled("昨日の待ちと品出しは、1日進めると出ます");
            } else {
                ImGui::TextUnformatted("昨日のレジの待ち（平均）");
                for (const StaffBand& band : model.bands) {
                    if (band.hours <= 0.0) continue;
                    ImGui::BulletText("%s  %.1f 分", band.label.c_str(), band.waitMinutes);
                }
                if (model.waitedTooLongYesterday > 0) ImGui::Text("待ちきれなかった客 %d 人", model.waitedTooLongYesterday);
                else ImGui::TextUnformatted("待ちきれなかった客はいません");
                if (model.shelfGaps.empty()) {
                    ImGui::TextUnformatted("品出しは追いついていました");
                } else {
                    ImGui::TextUnformatted("品出しが追いつかなかった売り場");
                    for (const ShelfGapRow& row : model.shelfGaps) ImGui::BulletText("%s  %d%%", row.categoryLabel.c_str(), row.percent);
                }
            }
        }
        ImGui::End();
    }

    // 競合の値段 (tasks/m1-compprice): the category's products on our shelf, our price tag and the five nearby stores' prices.
    // A price below ours is in amber; a store that does not sell the category shows 「－」. M1's tables do not move.
    void drawCompetitors(const VisibleStore& store) {
        const bool visible = beginWindow(Window::Competitors);
        if (visible) {
            const float em = ImGui::GetFontSize();
            if (competitorsCategory_.empty() && !data_.categories.empty()) competitorsCategory_ = data_.categories.front().id;
            const CategoryDef* picked = data_.category(competitorsCategory_);
            ImGui::SetNextItemWidth((std::min)(ImGui::GetContentRegionAvail().x, em * 12.0f));
            if (ImGui::BeginCombo("##competitorsCategory", picked ? picked->label.c_str() : "")) {
                for (const CategoryDef& c : data_.categories)
                    if (ImGui::Selectable((c.label + "##" + c.id).c_str(), picked == &c)) competitorsCategory_ = c.id;
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            ImGui::TextDisabled("近くの店の今週の値段（棚にある商品。自店より安い値段は色つき、「特」は今週の特売）");
            const CompetitorTable table = competitorTable(data_, store, competitorsCategory_);
            const int columns = 2 + static_cast<int>(table.columns.size());
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float notesHeight = ImGui::GetTextLineHeightWithSpacing() * static_cast<float>(table.columns.size());
            const float tableHeight = (std::max)(kMinTableHeight, avail.y - notesHeight - ImGui::GetStyle().ItemSpacing.y);
            const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY;
            if (ImGui::BeginTable("competitors", columns, flags, ImVec2((std::max)(50.0f, avail.x), tableHeight))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("商品", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("自店", ImGuiTableColumnFlags_WidthFixed, em * 3.6f);
                for (const CompetitorColumn& column : table.columns)
                    ImGui::TableSetupColumn((column.name + "\n" + column.distance).c_str(), ImGuiTableColumnFlags_WidthFixed, em * 5.4f);
                ImGui::TableHeadersRow();
                const ImVec4 cheaper = ImGui::ColorConvertU32ToFloat4(uiTone(UiTone::Amber));
                for (const CompetitorPriceRow& row : table.rows) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(row.name.c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(yenText(row.ours).c_str());
                    for (std::size_t k = 0; k < row.prices.size(); ++k) {
                        const Yen price = row.prices[k];
                        // 「特」 after the price: the store holds a sale on the category this week (tasks/m3-rivals B2).
                        const std::string text = price > 0 ? yenText(price) + (row.onSale[k] ? " 特" : "") : std::string();
                        ImGui::TableNextColumn();
                        if (price <= 0) ImGui::TextDisabled("－");
                        else if (price < row.ours) ImGui::TextColored(cheaper, "%s", text.c_str());
                        else ImGui::TextUnformatted(text.c_str());
                    }
                }
                ImGui::EndTable();
            }
            // Each store's week, then its way (the strategy) in a tooltip (tasks/m3-rivals B2).
            for (const CompetitorColumn& column : table.columns) {
                if (column.open) ImGui::Text("%s：%s", column.name.c_str(), column.week.c_str());
                else ImGui::TextDisabled("%s：%s", column.name.c_str(), column.week.c_str());
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", column.strategy.c_str());
            }
        }
        ImGui::End();
    }

    // チラシ (detail-ui.md U2.6, tasks/m1-flyer): this week's and next week's flyers, and a draft of next week's: the items with
    // their sale prices, the districts, the cost, and the buttons that send it or call it off.
    void drawFlyer(const VisibleStore& store) {
        const bool visible = beginWindow(Window::Flyer);
        if (visible) {
            const std::string now = flyerLine(data_, store.flyerNow), next = flyerLine(data_, store.flyerNext);
            ImGui::Text("今週のチラシ：%s", now.empty() ? "なし" : now.c_str());
            ImGui::Text("次の週のチラシ：%s", next.empty() ? "なし" : next.c_str());
            ImGui::Separator();
            ImGui::Text("次の週（%s から）のチラシを作る", dateText(data_.calendar, nextFlyerStart(*game_)).c_str());
            if (flyerDraft_.empty() && flyerDistricts_.empty() && store.flyerNext.startDay >= 0) {   // start from the planned one
                flyerDraft_ = store.flyerNext.items;
                flyerDistricts_ = store.flyerNext.districts;
            }

            // Adding an item: the category, the product and the sale price (the base price at first).
            const float em = ImGui::GetFontSize();
            const CategoryDef* category = flyerCategory_.empty() ? nullptr : data_.category(flyerCategory_);
            ImGui::SetNextItemWidth(em * 8.0f);
            if (ImGui::BeginCombo("##flyerCategory", category ? category->label.c_str() : "売り場を選ぶ")) {
                for (const CategoryDef& c : data_.categories)
                    if (ImGui::Selectable((c.label + "##" + c.id).c_str(), category == &c)) {
                        flyerCategory_ = c.id;
                        flyerProduct_.clear();
                    }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            const ProductDef* product = flyerProduct_.empty() ? nullptr : data_.product(flyerProduct_);
            ImGui::SetNextItemWidth(em * 12.0f);
            if (ImGui::BeginCombo("##flyerProduct", product ? product->name.c_str() : "品を選ぶ")) {
                for (const ProductDef& p : data_.products) {
                    if (p.category != flyerCategory_ || store.offShelf.count(p.id) != 0) continue;   // on the shelf only (m1-assort)
                    if (ImGui::Selectable((p.name + "##" + p.id).c_str(), product == &p)) {
                        flyerProduct_ = p.id;
                        flyerPrice_ = static_cast<int>(p.basePrice);
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            ImGui::SetNextItemWidth(em * 5.0f);
            ImGui::InputInt("円##flyerPrice", &flyerPrice_, 0);
            ImGui::SameLine();
            const bool full = static_cast<int>(flyerDraft_.size()) >= data_.store.flyerMaxItems;
            ImGui::BeginDisabled(!product || full);
            if (ImGui::Button("足す") && product) {
                bool listed = false;
                for (FlyerItem& item : flyerDraft_)
                    if (item.productId == product->id) { item.price = flyerPrice_; listed = true; }
                if (!listed) flyerDraft_.push_back(FlyerItem{product->id, flyerPrice_});
            }
            ImGui::EndDisabled();
            if (full) ImGui::TextDisabled("品を足せません（1週間に %d 品まで）", data_.store.flyerMaxItems);

            if (flyerDraft_.empty()) {
                ImGui::TextDisabled("特売の品はまだありません");
            } else if (ImGui::BeginTable("flyerItems", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
                ImGui::TableSetupColumn("品", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("基準", ImGuiTableColumnFlags_WidthFixed, em * 3.6f);
                ImGui::TableSetupColumn("特売", ImGuiTableColumnFlags_WidthFixed, em * 3.6f);
                ImGui::TableSetupColumn("外す", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoHeaderLabel, em * 3.0f);
                ImGui::TableHeadersRow();
                for (std::size_t i = 0; i < flyerDraft_.size(); ++i) {
                    const ProductDef* p = data_.product(flyerDraft_[i].productId);
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(p ? p->name.c_str() : flyerDraft_[i].productId.c_str());
                    ImGui::TableNextColumn();
                    ImGui::Text("%lld", static_cast<long long>(p ? p->basePrice : 0));
                    ImGui::TableNextColumn();
                    ImGui::Text("%lld", static_cast<long long>(flyerDraft_[i].price));
                    ImGui::TableNextColumn();
                    ImGui::PushID(static_cast<int>(i));
                    if (ImGui::SmallButton("外す")) {
                        flyerDraft_.erase(flyerDraft_.begin() + static_cast<std::ptrdiff_t>(i));
                        ImGui::PopID();
                        break;
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }

            ImGui::TextUnformatted("配る地区");
            for (const DistrictDef& d : data_.districts) {
                const auto at = std::find(flyerDistricts_.begin(), flyerDistricts_.end(), d.id);
                bool on = at != flyerDistricts_.end();
                double households = 0.0;
                for (const auto& [segment, count] : d.households) households += count;
                ImGui::SameLine();
                if (ImGui::Checkbox((d.label + "（" + std::to_string(static_cast<long long>(households)) + "世帯）##" + d.id).c_str(), &on)) {
                    if (on) flyerDistricts_.push_back(d.id);
                    else flyerDistricts_.erase(at);
                }
            }
            ImGui::Text("費用の見込み %s 円", yenText(flyerCost(data_, flyerDistricts_)).c_str());
            const bool ready = !flyerDraft_.empty() && !flyerDistricts_.empty();
            if (!flyerDraft_.empty() && flyerDistricts_.empty()) ImGui::TextDisabled("配る地区を選んでください");
            const auto answer = [this](CommandReceipt receipt, const char* done) {
                flyerMessage_ = receipt.accepted ? std::string(done) : commandErrorText(receipt.error);
                flyerError_ = !receipt.accepted;
            };
            ImGui::BeginDisabled(!ready);
            if (ImGui::Button("この内容で出す")) answer(setFlyer(*game_, FlyerPlan{flyerDraft_, flyerDistricts_}), "次の週のチラシを決めました。");
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("やめる")) {
                answer(setFlyer(*game_, FlyerPlan{}), "次の週のチラシはやめました。");
                flyerDraft_.clear();
                flyerDistricts_.clear();
            }
            show(flyerMessage_, flyerError_);
        }
        ImGui::End();
    }

    // The first morning's cards (detail-ui.md U5, tasks/m1-guide): the first card not done is lit and shows its text; the done
    // ones are dimmed. 「開く」 opens the card's window, the other button marks it done (the day's card: advances one day);
    // nothing has to be done in order.
    void drawGuide() {
        const GuideView view = guide(*game_);
        if (!view.visible) return;
        ImGui::Separator();
        ImGui::TextUnformatted("今日の手順");
        bool lit = false;
        for (std::size_t i = 0; i < view.cards.size(); ++i) {
            const GuideCard& card = view.cards[i];
            const bool current = !card.done && !lit;
            lit = lit || current;
            ImGui::PushID(static_cast<int>(i));
            ImGui::PushStyleColor(ImGuiCol_Text, uiTone(card.done ? UiTone::Muted : current ? UiTone::Gold : UiTone::Text));
            ImGui::Text("%d. %s%s", static_cast<int>(i) + 1, card.title.c_str(), card.done ? "（済み）" : "");
            ImGui::PopStyleColor();
            if (current) {
                ImGui::TextWrapped("%s", card.body.c_str());
                if (!card.open.empty() && ImGui::SmallButton("開く")) openGuideWindow(card.open);
                if (!card.open.empty()) ImGui::SameLine();
                // The card done by a passing day (doneWhen "advance", tasks/m1-sweep B18) advances one day instead of marking
                // itself done: the day marks it.
                if (card.doneWhen == "advance") {
                    if (ImGui::SmallButton("1日進める")) advanceGame(AdvanceMode::OneDay);
                } else if (ImGui::SmallButton(card.open.empty() ? "見た" : "今日はこのままでよい")) {
                    acknowledgeGuide(*game_, static_cast<int>(i));
                }
            }
            ImGui::PopID();
        }
        if (ImGui::SmallButton("導きを閉じる")) closeGuide(*game_);
    }

    void openGuideWindow(const std::string& name) {
        if (name == "orders") {
            open_[indexOf(Window::Orders)] = true;
            open_[indexOf(Window::Flyer)] = false;   // the three share a place
            open_[indexOf(Window::Competitors)] = false;
        } else if (name == "products") {
            open_[indexOf(Window::Products)] = true;
        } else if (name == "staff") {
            open_[indexOf(Window::Staff)] = true;
            open_[indexOf(Window::Books)] = false;   // the two share a place
        }
    }

    // 商品と値札 (detail-ui.md U2.3): the category picker, and the products: each with the price tag and the box to decide a
    // new one. The name's line carries the maker, the capacity and the category under it (they would not fit in one line).
    void drawProducts(const VisibleStore& store, const ObsLog& obs) {
        const bool visible = beginWindow(Window::Products);
        if (visible) {
            const float em = ImGui::GetFontSize();
            const CategoryDef* picked = productsCategory_.empty() ? nullptr : data_.category(productsCategory_);
            const char* preview = "すべてのカテゴリ";
            std::string pickedLabel;
            if (picked) {
                pickedLabel = picked->label.empty() ? picked->id : picked->label;
                preview = pickedLabel.c_str();
            }
            ImGui::SetNextItemWidth((std::min)(ImGui::GetContentRegionAvail().x, em * 12.0f));
            if (ImGui::BeginCombo("##category", preview)) {
                if (ImGui::Selectable("すべてのカテゴリ", picked == nullptr)) productsCategory_.clear();
                for (const CategoryDef& category : data_.categories) {
                    const std::string label = std::string(category.label.empty() ? category.id : category.label) + "##" + category.id;
                    if (ImGui::Selectable(label.c_str(), picked == &category)) productsCategory_ = category.id;
                }
                ImGui::EndCombo();
            }
            const std::vector<ProductRow> rows = productRows(data_, store, obs, productsCategory_);
            ImGui::SameLine();
            ImGui::TextDisabled("%d 件", static_cast<int>(rows.size()));
            if (picked) {
                // The category's markdown before closing (tasks/m1-markdown): 10% a step, sent at once.
                const auto current = store.markdown.find(picked->id);
                const int rate = current == store.markdown.end() ? 0 : current->second;
                const auto setRate = [this, picked](int to) {
                    const CommandReceipt receipt = setMarkdown(*game_, picked->id, to);
                    productsMessage_ = receipt.accepted ? std::string() : commandErrorText(receipt.error);
                    productsError_ = !receipt.accepted;
                };
                ImGui::TextUnformatted("見切り（期限が明日までの品を閉店前に）");
                ImGui::SameLine();
                ImGui::PushID("markdown");
                if (ImGui::SmallButton("-") && rate > 0) setRate((std::max)(0, rate - 10));
                ImGui::SameLine();
                ImGui::Text("%d%%", rate);
                ImGui::SameLine();
                if (ImGui::SmallButton("+") && rate < kMaxMarkdown) setRate((std::min)(kMaxMarkdown, rate + 10));
                ImGui::PopID();
                ImGui::SameLine();
                ImGui::TextDisabled("昨日 見切りで %d 個", markdownSoldLastDay(data_, obs, picked->id));
                // The category's shelf (tasks/m1-assort): a product goes on only while a slot is free.
                const ShelfUse use = shelfUse(data_, store, picked->id);
                ImGui::Text("棚の枠 %d のうち %d を使用", use.slots, use.used);
                if (use.used >= use.slots) {
                    ImGui::SameLine();
                    ImGui::TextDisabled("（空きなし。置くには先に外す）");
                }
            }
            const bool shelfFull = picked != nullptr && shelfUse(data_, store, picked->id).used >= picked->slots;

            // The table fills the window above its last line, the answer to the last command.
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float tableHeight = (std::max)(kMinTableHeight, avail.y - ImGui::GetTextLineHeightWithSpacing());
            const ImGuiTableFlags flags = ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV
                                        | ImGuiTableFlags_ScrollY;
            if (ImGui::BeginTable("products", 9, flags, ImVec2((std::max)(50.0f, avail.x), tableHeight))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("商品", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("基準", ImGuiTableColumnFlags_WidthFixed, em * 3.6f);
                ImGui::TableSetupColumn("値札", ImGuiTableColumnFlags_WidthFixed, em * 3.6f);
                ImGui::TableSetupColumn("在庫", ImGuiTableColumnFlags_WidthFixed, em * 2.8f);
                ImGui::TableSetupColumn("昨日", ImGuiTableColumnFlags_WidthFixed, em * 2.8f);
                ImGui::TableSetupColumn("状態", ImGuiTableColumnFlags_WidthFixed, em * 3.8f);
                ImGui::TableSetupColumn("値段", ImGuiTableColumnFlags_WidthFixed, em * 4.6f);
                ImGui::TableSetupColumn("決める", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoHeaderLabel, em * 4.6f);
                ImGui::TableSetupColumn("棚", ImGuiTableColumnFlags_WidthFixed, em * 3.4f);
                ImGui::TableHeadersRow();
                const float boxWidth = em * 4.6f - ImGui::GetStyle().CellPadding.x * 2.0f;
                const ImU32 emptyRow = uiTone(UiTone::RedFaint);
                for (const ProductRow& row : rows) {
                    ImGui::TableNextRow();
                    if (row.shelved && row.stock <= 0) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, emptyRow);
                    ImGui::TableNextColumn();
                    if (row.shelved) ImGui::TextUnformatted(row.name.c_str());
                    else ImGui::TextDisabled("%s", row.name.c_str());   // off the shelf: muted (detail-ui.md U2.3)
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", row.name.c_str());
                    ImGui::TextDisabled("%s", joined(row.maker, row.size, row.categoryLabel).c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(yenText(row.basePrice).c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(yenText(row.price).c_str());
                    ImGui::TableNextColumn();
                    const bool redStock = row.shelved && row.stock <= 0;
                    if (redStock) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
                    ImGui::Text("%d", row.stock);
                    if (redStock) ImGui::PopStyleColor();
                    ImGui::TableNextColumn();
                    if (row.recorded) ImGui::Text("%d", row.soldYesterday);
                    else ImGui::TextDisabled("－");
                    ImGui::TableNextColumn();
                    if (!row.shelved) {
                        ImGui::TextDisabled("%s", "棚に無い");
                    } else if (row.stockoutYesterday) {
                        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(uiTone(UiTone::Amber)), "欠品中");
                    } else if (row.stock <= 0) {
                        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(uiTone(UiTone::Red)), "在庫0");
                    } else {
                        ImGui::TextDisabled("%s", "");
                    }
                    // The typed price. Enter sends it (detail-ui.md U2.3). The draft follows the price tag when the tag moves
                    // and nobody is typing, so a stale draft is never sent.
                    ImGui::TableNextColumn();
                    Draft& draft = priceDrafts_[row.productId];
                    const std::string box = "##price." + row.productId;
                    ImGui::SetNextItemWidth(boxWidth);
                    ImGui::InputInt(box.c_str(), &draft.value, 0, 0);
                    if (leftWithEnter()) sendPrice(row.productId, draft, row.price);
                    else if (!ImGui::IsItemActive() && static_cast<Yen>(draft.base) != row.price) {
                        draft.base = static_cast<int>(row.price);
                        draft.value = draft.base;
                    }
                    ImGui::TableNextColumn();
                    if (ImGui::Button("決める", ImVec2(boxWidth, 0.0f))) sendPrice(row.productId, draft, row.price);
                    // 置く・外す (tasks/m1-assort). Without a category picked the slots are not shown, so the game answers NoRoom.
                    ImGui::TableNextColumn();
                    ImGui::PushID(row.productId.c_str());
                    const bool cannotPut = !row.shelved && shelfFull;
                    if (cannotPut) ImGui::BeginDisabled();
                    if (ImGui::Button(row.shelved ? "外す" : "置く", ImVec2(-FLT_MIN, 0.0f))) {
                        const CommandReceipt receipt = setShelved(*game_, row.productId, !row.shelved);
                        productsMessage_ = receipt.accepted ? row.name + (row.shelved ? " を棚から外しました。" : " を棚に置きました。")
                                                            : commandErrorText(receipt.error);
                        productsError_ = !receipt.accepted;
                    }
                    if (cannotPut) ImGui::EndDisabled();
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            show(productsMessage_, productsError_);
        }
        ImGui::End();
    }

    // 発注 (detail-ui.md U2.4): every product with the suggestion, the box to type an order and the button to send it; under the
    // table, the orders not arrived yet.
    static std::string orderDetail(const OrderRow& row, const SupplierChoice* supplier) {
        const int leadDays = supplier ? supplier->leadDays : row.leadDays;
        std::string lead = "当日に届く";
        if (leadDays == 1) lead = "翌日に届く";
        else if (leadDays > 1) lead = std::to_string(leadDays) + "日後に届く";
        if (!supplier) return joined(row.supplierLabel, lead, std::to_string(row.minQty) + "個から");
        // The unit cost of today, and a stockout (tasks/m3-supply).
        return joined(supplier->label, lead, std::to_string(supplier->minQty) + "個から") + " ・ 原価 " + yenText(supplier->unitCost)
               + (supplier->stopped ? " ・ 欠品中" : "");
    }
    static std::string arrivalText(int days) {
        if (days <= 0) return "今日届く";
        if (days == 1) return "明日届く";
        return std::to_string(days) + "日後に届く";
    }

    void drawOrders(const VisibleStore& store, const ObsLog& obs) {
        const bool visible = beginWindow(Window::Orders);
        if (visible) {
            const float em = ImGui::GetFontSize();
            const float line = ImGui::GetTextLineHeightWithSpacing();
            const std::vector<OrderRow> rows = orderRows(data_, store, obs);
            ImGui::TextDisabled("%d 件（欠品中、在庫0、案の大きい順）", static_cast<int>(rows.size()));
            // The table takes what the lines around it, the list and the answer leave.
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float rest = avail.y - line * 3.0f;
            const float listHeight = (std::min)(kPendingHeight, (std::max)(0.0f, rest - kMinTableHeight));
            const float tableHeight = (std::max)(kMinTableHeight, rest - listHeight);
            const ImGuiTableFlags flags = ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV
                                        | ImGuiTableFlags_ScrollY;
            if (ImGui::BeginTable("orders", 6, flags, ImVec2((std::max)(50.0f, avail.x), tableHeight))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("商品（仕入れ先 ・ 届く日数 ・ 最小の数）", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("在庫", ImGuiTableColumnFlags_WidthFixed, em * 2.8f);
                ImGui::TableSetupColumn("発注の残り", ImGuiTableColumnFlags_WidthFixed, em * 5.8f);
                ImGui::TableSetupColumn("案", ImGuiTableColumnFlags_WidthFixed, em * 2.8f);
                ImGui::TableSetupColumn("数", ImGuiTableColumnFlags_WidthFixed, em * 4.6f);
                ImGui::TableSetupColumn("発注", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoHeaderLabel, em * 4.6f);
                ImGui::TableHeadersRow();
                const float boxWidth = em * 4.6f - ImGui::GetStyle().CellPadding.x * 2.0f;
                const ImU32 stockoutRow = uiTone(UiTone::RedFaint);
                for (const OrderRow& row : rows) {
                    ImGui::TableNextRow();
                    if (row.stockoutYesterday) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, stockoutRow);
                    ImGui::TableNextColumn();
                    if (row.shelved) ImGui::TextUnformatted(row.name.c_str());
                    else ImGui::TextDisabled("%s（棚に無い）", row.name.c_str());   // tasks/m1-assort
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", row.name.c_str());
                    const SupplierChoice* supplier = pickedSupplier(row);
                    ImGui::TextDisabled("%s", orderDetail(row, supplier).c_str());
                    if (row.choices.size() > 1) {   // the second supplier (tasks/m3-supply)
                        ImGui::PushID(row.productId.c_str());
                        const std::size_t current = static_cast<std::size_t>(supplier - row.choices.data());
                        const std::size_t next = nextSupplierIndex(row, current);
                        if (next == current) ImGui::BeginDisabled();   // the other supplier has a stockout
                        if (ImGui::SmallButton("仕入れ先を替える")) orderSupplier_[row.productId] = next;
                        if (next == current) ImGui::EndDisabled();
                        ImGui::PopID();
                    }
                    ImGui::TableNextColumn();
                    const bool redStock = row.shelved && row.stock <= 0;
                    if (redStock) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
                    ImGui::Text("%d", row.stock);
                    if (redStock) ImGui::PopStyleColor();
                    ImGui::TableNextColumn();
                    if (row.inbound > 0) ImGui::Text("%d", row.inbound);
                    else ImGui::TextDisabled("－");
                    ImGui::TableNextColumn();
                    // For the picked supplier too, so it is a multiple of that supplier's smallest order (tasks/m3-sweep B28).
                    const int suggest = suggestFor(row, pickedSupplier(row));
                    if (suggest > 0) ImGui::Text("%d", suggest);
                    else ImGui::TextDisabled("－");
                    // The typed order. Its start is the suggestion; Enter sends it (detail-ui.md U2.4). The draft follows the
                    // suggestion when it moves and nobody is typing, so a stale draft is never sent.
                    ImGui::TableNextColumn();
                    Draft& draft = orderDrafts_[row.productId];
                    const std::string box = "##order." + row.productId;
                    ImGui::SetNextItemWidth(boxWidth);
                    ImGui::InputInt(box.c_str(), &draft.value, 0, 0);
                    if (leftWithEnter()) sendOrder(row, draft);
                    else if (!ImGui::IsItemActive() && draft.base != suggestFor(row, pickedSupplier(row))) {
                        draft.base = suggestFor(row, pickedSupplier(row));   // a multiple of the picked supplier's smallest order
                        draft.value = draft.base;
                    }
                    ImGui::TableNextColumn();
                    if (ImGui::Button("発注", ImVec2(boxWidth, 0.0f))) sendOrder(row, draft);
                }
                ImGui::EndTable();
            }
            ImGui::TextUnformatted("発注の残り");
            const std::vector<PendingOrderRow> pending = pendingOrderRows(data_, store);
            if (ImGui::BeginChild("##pending", ImVec2(0.0f, listHeight), ImGuiChildFlags_Borders)) {
                if (pending.empty()) ImGui::TextDisabled("発注の残りはありません");
                for (const PendingOrderRow& row : pending)
                    ImGui::TextWrapped("%s  %d 個  %s", row.name.c_str(), row.qty, arrivalText(row.daysUntil).c_str());
            }
            ImGui::EndChild();
            show(ordersMessage_, ordersError_);
        }
        ImGui::End();
    }

    // The lines of the window 「帳簿」: one point per recorded day (x is the day's number, from 1). The colours are the palette's.
    void drawTrend(const BooksModel& model, const ImVec2& size) const {
        const int count = static_cast<int>(model.days.size());
        std::vector<double> xs, revenue, margin, cash;
        xs.reserve(model.days.size());
        revenue.reserve(model.days.size());
        margin.reserve(model.days.size());
        cash.reserve(model.days.size());
        for (const BooksDay& day : model.days) {
            xs.push_back(static_cast<double>(day.day) + 1.0);
            revenue.push_back(static_cast<double>(day.revenue));
            margin.push_back(static_cast<double>(day.grossMargin));
            cash.push_back(static_cast<double>(day.cashEnd));
        }
        if (!ImPlot::BeginPlot("##trend", size, ImPlotFlags_NoTitle)) return;
        ImPlot::SetupAxis(ImAxis_X1, "日目");
        // The axis shows the recorded days and stays there (the money axis fits the lines).
        ImPlot::SetupAxisLimits(ImAxis_X1, 0.5, static_cast<double>(count) + 0.5, ImPlotCond_Always);
        ImPlot::SetupAxis(ImAxis_Y1, nullptr, ImPlotAxisFlags_AutoFit);
        ImPlot::SetupAxisFormat(ImAxis_Y1, yenTickText);
        ImPlot::SetupLegend(ImPlotLocation_NorthWest, ImPlotLegendFlags_Horizontal);
        ImPlot::SetupFinish();
        ImPlotSpec spec;
        spec.Marker = ImPlotMarker_Circle;
        spec.MarkerSize = 3.0f;
        spec.LineColor = ImGui::ColorConvertU32ToFloat4(uiTone(UiTone::Cyan));
        ImPlot::PlotLine("売上", xs.data(), revenue.data(), count, spec);
        spec.LineColor = ImGui::ColorConvertU32ToFloat4(uiTone(UiTone::Gold));
        ImPlot::PlotLine("粗利", xs.data(), margin.data(), count, spec);
        spec.LineColor = ImGui::ColorConvertU32ToFloat4(uiTone(UiTone::Violet));
        ImPlot::PlotLine("資金", xs.data(), cash.data(), count, spec);
        ImPlot::EndPlot();
    }

    // 帳簿 (detail-ui.md U2.7): the lines, and the table of the latest days with their totals. Cash is a balance: the total
    // line has no sum of it.
    void drawBooks(const ObsLog& obs) {
        const bool visible = beginWindow(Window::Books);
        if (visible) {
            const BooksModel model = booksModel(obs);
            const float em = ImGui::GetFontSize();
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            // The table's height, worked out before it is drawn: the plot takes the room it leaves.
            const float rowHeight = ImGui::GetTextLineHeight() + ImGui::GetStyle().CellPadding.y * 2.0f;
            const float tableHeight = static_cast<float>(model.totalDays + 2) * rowHeight + 4.0f;
            const float plotHeight = (std::max)(60.0f, avail.y - tableHeight - ImGui::GetTextLineHeightWithSpacing());
            if (!ImGui::BeginTabBar("booksTabs")) {
                ImGui::End();
                return;
            }
            // The scene game-month opens the monthly profit and loss once (tasks/m1-books).
            const ImGuiTabItemFlags monthFlags = booksMonthFirst_ ? ImGuiTabItemFlags_SetSelected : 0;
            booksMonthFirst_ = false;
            if (ImGui::BeginTabItem("週報")) {
                drawLedger(weekTable(obs), "week");
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("月の損益", nullptr, monthFlags)) {
                drawLedger(monthTable(data_, obs), "month");
                ImGui::EndTabItem();
            }
            const ImGuiTabItemFlags goalsFlags = booksGoalsFirst_ ? ImGuiTabItemFlags_SetSelected : 0;
            booksGoalsFirst_ = false;
            if (ImGui::BeginTabItem("目標", nullptr, goalsFlags)) {
                drawGoals(goalsModel(*game_));
                ImGui::EndTabItem();
            }
            if (!ImGui::BeginTabItem("日報")) {
                ImGui::EndTabBar();
                ImGui::End();
                return;
            }
            ImGui::TextDisabled("日ごとの売上・粗利・資金（円）");
            if (model.days.empty()) {
                ImGui::TextDisabled("まだ日報はありません");
            } else {
                drawTrend(model, ImVec2((std::max)(50.0f, avail.x), plotHeight));
                if (ImGui::BeginTable("books", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
                    ImGui::TableSetupColumn("日", ImGuiTableColumnFlags_WidthFixed, em * 4.6f);
                    ImGui::TableSetupColumn("売上", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("粗利", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("廃棄", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("資金", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableHeadersRow();
                    for (size_t i = model.days.size() - static_cast<size_t>(model.totalDays); i < model.days.size(); ++i) {
                        const BooksDay& day = model.days[i];
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(day.label.c_str());
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(yenText(day.revenue).c_str());
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(yenText(day.grossMargin).c_str());
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(yenText(day.waste).c_str());
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(yenText(day.cashEnd).c_str());
                    }
                    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
                    ImGui::TableNextColumn();
                    ImGui::Text("直近%d日", model.totalDays);
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(yenText(model.revenue7).c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(yenText(model.grossMargin7).c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(yenText(model.waste7).c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextDisabled("－");
                    ImGui::EndTable();
                }
            }
            ImGui::EndTabItem();
            ImGui::EndTabBar();
        }
        ImGui::End();
    }

    // The goals tab (tasks/m1-goals): the scenario and its deadline, this month so far against the goals, the closed months.
    void drawGoals(const GoalsModel& model) const {
        ImGui::Text("%s　期限 %s", model.scenario.c_str(), model.deadline.c_str());
        ImGui::TextUnformatted(model.cash.c_str());
        if (!model.end.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Amber));
            ImGui::TextWrapped("%s", model.end.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::Separator();
        ImGui::TextUnformatted(model.monthTitle.c_str());
        if (ImGui::BeginTable("goalsNow", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("目標");
            ImGui::TableSetupColumn("今");
            ImGui::TableSetupColumn("目安");
            ImGui::TableHeadersRow();
            for (const GoalLine& line : model.month) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(line.label.c_str());
                ImGui::TableNextColumn();
                ImGui::PushStyleColor(ImGuiCol_Text, uiTone(line.reached ? UiTone::Cyan : UiTone::Muted));
                ImGui::TextUnformatted(line.current.c_str());
                ImGui::PopStyleColor();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(line.goal.c_str());
            }
            ImGui::EndTable();
        }
        ImGui::Separator();
        if (model.closed.empty()) {
            ImGui::TextDisabled("締まった月はまだありません");
            return;
        }
        if (ImGui::BeginTable("goalsClosed", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            for (const char* name : {"月", "粗利", "客数", "廃棄", "達成"}) ImGui::TableSetupColumn(name);
            ImGui::TableHeadersRow();
            for (const GoalMonthRow& row : model.closed) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(row.month.c_str());
                for (bool reached : {row.grossMargin, row.customers, row.waste}) {
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(reached ? "○" : "×");
                }
                ImGui::TableNextColumn();
                ImGui::Text("%d / 3", row.met);
            }
            ImGui::EndTable();
        }
    }

    // A table of the weekly report or the monthly profit and loss: the item, then a column per period.
    void drawLedger(const LedgerTable& table, const char* id) const {
        if (table.columns.empty()) {
            ImGui::TextDisabled("%s", table.empty.c_str());
            return;
        }
        const float em = ImGui::GetFontSize();
        const int columns = static_cast<int>(table.columns.size()) + 1;
        if (!ImGui::BeginTable(id, columns, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY)) return;
        ImGui::TableSetupScrollFreeze(1, 1);
        ImGui::TableSetupColumn("科目", ImGuiTableColumnFlags_WidthFixed, em * 5.0f);
        for (const std::string& column : table.columns) ImGui::TableSetupColumn(column.c_str(), ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        for (const LedgerRow& row : table.rows) {
            ImGui::TableNextRow(row.total ? ImGuiTableRowFlags_Headers : 0);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(row.label.c_str());
            for (long long value : row.cells) {
                ImGui::TableNextColumn();
                const bool loss = row.yen && value < 0;
                if (loss) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
                if (row.yen) ImGui::TextUnformatted(yenText(static_cast<Yen>(value)).c_str());
                else ImGui::Text("%lld", value);
                if (loss) ImGui::PopStyleColor();
            }
        }
        ImGui::EndTable();
    }

    static float widest(const WhyTable& table, float scale) {
        for (const WhyRow& row : table.rows) scale = (std::max)(scale, static_cast<float>(std::fabs(row.percent)));
        return scale;
    }

    // One breakdown of the window 「なぜ？」: the two values and the change, then a row per cause with its share and its bar.
    void drawWhyTable(const WhyTable& table, const char* what, const char* tableId, float scale) const {
        ImGui::Text("%sの前日比", what);
        if (!table.available) {
            ImGui::TextDisabled("比べる前の日がありません");
            return;
        }
        const int sign = table.changePercent < 0.0 ? -1 : (table.changePercent > 0.0 ? 1 : 0);
        ImGui::Text("前日 %s、この日 %s（%s）", numberText(table.previous).c_str(), numberText(table.now).c_str(),
                    percentText(table.changePercent, sign).c_str());
        const float em = ImGui::GetFontSize();
        if (ImGui::BeginTable(tableId, 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("原因", ImGuiTableColumnFlags_WidthStretch, 2.4f);
            ImGui::TableSetupColumn("変化", ImGuiTableColumnFlags_WidthFixed, em * 4.6f);
            ImGui::TableSetupColumn("大きさ", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableHeadersRow();
            for (const WhyRow& row : table.rows) {
                // The rest (「その他」) is amber; a cause is cyan when it raises the value and red when it lowers it.
                const ImU32 colour = row.effectId.empty() ? uiTone(UiTone::Amber)
                                   : (row.sign < 0 ? uiTone(UiTone::Red) : uiTone(UiTone::Cyan));
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(row.label.c_str());
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", row.label.c_str());
                ImGui::TableNextColumn();
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(colour), "%s", percentText(row.percent, row.sign).c_str());
                ImGui::TableNextColumn();
                drawBar(row, scale, colour);
            }
            ImGui::EndTable();
        }
    }

    // なぜ？ (detail-ui.md U2.9): the latest recorded day against the day before, for the customers and for a chosen product.
    void drawWhy(const ObsLog& obs) {
        const bool visible = beginWindow(Window::Why);
        if (visible) {
            const int day = obs.days.empty() ? 0 : obs.days.back().day;
            const WhyModel model = whyModel(data_, beliefs(*game_), obs, day, whyProduct_);
            // One scale for both breakdowns, so their bars compare.
            float scale = widest(model.customers, 1.0f);
            if (model.hasProduct) scale = widest(model.product, scale);
            const float em = ImGui::GetFontSize();
            ImGui::TextDisabled("%sの前日比", dayLabel(day).c_str());
            drawWhyTable(model.customers, "客数", "##customers", scale);
            ImGui::Separator();
            const ProductDef* picked = whyProduct_.empty() ? nullptr : data_.product(whyProduct_);
            const char* preview = "商品を選んでください";
            if (picked) preview = picked->name.empty() ? picked->id.c_str() : picked->name.c_str();
            ImGui::SetNextItemWidth((std::min)(ImGui::GetContentRegionAvail().x, em * 16.0f));
            if (ImGui::BeginCombo("##whyProduct", preview)) {
                for (const ProductDef& product : data_.products) {
                    const std::string label = std::string(product.name.empty() ? product.id : product.name) + "##" + product.id;
                    if (ImGui::Selectable(label.c_str(), picked == &product)) whyProduct_ = product.id;
                }
                ImGui::EndCombo();
            }
            if (model.hasProduct) drawWhyTable(model.product, "売れた数", "##product", scale);
            else ImGui::TextDisabled("商品を選ぶと、その商品の売れた数の内訳を出します。");
        }
        ImGui::End();
    }

    // 実験 (detail-ui.md U2.11; the causal mode): the form of a new experiment, the list of the experiments, and the result
    // of the one chosen in the list. Every rule is the game's (startExperiment, adoptEstimate): the window sends and shows
    // the answer.
    void drawExperiments(const VisibleStore& store) {
        const bool visible = beginWindow(Window::Experiments);
        if (visible) {
            const float em = ImGui::GetFontSize();
            ImGui::TextUnformatted("新しい実験");
            // The category, then one of its products.
            const CategoryDef* category = experimentsCategory_.empty() ? nullptr : data_.category(experimentsCategory_);
            const char* categoryPreview = "すべてのカテゴリ";
            std::string categoryLabel;
            if (category) {
                categoryLabel = category->label.empty() ? category->id : category->label;
                categoryPreview = categoryLabel.c_str();
            }
            ImGui::SetNextItemWidth((std::min)(ImGui::GetContentRegionAvail().x, em * 20.0f));
            if (ImGui::BeginCombo("##experimentCategory", categoryPreview)) {
                if (ImGui::Selectable("すべてのカテゴリ", category == nullptr)) experimentsCategory_.clear();
                for (const CategoryDef& entry : data_.categories) {
                    const std::string text = std::string(entry.label.empty() ? entry.id : entry.label) + "##" + entry.id;
                    if (ImGui::Selectable(text.c_str(), category == &entry)) experimentsCategory_ = entry.id;
                }
                ImGui::EndCombo();
            }
            // The product stays chosen only while it is of the chosen category.
            const ProductDef* chosen = experimentsProduct_.empty() ? nullptr : data_.product(experimentsProduct_);
            if (chosen && category && chosen->category != category->id) {
                experimentsProduct_.clear();
                experimentPrice_ = Draft{};
            }
            if (productCombo("##experimentProduct", experimentsProduct_, experimentsCategory_)) experimentPrice_ = Draft{};
            const ProductDef* picked = experimentsProduct_.empty() ? nullptr : data_.product(experimentsProduct_);
            if (picked) {
                // The tried price starts at 0.8 of the price tag. It follows the tag when the tag moves and nobody is typing,
                // so a stale draft is never sent (the products window's drafts work the same way).
                const Yen now = priceTagOf(store, *picked);
                ImGui::SetNextItemWidth(em * 7.0f);
                ImGui::InputInt("試す値段（円）", &experimentPrice_.value, 0, 0);
                if (!ImGui::IsItemActive() && static_cast<Yen>(experimentPrice_.base) != now) {
                    experimentPrice_.base = static_cast<int>(now);
                    experimentPrice_.value = static_cast<int>(priceTimes(now, 8));
                }
            }
            ImGui::SetNextItemWidth(em * 14.0f);
            ImGui::SliderInt("日数", &experimentDays_, 7, 56);
            ImGui::TextUnformatted("割り当て");
            ImGui::SameLine();
            if (ImGui::RadioButton("くじ", experimentLottery_)) experimentLottery_ = true;
            ImGui::SameLine();
            if (ImGui::RadioButton("交互", !experimentLottery_)) experimentLottery_ = false;
            ImGui::TextUnformatted("調べる原因");
            ImGui::SameLine();
            for (size_t i = 0; i < experimentCauses_.size(); ++i) {
                if (i > 0) ImGui::SameLine();
                ImGui::Checkbox(covariateLabel(kExperimentCovariates[i]).c_str(), &experimentCauses_[i]);
            }
            // There is nothing to send before a product is chosen.
            ImGui::BeginDisabled(experimentsProduct_.empty());
            if (ImGui::Button("始める", ImVec2(em * 8.0f, 0.0f))) sendExperiment();
            ImGui::EndDisabled();
            if (experimentsProduct_.empty()) {
                ImGui::SameLine();
                ImGui::TextDisabled("商品を選んでください");
            }

            // The list. A row is chosen with its first cell; the result of the chosen one is under the list.
            ImGui::Separator();
            ImGui::TextUnformatted("実験の一覧");
            const std::vector<ExperimentPlan>& plans = experiments(*game_);
            const std::vector<ExperimentRow> rows =
                experimentRows(data_, plans, adoptedEvidence(*game_), store.day,
                               [this](const std::string& id) { return experimentFinished(*game_, id); });
            // Nothing chosen (or the chosen one is gone): the newest experiment.
            const ExperimentRow* selected = nullptr;
            for (const ExperimentRow& row : rows) {
                if (row.id == selectedExperiment_) selected = &row;
            }
            if (!selected && !rows.empty()) selected = &rows.back();
            if (rows.empty()) {
                ImGui::TextDisabled("実験はまだありません");
            } else {
                const float rowHeight = ImGui::GetTextLineHeight() + ImGui::GetStyle().CellPadding.y * 2.0f;
                const int shown = (std::min)(static_cast<int>(rows.size()), kExperimentRowsShown);
                const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY;
                if (ImGui::BeginTable("experiments", 6, flags, ImVec2(0.0f, rowHeight * static_cast<float>(shown + 1) + 4.0f))) {
                    ImGui::TableSetupScrollFreeze(0, 1);
                    ImGui::TableSetupColumn("実験", ImGuiTableColumnFlags_WidthFixed, em * 3.6f);
                    ImGui::TableSetupColumn("商品", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("試す値段／今の値段", ImGuiTableColumnFlags_WidthFixed, em * 10.0f);
                    ImGui::TableSetupColumn("割り当て", ImGuiTableColumnFlags_WidthFixed, em * 4.6f);
                    ImGui::TableSetupColumn("調べた原因", ImGuiTableColumnFlags_WidthFixed, em * 10.6f);
                    ImGui::TableSetupColumn("進み", ImGuiTableColumnFlags_WidthFixed, em * 6.8f);
                    ImGui::TableHeadersRow();
                    for (const ExperimentRow& row : rows) {
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        const std::string pick = row.id + "##pick." + row.id;
                        if (ImGui::Selectable(pick.c_str(), row.id == selected->id, ImGuiSelectableFlags_SpanAllColumns))
                            selectedExperiment_ = row.id;
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(row.name.c_str());
                        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", row.name.c_str());
                        ImGui::TableNextColumn();
                        ImGui::Text("%s／%s", yenText(row.testPrice).c_str(), yenText(row.basePrice).c_str());
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(row.assignmentLabel.c_str());
                        ImGui::TableNextColumn();
                        if (row.causesLabel.empty()) ImGui::TextDisabled("－");
                        else ImGui::TextUnformatted(row.causesLabel.c_str());
                        ImGui::TableNextColumn();
                        if (row.finished) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(uiTone(UiTone::Amber)), "終わり");
                        else ImGui::TextUnformatted(row.progress.c_str());
                    }
                    ImGui::EndTable();
                }
            }
            if (selected) {
                ImGui::Separator();
                ImGui::Text("結果  %s  %s", selected->id.c_str(), selected->name.c_str());
                if (!selected->finished) {
                    // While it runs there is no result (detail-ui.md U2.11 c).
                    ImGui::TextDisabled("結果は終わってから出ます。");
                } else {
                    const ExperimentResult result = experimentResult(*game_, selected->id);
                    if (!result.ok) {
                        ImGui::TextDisabled("結果を出せませんでした。");
                    } else {
                        const ExperimentResultRow text = experimentResultRow(result);
                        ImGui::Text("売れた数の差 %s", text.diff.c_str());
                        ImGui::Text("95%% の幅 %s", text.range.c_str());
                        ImGui::TextUnformatted(text.chance.c_str());
                        ImGui::TextUnformatted(text.groups.c_str());
                        for (const std::string& warning : text.warnings) {
                            ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Amber));
                            ImGui::TextWrapped("%s", warning.c_str());
                            ImGui::PopStyleColor();
                        }
                        // The game takes an estimate once per experiment: after that the button stays off.
                        ImGui::BeginDisabled(selected->adopted);
                        if (ImGui::Button("仮説の図に取り込む", ImVec2(em * 12.0f, 0.0f))) takeEstimate(selected->id);
                        ImGui::EndDisabled();
                    }
                }
            }
            show(experimentsMessage_, experimentsError_);
        }
        ImGui::End();
    }

    // もし〜なら (detail-ui.md U2.10; the causal mode): a product and a new price, and the 7-day outlook at the current and
    // at the new price, made from the beliefs only (belief/whatif). Nothing is decided here. The outlook is made again when
    // what it is computed from changes (the product, the two prices, the log, the beliefs).
    void drawWhatIf(const VisibleStore& store, const ObsLog& obs) {
        const bool visible = beginWindow(Window::WhatIf);
        if (visible) {
            const float em = ImGui::GetFontSize();
            if (productCombo("##whatIfProduct", whatIfProduct_, std::string())) whatIfPrice_ = Draft{};
            const ProductDef* picked = whatIfProduct_.empty() ? nullptr : data_.product(whatIfProduct_);
            if (!picked) {
                ImGui::TextDisabled("商品を選ぶと、値段を変えたときの7日間の見込みを出します。");
            } else {
                // The new price starts at the price tag and follows it when the tag moves and nobody is typing.
                const Yen now = priceTagOf(store, *picked);
                ImGui::SetNextItemWidth(em * 7.0f);
                ImGui::InputInt("新しい値段（円）", &whatIfPrice_.value, 0, 0);
                if (!ImGui::IsItemActive() && static_cast<Yen>(whatIfPrice_.base) != now) {
                    whatIfPrice_.base = static_cast<int>(now);
                    whatIfPrice_.value = static_cast<int>(now);
                }
                const Yen fresh = static_cast<Yen>(whatIfPrice_.value);
                if (fresh < 1) {
                    ImGui::TextDisabled("値段は1円以上で比べられます。");
                } else {
                    const Beliefs& current = beliefs(*game_);
                    std::string key = whatIfProduct_ + "|" + std::to_string(now) + "|" + std::to_string(fresh) + "|"
                                      + std::to_string(obs.days.size()) + "|" + beliefsKey(current);
                    for (const std::string& id : store.offShelf) key += "|" + id;   // the shelf changes the answer (m1-assort)
                    if (key != whatIfKey_) {
                        whatIfResult_ = whatIfPrice(data_, current, obs, beliefSeed(*game_), whatIfProduct_, now, fresh, store.offShelf, store.rivals);
                        whatIfKey_ = key;
                    }
                    const WhatIfModel model = whatIfModel(whatIfResult_);
                    if (!model.available) {
                        ImGui::TextDisabled("比べる日の記録がありません");
                    } else {
                        ImGui::TextDisabled("7日間の見込み（10%%・50%%・90%%）");
                        if (ImGui::BeginTable("whatif", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV)) {
                            ImGui::TableSetupColumn("見込み", ImGuiTableColumnFlags_WidthStretch);
                            ImGui::TableSetupColumn("10%", ImGuiTableColumnFlags_WidthFixed, em * 5.2f);
                            ImGui::TableSetupColumn("50%", ImGuiTableColumnFlags_WidthFixed, em * 5.2f);
                            ImGui::TableSetupColumn("90%", ImGuiTableColumnFlags_WidthFixed, em * 5.2f);
                            ImGui::TableHeadersRow();
                            for (const WhatIfRow& row : model.rows) {
                                ImGui::TableNextRow();
                                // The quantity, and under it (muted) the price it is at.
                                ImGui::TableNextColumn();
                                ImGui::TextUnformatted(row.label.c_str());
                                if (!row.note.empty()) ImGui::TextDisabled("%s", row.note.c_str());
                                const double values[3] = {row.band.p10, row.band.p50, row.band.p90};
                                for (int i = 0; i < 3; ++i) {
                                    // Yen are whole numbers; units keep one decimal.
                                    const std::string cell = row.money ? yenText(static_cast<Yen>(std::llround(values[i])))
                                                                       : decimalText(values[i]);
                                    ImGui::TableNextColumn();
                                    ImGui::TextUnformatted(cell.c_str());
                                }
                            }
                            ImGui::EndTable();
                        }
                    }
                }
            }
        }
        ImGui::End();
    }

    // 仮説の図 (detail-ui.md U2.12; the causal mode): one row per effect the player holds a belief about. A table, not a
    // plot. The numbers are the beliefs' (belief/beliefs); the rows 「聞き込み」 added are marked.
    void drawBeliefs() {
        const bool visible = beginWindow(Window::Beliefs);
        if (visible) {
            const float em = ImGui::GetFontSize();
            const std::vector<BeliefViewRow> rows = beliefRows(data_, beliefs(*game_));
            if (rows.empty()) {
                ImGui::TextDisabled("仮説の図はまだありません");
            } else {
                const ImGuiTableFlags flags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY;
                if (ImGui::BeginTable("beliefRows", 5, flags)) {
                    ImGui::TableSetupScrollFreeze(0, 1);
                    ImGui::TableSetupColumn("効果", ImGuiTableColumnFlags_WidthStretch);
                    ImGui::TableSetupColumn("平均", ImGuiTableColumnFlags_WidthFixed, em * 4.0f);
                    ImGui::TableSetupColumn("幅", ImGuiTableColumnFlags_WidthFixed, em * 4.0f);
                    ImGui::TableSetupColumn("確からしさ", ImGuiTableColumnFlags_WidthFixed, em * 5.6f);
                    ImGui::TableSetupColumn("推定", ImGuiTableColumnFlags_WidthFixed, em * 2.6f);
                    ImGui::TableHeadersRow();
                    for (const BeliefViewRow& row : rows) {
                        ImGui::TableNextRow();
                        ImGui::TableNextColumn();
                        ImGui::TextWrapped("%s", row.label.c_str());
                        if (row.fromHint) {
                            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(uiTone(UiTone::Amber)), "聞き込みで加わった");
                        }
                        ImGui::TableNextColumn();
                        ImGui::Text("%.3f", row.mean);
                        ImGui::TableNextColumn();
                        ImGui::Text("%.3f", row.sd);
                        ImGui::TableNextColumn();
                        ImGui::TextUnformatted(row.certainty.c_str());
                        ImGui::TableNextColumn();
                        ImGui::Text("%d", row.evidence);
                    }
                    ImGui::EndTable();
                }
            }
        }
        ImGui::End();
    }

    UiAppConfig config_;
    GameData data_;
    GamePtr game_;
    bool quit_ = false;
    bool autoSaveChecked_ = false;         // auto.json was read, or a save that could not be read was moved aside
    bool hasAutoSave_ = false;             // <saveDir>/auto.json is there (「つづきから」 is offered)
    std::string titleMessage_;             // why a game could not be read or made
    std::array<bool, kWindowCount> open_{};
    std::array<bool, kWindowCount> drawn_{};   // the windows Begin was called for this frame
    std::string productsCategory_;         // empty: every category
    std::string whyProduct_;               // empty: no product chosen
    std::map<std::string, Draft> priceDrafts_;
    std::map<std::string, Draft> orderDrafts_;
    std::string productsMessage_, ordersMessage_, deskMessage_, staffMessage_, flyerMessage_;   // the windows' last lines
    std::vector<FlyerItem> flyerDraft_;            // the flyer being made (tasks/m1-flyer): not the game's until sent
    std::vector<std::string> flyerDistricts_;
    std::string flyerCategory_, flyerProduct_;
    std::string competitorsCategory_;      // the competitors window's category (tasks/m1-compprice)
    std::map<std::string, std::size_t> orderSupplier_;   // productId -> the supplier picked in the orders window (tasks/m3-supply)
    int flyerPrice_ = 0;
    bool flyerError_ = false;
    bool productsError_ = false, ordersError_ = false, deskError_ = false;
    // The causal mode (tasks/m2): the form of a new experiment, the chosen experiment, and 「もし〜なら」.
    std::string experimentsCategory_;      // empty: every category
    std::string experimentsProduct_;       // empty: no product chosen (「始める」 is off)
    Draft experimentPrice_;                // base: the price tag the draft was made from
    int experimentDays_ = 14;
    bool experimentLottery_ = true;        // true: くじ, false: 交互
    // kExperimentCovariates's order.
    std::array<bool, std::size(kExperimentCovariates)> experimentCauses_ = kDefaultCauses;
    std::string selectedExperiment_;       // empty: the newest experiment
    std::string experimentsMessage_;
    bool experimentsError_ = false;
    std::string whatIfProduct_;            // empty: no product chosen
    Draft whatIfPrice_;                    // the new price; base: the price tag the draft was made from
    std::string whatIfKey_;                // what whatIfResult_ was computed from (empty: nothing yet)
    WhatIfResult whatIfResult_;
    bool sceneInquired_ = false;           // the scene causal-day1: 「聞き込み」 was accepted
    bool sceneFlyerSent_ = false;          // the scene flyer-week: the flyer was accepted
    bool sceneSwapped_ = false;            // the scene assort-day2: the swap and the order were accepted
    bool booksMonthFirst_ = false;         // the books window opens on the monthly profit and loss once (the scene game-month)
    bool booksGoalsFirst_ = false;         // the books window opens on the goals once (the scene goals-month)
};

}  // namespace

std::vector<std::string> uiSceneNames() {
    return {"title", "desk-day1", "game-month", "causal-day1", "experiment-result", "staff-day2", "markdown-week", "flyer-week", "goals-month",
            "assort-day2", "competitors-day1", "supply-day61", "supply-day201"};
}

std::unique_ptr<UiApp> makeUiApp(const UiAppConfig& config, std::string& error) {
    DataResult result = loadGameData(config.assetsDir.u8string());
    if (!result.ok()) {
        error = result.problems.empty() ? std::string("the game data has a problem") : result.problems.front();
        return nullptr;
    }
    return std::make_unique<App>(config, std::move(result.data));
}

}  // namespace sm
