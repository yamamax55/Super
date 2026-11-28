// The executable's entry (MVP; docs/detail-build-test.md section 2). Written new for Super instead of g4exlike's app_main.cpp,
// which drew the space game's screens: a window with Direct3D 11 and Dear ImGui, --capture-ui (an offscreen 1920x1080 frame
// saved as PNG) and --headless (the days without a window; d3d11.dll is delay-loaded and never touched there).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "platform/crash_handler.h"
#include "platform/crash_log.h"
#include "platform/d3d_device.h"
#include "platform/ui_style.h"
#include "headless/headless_cli.h"
#include "ui/ui_app.h"
#include "vendor/imgui/imgui.h"
#include "vendor/imgui/backends/imgui_impl_dx11.h"
#include "vendor/imgui/backends/imgui_impl_win32.h"
#include "vendor/implot/implot.h"

#include <shellapi.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace sm {
namespace {

constexpr wchar_t kProductNameWide[] = L"Super";
D3dDevice* g_device = nullptr;

std::string narrow(const std::wstring& text) {
    if (text.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), out.data(), n, nullptr, nullptr);
    return out;
}
void report(const std::string& line) { std::fprintf(stdout, "%s\n", line.c_str()); std::fflush(stdout); }

std::filesystem::path executableDirectory() {
    wchar_t buffer[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(std::wstring(buffer, n)).parent_path();
}
std::filesystem::path userFolder() {
    wchar_t* root = nullptr;
    size_t length = 0;
    std::filesystem::path folder = executableDirectory();
    if (_wdupenv_s(&root, &length, L"LOCALAPPDATA") == 0 && root && *root) folder = std::filesystem::path(root) / L"Super";
    std::free(root);
    return folder;
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam)) return 1;
    switch (message) {
    case WM_SIZE:
        if (g_device && wParam != SIZE_MINIMIZED) d3dResize(*g_device, LOWORD(lParam), HIWORD(lParam));
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xFFF0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

HWND makeWindow(HINSTANCE instance, int clientWidth, int clientHeight) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"Super";
    RegisterClassExW(&wc);
    RECT rect{0, 0, clientWidth, clientHeight};
    AdjustWindowRectEx(&rect, WS_OVERLAPPEDWINDOW, FALSE, 0);
    return CreateWindowExW(0, wc.lpszClassName, kProductNameWide, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, instance, nullptr);
}

void startImGui(HWND window, D3dDevice& d, const char* iniFile) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = iniFile;
    uiApplyStyle();
    uiLoadFont(io, 18.0f, false);
    uiLoadTitleFont(io, false);
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX11_Init(d.device.Get(), d.context.Get());
}
void stopImGui() {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();
}
// fixedSize: the capture's 1920x1080, set after the Win32 backend (which reads the hidden window's client size, smaller than
// the requested one on a small desktop).
void drawFrame(D3dDevice& d, UiApp& app, bool fixedSize = false) {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    if (fixedSize) ImGui::GetIO().DisplaySize = ImVec2(static_cast<float>(d.width), static_cast<float>(d.height));
    ImGui::NewFrame();
    app.frame();
    ImGui::Render();
    float clear[4];
    uiClearColor(clear);
    d3dBeginFrame(d, clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}

int runWindow(HINSTANCE instance) {
    const HWND window = makeWindow(instance, 1600, 900);
    if (!window) return 1;
    RECT client{};
    GetClientRect(window, &client);
    D3dDevice d;
    std::wstring error;
    if (!d3dCreateForWindow(window, client.right - client.left, client.bottom - client.top, false, d, error)) {
        MessageBoxW(nullptr, (L"Direct3D 11 を初期化できませんでした。\n" + error).c_str(), kProductNameWide, MB_OK | MB_ICONERROR);
        return 1;
    }
    g_device = &d;
    const std::filesystem::path settings = userFolder() / L"settings";
    std::error_code ec;
    std::filesystem::create_directories(settings, ec);
    static std::string iniFile;
    iniFile = narrow((settings / L"imgui.ini").wstring());
    startImGui(window, d, iniFile.c_str());
    std::string appError;
    auto app = makeUiApp(UiAppConfig{executableDirectory() / L"assets", userFolder() / L"saves"}, appError);
    if (!app) {
        MessageBoxW(window, (L"データを読めませんでした。\n" + std::filesystem::u8path(appError).wstring()).c_str(), kProductNameWide,
                    MB_OK | MB_ICONERROR);
        stopImGui();
        return 1;
    }
    ShowWindow(window, SW_SHOWDEFAULT);
    UpdateWindow(window);
    bool running = true;
    while (running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) running = false;
        }
        if (!running) break;
        if (IsIconic(window)) { Sleep(16); continue; }
        d3dApplyPendingResize(d);
        drawFrame(d, *app);
        if (d3dPresent(d) == D3dPresentResult::Lost) break;
        if (app->quitRequested()) DestroyWindow(window);
    }
    app.reset();
    stopImGui();
    g_device = nullptr;
    return 0;
}

// --capture-ui <scene> --out <folder>: draws the scene offscreen at 1920x1080 (WARP), saves <scene>.png and prints the check.
// 0: drawn and the scene's check passed, 12: the check failed (the PNG is still written), 2: an unknown scene or a set-up error.
int runCapture(HINSTANCE instance, const std::string& scene, const std::filesystem::path& out) {
    const auto names = uiSceneNames();
    if (std::find(names.begin(), names.end(), scene) == names.end()) {
        std::string list;
        for (const auto& n : names) list += (list.empty() ? "" : ", ") + n;
        report("capture: unknown scene '" + scene + "' (scenes: " + list + ")");
        return 2;
    }
    const HWND window = makeWindow(instance, 1920, 1080);
    D3dDevice d;
    std::wstring error;
    if (!window || !d3dCreateOffscreen(1920, 1080, false, d, error)) { report("capture: no device: " + narrow(error)); return 2; }
    startImGui(window, d, nullptr);
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    std::string appError;
    auto app = makeUiApp(UiAppConfig{executableDirectory() / L"assets", out / L"saves"}, appError);
    if (!app || !app->prepareScene(scene, appError)) { report("capture: " + appError); stopImGui(); return 2; }
    for (int i = 0; i < 4; ++i) drawFrame(d, *app, true);   // ImGui lays the windows out over the first frames
    const auto problems = app->checkScene(scene);
    const auto png = out / std::filesystem::u8path(scene + ".png");
    if (!d3dSavePng(d, png, error)) { report("capture: PNG not written: " + narrow(error)); stopImGui(); return 2; }
    for (const auto& p : problems) report("capture: check failed: " + p);
    report("capture: " + scene + " " + (problems.empty() ? "passed" : "failed") + (d.warp ? " (WARP)" : ""));
    app.reset();
    stopImGui();
    return problems.empty() ? 0 : 12;
}

}  // namespace
}  // namespace sm

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.push_back(sm::narrow(argv[i]));
    LocalFree(argv);
    if (!args.empty() && args[0] == "--headless") {
        std::string line;
        std::vector<std::string> rest(args.begin() + 1, args.end());
        rest.push_back("--assets");
        rest.push_back(sm::narrow((sm::executableDirectory() / L"assets").wstring()));
        const int code = sm::runHeadless(rest, line);
        sm::report(line);
        return code;
    }
    sm::installCrashHandler(sm::crashLogFolder(), args.empty(), L"window");
    for (size_t i = 0; i + 1 < args.size(); ++i) {
        if (args[i] == "--capture-ui") {
            std::filesystem::path out = std::filesystem::current_path();
            for (size_t j = 0; j + 1 < args.size(); ++j) if (args[j] == "--out") out = std::filesystem::u8path(args[j + 1]);
            return sm::runCapture(instance, args[i + 1], out);
        }
    }
    return sm::runWindow(instance);
}
