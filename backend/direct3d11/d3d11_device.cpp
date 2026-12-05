#include "d3d11_device.h"
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <new>
#include <stdio.h>
#include <wchar.h>

static char last_error[384];

/* Parse the ASCII diagnostic switch directly from the Unicode Windows command
   line. The executable path is never interpreted as a switch. */
static int requested_feature_level() {
    const wchar_t *cmd = GetCommandLineW();
    const wchar_t *key = L"--d3d-feature-level=";
    const size_t keylen = wcslen(key);
    const wchar_t *p = cmd;
    while ((p = wcsstr(p, key)) != NULL) {
        if (p != cmd && p[-1] != L' ' && p[-1] != L'\t' && p[-1] != L'"') { p += keylen; continue; }
        const wchar_t *v = p + keylen;
        struct level_name { const wchar_t *text; int value; };
        static const level_name names[] = {
            { L"11_1", D3D_FEATURE_LEVEL_11_1 }, { L"11_0", D3D_FEATURE_LEVEL_11_0 },
            { L"10_1", D3D_FEATURE_LEVEL_10_1 }, { L"10_0", D3D_FEATURE_LEVEL_10_0 },
            { L"9_3", D3D_FEATURE_LEVEL_9_3 }
        };
        for (unsigned i = 0; i < sizeof(names)/sizeof(names[0]); ++i) {
            const size_t n = wcslen(names[i].text);
            if (!wcsncmp(v, names[i].text, n) && (v[n] == 0 || v[n] == L' ' || v[n] == L'\t' || v[n] == L'"')) return names[i].value;
        }
        snprintf(last_error, sizeof(last_error), "Feature level solicitado invalido. Use 11_1, 11_0, 10_1, 10_0 ou 9_3.");
        return -1;
    }
    return 0;
}

extern "C" const char *vl_d3d11_last_error(void) { return last_error; }

struct vl_d3d11_device {
    ID3D11Device *device;
    ID3D11DeviceContext *context;
    IDXGISwapChain *swapchain;
    ID3D11RenderTargetView *target;
    D3D_FEATURE_LEVEL level;
};

static HRESULT create_target(vl_d3d11_device *d) {
    ID3D11Texture2D *buffer = NULL;
    HRESULT hr = d->swapchain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&buffer);
    if (SUCCEEDED(hr)) {
        hr = d->device->CreateRenderTargetView(buffer, NULL, &d->target);
        buffer->Release();
    }
    return hr;
}

extern "C" long vl_d3d11_create(void *hwnd, unsigned width, unsigned height, vl_d3d11_device **out) {
    if (!hwnd || !width || !height || !out) return E_INVALIDARG;
    *out = NULL;
    last_error[0] = 0;
    const int requested = requested_feature_level();
    if (requested < 0) return E_INVALIDARG;
    vl_d3d11_device *d = new (std::nothrow) vl_d3d11_device();
    if (!d) return E_OUTOFMEMORY;
    DXGI_SWAP_CHAIN_DESC desc = {};
    desc.BufferDesc.Width = width; desc.BufferDesc.Height = height;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1; desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2; desc.OutputWindow = (HWND)hwnd; desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0, D3D_FEATURE_LEVEL_9_3 };
    const D3D_FEATURE_LEVEL selected = (D3D_FEATURE_LEVEL)requested;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0,
        requested ? &selected : levels, requested ? 1 : 4, D3D11_SDK_VERSION, &desc, &d->swapchain, &d->device, &d->level, &d->context);
    if (!requested && hr == E_INVALIDARG) {
        hr = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0,
            levels + 1, 3, D3D11_SDK_VERSION, &desc, &d->swapchain, &d->device, &d->level, &d->context);
    }
    if (SUCCEEDED(hr)) hr = create_target(d);
    if (FAILED(hr)) {
        if (requested) snprintf(last_error, sizeof(last_error), "Direct3D 11: o feature level solicitado 0x%x nao pode ser criado (HRESULT 0x%08lx).", requested, (unsigned long)hr);
        else snprintf(last_error, sizeof(last_error), "Direct3D 11: falha ao criar dispositivo, swap chain ou render target (HRESULT 0x%08lx); necessario feature level 10_0 ou superior. O nivel 9_3 esta disponivel apenas para diagnostico experimental.", (unsigned long)hr);
        vl_d3d11_destroy(d); return hr;
    }
    fprintf(stderr, "Direct3D 11 feature level selecionado: 0x%x%s\n", (unsigned)d->level, requested ? " (diagnostico)" : "");
    IDXGIDevice *dxgi = NULL;
    IDXGIAdapter *adapter = NULL;
    if (SUCCEEDED(d->device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi))) {
        if (SUCCEEDED(dxgi->GetAdapter(&adapter))) {
            DXGI_ADAPTER_DESC info = {};
            if (SUCCEEDED(adapter->GetDesc(&info))) {
                char name[512] = {};
                WideCharToMultiByte(CP_UTF8, 0, info.Description, -1, name, sizeof(name), NULL, NULL);
                fprintf(stderr, "GPU: %s vendor=0x%04x device=0x%04x\n", name, info.VendorId, info.DeviceId);
            }
            LARGE_INTEGER version = {};
            if (SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &version)))
                fprintf(stderr, "Driver: %u.%u.%u.%u\n", (unsigned)((version.HighPart >> 16) & 0xffff), (unsigned)(version.HighPart & 0xffff), (unsigned)((version.LowPart >> 16) & 0xffff), (unsigned)(version.LowPart & 0xffff));
            else fprintf(stderr, "Driver version: unavailable\n");
            adapter->Release();
        }
        dxgi->Release();
    }
    UINT format_support = 0;
    if (SUCCEEDED(d->device->CheckFormatSupport(DXGI_FORMAT_R8G8B8A8_UNORM, &format_support)))
        fprintf(stderr, "RGBA8_UNORM format support=0x%x; texture and render target RGBA8_UNORM\n", format_support);
    fprintf(stderr, "Shaders: %s; blending: SRC_ALPHA/INV_SRC_ALPHA, food: SRC_ALPHA/ONE; compatibility: %s\n", d->level == D3D_FEATURE_LEVEL_9_3 ? "4_0_level_9_3" : "4_0", d->level == D3D_FEATURE_LEVEL_9_3 ? "experimental 9_3" : "standard");
    *out = d;
    return S_OK;
}

extern "C" long vl_d3d11_resize(vl_d3d11_device *d, unsigned width, unsigned height) {
    if (!d || !width || !height) return E_INVALIDARG;
    d->context->OMSetRenderTargets(0, NULL, NULL);
    if (d->target) { d->target->Release(); d->target = NULL; }
    HRESULT hr = d->swapchain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    return FAILED(hr) ? hr : create_target(d);
}
extern "C" long vl_d3d11_present(vl_d3d11_device *d, int vsync) {
    return d ? d->swapchain->Present(vsync ? 1 : 0, 0) : E_INVALIDARG;
}
extern "C" void vl_d3d11_destroy(vl_d3d11_device *d) {
    if (!d) return;
    if (d->context) d->context->ClearState();
    if (d->target) d->target->Release();
    if (d->swapchain) d->swapchain->Release();
    if (d->context) d->context->Release();
    if (d->device) d->device->Release();
    delete d;
}
extern "C" unsigned vl_d3d11_feature_level(const vl_d3d11_device *d) { return d ? (unsigned)d->level : 0; }
extern "C" void *vl_d3d11_native_device(vl_d3d11_device *d) { return d ? d->device : NULL; }
extern "C" void *vl_d3d11_native_context(vl_d3d11_device *d) { return d ? d->context : NULL; }
extern "C" void *vl_d3d11_native_target(vl_d3d11_device *d) { return d ? d->target : NULL; }
