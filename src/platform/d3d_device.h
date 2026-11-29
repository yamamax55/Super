#pragma once
#include <filesystem>
#include <string>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <wrl/client.h>

// The Direct3D 11 device of the new executable (tasks/dx11-rebuild/plan.md section 2.1). New executable only; the tests never
// build this file. d3d11.dll is delay-loaded (build-app.ps1; dxgi.dll is not imported at all), so nothing here may run
// before the --headless branch has returned.
namespace sm {

struct D3dDevice {
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<IDXGISwapChain> swapChain;         // none in an offscreen device (--capture-ui)
    Microsoft::WRL::ComPtr<ID3D11Texture2D> target;           // the back buffer, or the offscreen texture
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> targetView;
    int width=0, height=0;
    int pendingWidth=0, pendingHeight=0;   // a client size not yet applied to the swap chain (0: none)
    bool warp=false;   // drawn by WARP (the software rasterizer)
    std::vector<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> textures;   // the images d3dLoadTexture loaded
};

// A device that draws into window's swap chain: the hardware device, then WARP when that fails (or forceWarp).
bool d3dCreateForWindow(HWND window,int width,int height,bool forceWarp,D3dDevice& out,std::wstring& error);
// A device that draws into a width x height texture that is never shown (--capture-ui): WARP unless useGpu, so the same
// frame gives the same pixels on the same machine and Windows build (task.md C6; across machines it is not checked).
bool d3dCreateOffscreen(int width,int height,bool useGpu,D3dDevice& out,std::wstring& error);
// WM_SIZE: the swap chain's buffers to the new client size (nothing for an offscreen device or a zero size). A failed
// resize keeps the size as pending; d3dApplyPendingResize tries it again (call it before each frame).
void d3dResize(D3dDevice& device,int width,int height);
bool d3dApplyPendingResize(D3dDevice& device);
// Binds the target and clears it.
void d3dBeginFrame(D3dDevice& device,const float clearRgba[4]);
// Shows the frame (a swap chain only). Occluded: the window is hidden (wait before the next frame, BUG-020). Lost: the
// device was removed or reset (the caller tells the player and ends).
enum class D3dPresentResult { Shown, Occluded, Lost };
D3dPresentResult d3dPresent(D3dDevice& device);
// While the last Present said occluded: is the window still hidden (a test present that shows nothing).
bool d3dOccluded(D3dDevice& device);
// Writes the target as a PNG (BGRA read back through a staging texture, the alpha set to opaque).
bool d3dSavePng(D3dDevice& device,const std::filesystem::path& file,std::wstring& error);
// An image file (PNG and the other WIC formats) as a shader resource the device keeps until it is destroyed; nullptr
// when the file is absent or cannot be read (the caller then draws without it).
ID3D11ShaderResourceView* d3dLoadTexture(D3dDevice& device,const std::filesystem::path& file);
// Reads one pixel of the target as 0xAARRGGBB (the palette checks of task.md C10).
bool d3dReadPixel(D3dDevice& device,int x,int y,unsigned int& argb);

}  // namespace sm
