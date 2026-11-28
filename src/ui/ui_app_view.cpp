// The game's screens (docs/detail-ui.md). MVP stage M0: the title screen only. Drawing only: the rules are in sim/ and below.
#include "ui/ui_app.h"

#include "platform/ui_style.h"
#include "vendor/imgui/imgui.h"

namespace sm {
namespace {

class App final : public UiApp {
public:
    explicit App(UiAppConfig config) : config_(std::move(config)) {}
    void frame() override { drawTitle(); }
    bool prepareScene(const std::string& scene, std::string& error) override {
        if (scene == "title") return true;
        error = "scene not built yet: " + scene;
        return false;
    }
    std::vector<std::string> checkScene(const std::string&) override { return {}; }
    bool quitRequested() const override { return quit_; }

private:
    void drawTitle() {
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(size);
        ImGui::Begin("題名###title", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground);
        if (ImFont* font = uiTitleFont()) ImGui::PushFont(font, 96.0f);
        const char* title = "Super";
        const ImVec2 t = ImGui::CalcTextSize(title);
        ImGui::SetCursorPos(ImVec2((size.x - t.x) * 0.5f, size.y * 0.30f));
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(uiGold()), "%s", title);
        if (uiTitleFont()) ImGui::PopFont();
        const char* sub = "スーパーマーケット経営シミュレーション";
        const ImVec2 s = ImGui::CalcTextSize(sub);
        ImGui::SetCursorPos(ImVec2((size.x - s.x) * 0.5f, size.y * 0.30f + t.y + 16.0f));
        ImGui::TextUnformatted(sub);
        const float w = 280.0f;
        ImGui::SetCursorPos(ImVec2((size.x - w) * 0.5f, size.y * 0.58f));
        ImGui::Button("はじめる", ImVec2(w, 44.0f));
        ImGui::SetCursorPosX((size.x - w) * 0.5f);
        if (ImGui::Button("終わる", ImVec2(w, 44.0f))) quit_ = true;
        ImGui::End();
    }
    UiAppConfig config_;
    bool quit_ = false;
};

}  // namespace

std::vector<std::string> uiSceneNames() { return {"title"}; }
std::unique_ptr<UiApp> makeUiApp(const UiAppConfig& config, std::string&) { return std::make_unique<App>(config); }

}  // namespace sm
