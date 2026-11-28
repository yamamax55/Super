// The game's screens (docs/detail-ui.md): the title screen, and one game behind it with a menu bar, the morning desk and four
// windows. Drawing only: the lists come from ui/ui_models.h and every rule is a command behind sim/public.h, which answers
// with a CommandError. world/state.h is never included here (the information wall, scripts/check_layers.py).
#include "ui/ui_app.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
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

constexpr std::uint64_t kSceneSeed = 1;
constexpr int kSceneDays = 30;
constexpr int kNoticesShown = 10;
constexpr float kMinTableHeight = 120.0f;   // a table is at least this high (the window scrolls when it has less room)
constexpr float kPendingHeight = 110.0f;    // the list of the orders not arrived yet
constexpr float kTitleKept = 80.0f;         // at least this much of a window's title bar stays on the display

enum class Window { Desk, Products, Orders, Books, Why, Count };
constexpr int kWindowCount = static_cast<int>(Window::Count);

const char* const kTitles[kWindowCount] = {"朝の机###desk", "商品と値札###products", "発注###orders", "帳簿###books", "なぜ？###why"};
const char* const kMenuLabels[kWindowCount] = {"朝の机", "商品と値札", "発注", "帳簿", "なぜ？"};

// A window's default place: left, top, width and height as shares of the display (1920x1080 is the base, detail-ui.md U1.3).
// The three columns do not overlap: the products and the orders on the left, the books and 「なぜ？」 in the middle, the desk
// on the right. All of them are below the menu bar. The numbers are for the eye to adjust.
struct RectF { float x, y, w, h; };
constexpr RectF kRects[kWindowCount] = {
    {0.7448f, 0.0444f, 0.2500f, 0.9481f},   // the desk
    {0.0042f, 0.0444f, 0.4802f, 0.4074f},   // the products
    {0.0042f, 0.4630f, 0.4802f, 0.5296f},   // the orders
    {0.4917f, 0.0444f, 0.2490f, 0.4074f},   // the books
    {0.4917f, 0.4630f, 0.2490f, 0.5296f},   // why
};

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
std::string dayLabel(int day) { return std::to_string(day + 1) + "日目"; }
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
            startGame(newGame(data_, kSceneSeed));
            open_.fill(true);
            if (game_) return true;
            error = "scene desk-day1: the game could not be made";
        } else if (scene == "game-month") {
            startGame(newGame(data_, kSceneSeed));
            if (game_) {
                for (int i = 0; i < kSceneDays; ++i) {
                    autoMorning(*game_, false, kSceneSeed);
                    advance(*game_, AdvanceMode::OneDay);
                }
                open_[indexOf(Window::Books)] = true;
                open_[indexOf(Window::Why)] = true;
                whyProduct_ = topSeller();
                return true;
            }
            error = "scene game-month: the game could not be made";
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
        if (!desk && !month) return problems;
        if (!game_) {
            problems.push_back(scene + ": there is no game");
            return problems;
        }
        for (size_t w = 0; w < static_cast<size_t>(kWindowCount); ++w)
            if (open_[w] && !drawn_[w]) problems.push_back(scene + ": the window was not drawn: " + kTitles[w]);
        if (desk && visibleStore(*game_).day != 0) problems.push_back("desk-day1: the day is not the first one");
        if (month) {
            const ObsLog& obs = observations(*game_);
            const int days = static_cast<int>(obs.days.size());
            if (days != kSceneDays) problems.push_back("game-month: the log has " + std::to_string(days) + " days, not 30");
            const int lastDay = obs.days.empty() ? 0 : obs.days.back().day;
            if (!whyModel(data_, beliefs(*game_), obs, lastDay, std::string()).customers.available)
                problems.push_back("game-month: the customers' change cannot be explained");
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
                for (int n = 1; n < 1000; ++n) {
                    const auto aside = config_.saveDir / ("auto.unreadable-" + std::to_string(n) + ".json");
                    if (std::filesystem::exists(aside, ec)) continue;
                    std::filesystem::rename(autoSavePath(), aside, ec);
                    if (ec) { showOnDesk("読めない保存を移せないため、保存しませんでした。", true); return false; }
                    showOnDesk("読めない保存を " + aside.filename().u8string() + " に移しました。", false);
                    break;
                }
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
    void sendOrder(const OrderRow& row, Draft& draft) {
        const CommandReceipt receipt = placeOrder(*game_, row.productId, draft.value);
        ordersError_ = !receipt.accepted;
        if (receipt.accepted) {
            ordersMessage_ = "発注しました。";
        } else if ((receipt.error == CommandError::TooSmall || receipt.error == CommandError::BadValue) && row.minQty > 1) {
            ordersMessage_ = refusal(receipt.error) + "この品は " + std::to_string(row.minQty) + " 個ずつで発注できます。";
        } else {
            ordersMessage_ = refusal(receipt.error);
        }
        draft.base = row.suggest;
        draft.value = row.suggest;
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

    // The title screen: begin (a new game with the clock as its seed), go on (the automatic save), or quit.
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
        ImGui::SetCursorPos(ImVec2((size.x - w) * 0.5f, row));
        if (ImGui::Button("はじめる", ImVec2(w, buttonHeight))) {
            startGame(newGame(data_, clockSeed()));
            if (!game_) titleMessage_ = "ゲームを始められませんでした。";
        }
        row += buttonHeight + 10.0f;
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

    std::uint64_t clockSeed() const {
        const std::chrono::steady_clock::duration now = std::chrono::steady_clock::now().time_since_epoch();
        return static_cast<std::uint64_t>(now.count());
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
            for (size_t w = 0; w < static_cast<size_t>(kWindowCount); ++w) ImGui::MenuItem(kMenuLabels[w], nullptr, &open_[w]);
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
        if (open_[indexOf(Window::Desk)]) drawDesk(store);
    }

    // 朝の机 (detail-ui.md U2.1): the day, the money, the reputation, the day's buttons, and the notices (the newest first).
    void drawDesk(const VisibleStore& store) {
        if (beginWindow(Window::Desk)) {
            ImGui::TextUnformatted(store.dateText.c_str());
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
            }
            show(deskMessage_, deskError_);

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

            // The table fills the window above its last line, the answer to the last command.
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float tableHeight = (std::max)(kMinTableHeight, avail.y - ImGui::GetTextLineHeightWithSpacing());
            const ImGuiTableFlags flags = ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV
                                        | ImGuiTableFlags_ScrollY;
            if (ImGui::BeginTable("products", 8, flags, ImVec2((std::max)(50.0f, avail.x), tableHeight))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("商品", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("基準", ImGuiTableColumnFlags_WidthFixed, em * 3.6f);
                ImGui::TableSetupColumn("値札", ImGuiTableColumnFlags_WidthFixed, em * 3.6f);
                ImGui::TableSetupColumn("在庫", ImGuiTableColumnFlags_WidthFixed, em * 2.8f);
                ImGui::TableSetupColumn("昨日", ImGuiTableColumnFlags_WidthFixed, em * 2.8f);
                ImGui::TableSetupColumn("状態", ImGuiTableColumnFlags_WidthFixed, em * 3.8f);
                ImGui::TableSetupColumn("値段", ImGuiTableColumnFlags_WidthFixed, em * 4.6f);
                ImGui::TableSetupColumn("決める", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoHeaderLabel, em * 4.6f);
                ImGui::TableHeadersRow();
                const float boxWidth = em * 4.6f - ImGui::GetStyle().CellPadding.x * 2.0f;
                const ImU32 emptyRow = uiTone(UiTone::RedFaint);
                for (const ProductRow& row : rows) {
                    ImGui::TableNextRow();
                    if (row.stock <= 0) ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, emptyRow);
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(row.name.c_str());
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", row.name.c_str());
                    ImGui::TextDisabled("%s", joined(row.maker, row.size, row.categoryLabel).c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(yenText(row.basePrice).c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(yenText(row.price).c_str());
                    ImGui::TableNextColumn();
                    if (row.stock <= 0) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
                    ImGui::Text("%d", row.stock);
                    if (row.stock <= 0) ImGui::PopStyleColor();
                    ImGui::TableNextColumn();
                    if (row.recorded) ImGui::Text("%d", row.soldYesterday);
                    else ImGui::TextDisabled("－");
                    ImGui::TableNextColumn();
                    if (row.stockoutYesterday) {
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
                }
                ImGui::EndTable();
            }
            show(productsMessage_, productsError_);
        }
        ImGui::End();
    }

    // 発注 (detail-ui.md U2.4): every product with the suggestion, the box to type an order and the button to send it; under the
    // table, the orders not arrived yet.
    static std::string orderDetail(const OrderRow& row) {
        std::string lead = "当日に届く";
        if (row.leadDays == 1) lead = "翌日に届く";
        else if (row.leadDays > 1) lead = std::to_string(row.leadDays) + "日後に届く";
        return joined(row.supplierLabel, lead, std::to_string(row.minQty) + "個から");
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
                    ImGui::TextUnformatted(row.name.c_str());
                    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", row.name.c_str());
                    ImGui::TextDisabled("%s", orderDetail(row).c_str());
                    ImGui::TableNextColumn();
                    if (row.stock <= 0) ImGui::PushStyleColor(ImGuiCol_Text, uiTone(UiTone::Red));
                    ImGui::Text("%d", row.stock);
                    if (row.stock <= 0) ImGui::PopStyleColor();
                    ImGui::TableNextColumn();
                    if (row.inbound > 0) ImGui::Text("%d", row.inbound);
                    else ImGui::TextDisabled("－");
                    ImGui::TableNextColumn();
                    if (row.suggest > 0) ImGui::Text("%d", row.suggest);
                    else ImGui::TextDisabled("－");
                    // The typed order. Its start is the suggestion; Enter sends it (detail-ui.md U2.4). The draft follows the
                    // suggestion when it moves and nobody is typing, so a stale draft is never sent.
                    ImGui::TableNextColumn();
                    Draft& draft = orderDrafts_[row.productId];
                    const std::string box = "##order." + row.productId;
                    ImGui::SetNextItemWidth(boxWidth);
                    ImGui::InputInt(box.c_str(), &draft.value, 0, 0);
                    if (leftWithEnter()) sendOrder(row, draft);
                    else if (!ImGui::IsItemActive() && draft.base != row.suggest) {
                        draft.base = row.suggest;
                        draft.value = row.suggest;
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
        }
        ImGui::End();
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
    std::string productsMessage_, ordersMessage_, deskMessage_;   // the windows' last lines
    bool productsError_ = false, ordersError_ = false, deskError_ = false;
};

}  // namespace

std::vector<std::string> uiSceneNames() { return {"title", "desk-day1", "game-month"}; }

std::unique_ptr<UiApp> makeUiApp(const UiAppConfig& config, std::string& error) {
    DataResult result = loadGameData(config.assetsDir.u8string());
    if (!result.ok()) {
        error = result.problems.empty() ? std::string("the game data has a problem") : result.problems.front();
        return nullptr;
    }
    return std::make_unique<App>(config, std::move(result.data));
}

}  // namespace sm
