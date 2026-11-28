#include "d3d_device.h"

#include <wincodec.h>
#include "WICTextureLoader.h"

#include <cstring>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace sm {
namespace {

constexpr DXGI_FORMAT kFormat=DXGI_FORMAT_B8G8R8A8_UNORM;

std::wstring hex(HRESULT hr) {
    wchar_t text[16];
    swprintf_s(text,L"0x%08X",static_cast<unsigned>(hr));
    return text;
}

bool makeTargetView(D3dDevice& d,std::wstring& error) {
    const HRESULT hr=d.device->CreateRenderTargetView(d.target.Get(),nullptr,d.targetView.ReleaseAndGetAddressOf());
    if(FAILED(hr)) { error=L"CreateRenderTargetView "+hex(hr); return false; }
    return true;
}

bool takeBackBuffer(D3dDevice& d,std::wstring& error) {
    const HRESULT hr=d.swapChain->GetBuffer(0,IID_PPV_ARGS(d.target.ReleaseAndGetAddressOf()));
    if(FAILED(hr)) { error=L"GetBuffer "+hex(hr); return false; }
    return makeTargetView(d,error);
}

// The whole target copied to the CPU as top-down BGRA rows (stride width*4).
bool readBack(D3dDevice& d,std::vector<unsigned char>& pixels) {
    D3D11_TEXTURE2D_DESC desc{};
    d.target->GetDesc(&desc);
    desc.Usage=D3D11_USAGE_STAGING;
    desc.BindFlags=0;
    desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    desc.MiscFlags=0;
    ComPtr<ID3D11Texture2D> staging;
    if(FAILED(d.device->CreateTexture2D(&desc,nullptr,&staging))) return false;
    d.context->CopyResource(staging.Get(),d.target.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(FAILED(d.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped))) return false;
    const size_t row=static_cast<size_t>(desc.Width)*4;
    pixels.resize(row*desc.Height);
    for(UINT y=0;y<desc.Height;++y)
        std::memcpy(pixels.data()+row*y,static_cast<const unsigned char*>(mapped.pData)+static_cast<size_t>(mapped.RowPitch)*y,row);
    d.context->Unmap(staging.Get(),0);
    return true;
}

}  // namespace

bool d3dCreateForWindow(HWND window,int width,int height,bool forceWarp,D3dDevice& out,std::wstring& error) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount=2;
    sd.BufferDesc.Width=static_cast<UINT>(width);
    sd.BufferDesc.Height=static_cast<UINT>(height);
    sd.BufferDesc.Format=kFormat;
    sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow=window;
    sd.SampleDesc.Count=1;
    sd.Windowed=TRUE;
    sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
    const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0};
    HRESULT hr=E_FAIL;
    for(const D3D_DRIVER_TYPE type:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}) {
        if(forceWarp && type==D3D_DRIVER_TYPE_HARDWARE) continue;
        hr=D3D11CreateDeviceAndSwapChain(nullptr,type,nullptr,0,levels,1,D3D11_SDK_VERSION,&sd,&out.swapChain,&out.device,nullptr,
                                         &out.context);
        if(SUCCEEDED(hr)) { out.warp=(type==D3D_DRIVER_TYPE_WARP); break; }
    }
    if(FAILED(hr)) { error=L"D3D11CreateDeviceAndSwapChain "+hex(hr); return false; }
    // tasks/display-settings: Alt+Enter is the game's own borderless full screen (app_main.cpp); DXGI's own Alt+Enter, which
    // would take the swap chain to an exclusive mode, is turned off.
    ComPtr<IDXGIFactory> factory;
    if(SUCCEEDED(out.swapChain->GetParent(IID_PPV_ARGS(&factory))) && factory) factory->MakeWindowAssociation(window,DXGI_MWA_NO_ALT_ENTER);
    out.width=width;
    out.height=height;
    return takeBackBuffer(out,error);
}

bool d3dCreateOffscreen(int width,int height,bool useGpu,D3dDevice& out,std::wstring& error) {
    const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0};
    const D3D_DRIVER_TYPE type=useGpu?D3D_DRIVER_TYPE_HARDWARE:D3D_DRIVER_TYPE_WARP;
    HRESULT hr=D3D11CreateDevice(nullptr,type,nullptr,0,levels,1,D3D11_SDK_VERSION,&out.device,nullptr,&out.context);
    if(FAILED(hr)) { error=L"D3D11CreateDevice "+hex(hr); return false; }
    out.warp=!useGpu;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=static_cast<UINT>(width);
    desc.Height=static_cast<UINT>(height);
    desc.MipLevels=1;
    desc.ArraySize=1;
    desc.Format=kFormat;
    desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_DEFAULT;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    hr=out.device->CreateTexture2D(&desc,nullptr,&out.target);
    if(FAILED(hr)) { error=L"CreateTexture2D "+hex(hr); return false; }
    out.width=width;
    out.height=height;
    return makeTargetView(out,error);
}

void d3dResize(D3dDevice& d,int width,int height) {
    if(!d.swapChain || width<=0 || height<=0) return;
    d.pendingWidth=width;
    d.pendingHeight=height;
    d3dApplyPendingResize(d);
}

bool d3dApplyPendingResize(D3dDevice& d) {
    if(!d.swapChain || d.pendingWidth<=0 || d.pendingHeight<=0) return true;
    if(d.pendingWidth==d.width && d.pendingHeight==d.height && d.targetView) { d.pendingWidth=d.pendingHeight=0; return true; }
    d.targetView.Reset();
    d.target.Reset();
    // A failed resize keeps the wanted size; the next frame tries again (BUG-020). Without a target the frame is not drawn.
    if(FAILED(d.swapChain->ResizeBuffers(0,static_cast<UINT>(d.pendingWidth),static_cast<UINT>(d.pendingHeight),DXGI_FORMAT_UNKNOWN,0))) {
        std::wstring ignored;
        takeBackBuffer(d,ignored);   // the old buffers, when they are still there
        return false;
    }
    d.width=d.pendingWidth;
    d.height=d.pendingHeight;
    d.pendingWidth=d.pendingHeight=0;
    std::wstring ignored;
    return takeBackBuffer(d,ignored);
}

void d3dBeginFrame(D3dDevice& d,const float clearRgba[4]) {
    if(!d.targetView) return;
    ID3D11RenderTargetView* views[]={d.targetView.Get()};
    d.context->OMSetRenderTargets(1,views,nullptr);
    d.context->ClearRenderTargetView(d.targetView.Get(),clearRgba);
}

D3dPresentResult d3dPresent(D3dDevice& d) {
    if(!d.swapChain) return D3dPresentResult::Shown;
    const HRESULT hr=d.swapChain->Present(1,0);
    if(hr==DXGI_STATUS_OCCLUDED) return D3dPresentResult::Occluded;
    if(hr==DXGI_ERROR_DEVICE_REMOVED || hr==DXGI_ERROR_DEVICE_RESET || hr==DXGI_ERROR_DEVICE_HUNG) return D3dPresentResult::Lost;
    return D3dPresentResult::Shown;
}

bool d3dOccluded(D3dDevice& d) {
    return d.swapChain && d.swapChain->Present(0,DXGI_PRESENT_TEST)==DXGI_STATUS_OCCLUDED;
}

bool d3dReadPixel(D3dDevice& d,int x,int y,unsigned int& argb) {
    if(x<0 || y<0 || x>=d.width || y>=d.height) return false;
    std::vector<unsigned char> pixels;
    if(!readBack(d,pixels)) return false;
    const unsigned char* p=pixels.data()+(static_cast<size_t>(y)*d.width+x)*4;   // B G R A
    argb=(static_cast<unsigned>(p[3])<<24)|(static_cast<unsigned>(p[2])<<16)|(static_cast<unsigned>(p[1])<<8)|p[0];
    return true;
}

bool d3dSavePng(D3dDevice& d,const std::filesystem::path& file,std::wstring& error) {
    std::vector<unsigned char> pixels;
    if(!readBack(d,pixels)) { error=L"read back failed"; return false; }
    for(size_t i=3;i<pixels.size();i+=4) pixels[i]=0xFF;
    const HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    HRESULT hr=S_OK;
    {
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapEncoder> encoder;
        ComPtr<IWICBitmapFrameEncode> frame;
        WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
        const UINT stride=static_cast<UINT>(d.width)*4;
        if(SUCCEEDED(hr)) hr=CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory));
        if(SUCCEEDED(hr)) hr=factory->CreateStream(&stream);
        if(SUCCEEDED(hr)) hr=stream->InitializeFromFilename(file.c_str(),GENERIC_WRITE);
        if(SUCCEEDED(hr)) hr=factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder);
        if(SUCCEEDED(hr)) hr=encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache);
        if(SUCCEEDED(hr)) hr=encoder->CreateNewFrame(&frame,nullptr);
        if(SUCCEEDED(hr)) hr=frame->Initialize(nullptr);
        if(SUCCEEDED(hr)) hr=frame->SetSize(static_cast<UINT>(d.width),static_cast<UINT>(d.height));
        if(SUCCEEDED(hr)) hr=frame->SetPixelFormat(&format);
        if(SUCCEEDED(hr) && format!=GUID_WICPixelFormat32bppBGRA) hr=E_FAIL;
        if(SUCCEEDED(hr)) hr=frame->WritePixels(static_cast<UINT>(d.height),stride,static_cast<UINT>(pixels.size()),pixels.data());
        if(SUCCEEDED(hr)) hr=frame->Commit();
        if(SUCCEEDED(hr)) hr=encoder->Commit();
    }
    if(SUCCEEDED(init)) CoUninitialize();
    if(FAILED(hr)) { error=L"PNG "+hex(hr); return false; }
    return true;
}

ID3D11ShaderResourceView* d3dLoadTexture(D3dDevice& d,const std::filesystem::path& file) {
    std::error_code missing;
    if(!d.device || !std::filesystem::is_regular_file(file,missing)) return nullptr;
    // WIC needs COM on this thread, and the loader keeps its factory for the life of the process: COM is started once here and
    // left on (tasks/title-screen: a scene that drew an image before anything else had started COM got no image at all).
    static const HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    (void)com;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    if(FAILED(DirectX::CreateWICTextureFromFile(d.device.Get(),file.c_str(),nullptr,view.GetAddressOf())) || !view) return nullptr;
    d.textures.push_back(view);
    return view.Get();
}

}  // namespace sm
