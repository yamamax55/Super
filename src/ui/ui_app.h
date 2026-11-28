#pragma once
// The game's screens as one object the platform drives (docs/detail-ui.md U1). app_main creates it, calls frame() once per frame
// between ImGui::NewFrame and ImGui::Render, and the capture (--capture-ui) calls prepareScene first.
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace sm {

struct UiAppConfig {
    std::filesystem::path assetsDir;   // beside the executable: assets/*.json
    std::filesystem::path saveDir;     // %LOCALAPPDATA%\Super\saves (a capture passes its own folder)
};

class UiApp {
public:
    virtual ~UiApp() = default;
    virtual void frame() = 0;
    // Sets the screens to a named scene (docs/detail-ui.md U6). False with a reason for an unknown scene or a failed set-up.
    virtual bool prepareScene(const std::string& scene, std::string& error) = 0;
    // A scene's own check after it was drawn (window counts and so on). Empty: passed.
    virtual std::vector<std::string> checkScene(const std::string& scene) = 0;
    virtual bool quitRequested() const = 0;
};

std::vector<std::string> uiSceneNames();
std::unique_ptr<UiApp> makeUiApp(const UiAppConfig& config, std::string& error);

}  // namespace sm
