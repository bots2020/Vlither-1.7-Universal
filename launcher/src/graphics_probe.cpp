#define VK_USE_PLATFORM_WIN32_KHR
#define WIN32_LEAN_AND_MEAN
#include "graphics_probe.h"
#include <vulkan/vulkan.h>
#include <d3d11.h>
#include <dxgi.h>
#include <cstdio>
#include <cstring>
#include <vector>

static void probe_d3d(vl_graphics_probe *r) {
    HMODULE lib = LoadLibraryW(L"d3d11.dll");
    if (!lib) { wcscpy(r->d3d_reason, L"D3D11.dll nao disponivel"); return; }
    typedef HRESULT (WINAPI *CreateDevice)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT,
        const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
    CreateDevice create = (CreateDevice)GetProcAddress(lib, "D3D11CreateDevice");
    if (!create) { wcscpy(r->d3d_reason, L"D3D11CreateDevice indisponivel"); FreeLibrary(lib); return; }
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    ID3D11Device *device = NULL; ID3D11DeviceContext *context = NULL;
    D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_9_1;
    HRESULT hr = create(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, levels, 4,
        D3D11_SDK_VERSION, &device, &level, &context);
    if (hr == E_INVALIDARG) hr = create(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0,
        levels + 1, 3, D3D11_SDK_VERSION, &device, &level, &context);
    if (SUCCEEDED(hr)) {
        r->d3d11_ok = 1; r->d3d_feature_level = (unsigned)level;
        IDXGIDevice *dxgi = NULL; IDXGIAdapter *adapter = NULL;
        if (SUCCEEDED(device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgi))) {
            if (SUCCEEDED(dxgi->GetAdapter(&adapter))) {
                DXGI_ADAPTER_DESC desc = {};
                if (SUCCEEDED(adapter->GetDesc(&desc))) wcsncpy(r->gpu_name, desc.Description, 255);
                adapter->Release();
            }
            dxgi->Release();
        }
        context->Release(); device->Release();
    } else swprintf(r->d3d_reason, 256, L"Dispositivo D3D11 10_0+ indisponivel (0x%08lx)", (unsigned long)hr);
    FreeLibrary(lib);
}

static void probe_vulkan(HWND window, vl_graphics_probe *r) {
    HMODULE lib = LoadLibraryW(L"vulkan-1.dll");
    if (!lib) { wcscpy(r->vulkan_reason, L"Vulkan Loader ausente"); return; }
    PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)GetProcAddress(lib, "vkGetInstanceProcAddr");
    if (!get) { wcscpy(r->vulkan_reason, L"Vulkan Loader invalido"); FreeLibrary(lib); return; }
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)get(NULL, "vkCreateInstance");
    const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
    VkApplicationInfo app = {}; app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO; app.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo ci = {}; ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; ci.pApplicationInfo = &app;
    ci.enabledExtensionCount = 2; ci.ppEnabledExtensionNames = extensions;
    VkInstance instance = VK_NULL_HANDLE;
    if (!create || create(&ci, NULL, &instance) != VK_SUCCESS) {
        wcscpy(r->vulkan_reason, L"Nao foi possivel criar instancia Vulkan 1.0 e superficie Win32"); FreeLibrary(lib); return;
    }
#define LOAD(name) PFN_##name name = (PFN_##name)get(instance, #name)
    LOAD(vkDestroyInstance); LOAD(vkCreateWin32SurfaceKHR); LOAD(vkDestroySurfaceKHR);
    LOAD(vkEnumeratePhysicalDevices); LOAD(vkGetPhysicalDeviceQueueFamilyProperties);
    LOAD(vkGetPhysicalDeviceSurfaceSupportKHR); LOAD(vkEnumerateDeviceExtensionProperties);
    LOAD(vkGetPhysicalDeviceSurfaceFormatsKHR); LOAD(vkGetPhysicalDeviceSurfacePresentModesKHR);
    LOAD(vkGetPhysicalDeviceSurfaceCapabilitiesKHR); LOAD(vkGetDeviceProcAddr);
    LOAD(vkCreateDevice); LOAD(vkDestroyDevice);
    if (!vkDestroyInstance || !vkCreateWin32SurfaceKHR || !vkDestroySurfaceKHR || !vkEnumeratePhysicalDevices ||
        !vkGetPhysicalDeviceQueueFamilyProperties || !vkGetPhysicalDeviceSurfaceSupportKHR ||
        !vkEnumerateDeviceExtensionProperties || !vkGetPhysicalDeviceSurfaceFormatsKHR || !vkGetPhysicalDeviceSurfacePresentModesKHR ||
        !vkCreateDevice || !vkDestroyDevice || !vkGetPhysicalDeviceSurfaceCapabilitiesKHR || !vkGetDeviceProcAddr) {
        wcscpy(r->vulkan_reason, L"Funcoes Vulkan obrigatorias indisponiveis");
        if (vkDestroyInstance) vkDestroyInstance(instance, NULL);
        FreeLibrary(lib);
        return;
    }
    VkWin32SurfaceCreateInfoKHR sci = {}; sci.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    sci.hinstance = GetModuleHandleW(NULL); sci.hwnd = window;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (vkCreateWin32SurfaceKHR(instance, &sci, NULL, &surface) == VK_SUCCESS) {
        uint32_t count = 0;
        if (vkEnumeratePhysicalDevices(instance, &count, NULL) == VK_SUCCESS && count) {
            std::vector<VkPhysicalDevice> devices(count);
            if (vkEnumeratePhysicalDevices(instance, &count, devices.data()) == VK_SUCCESS) {
                for (uint32_t i=0; i<count && !r->vulkan_ok; ++i) {
                    uint32_t ec=0, qc=0, formats=0, modes=0;
                    if (vkEnumerateDeviceExtensionProperties(devices[i], NULL, &ec, NULL) != VK_SUCCESS) continue;
                    std::vector<VkExtensionProperties> exts(ec);
                    if (vkEnumerateDeviceExtensionProperties(devices[i], NULL, &ec, exts.data()) != VK_SUCCESS) continue;
                    bool swapchain=false;
                    for (uint32_t j=0; j<ec; ++j) if (!strcmp(exts[j].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) swapchain=true;
                    if (!swapchain || vkGetPhysicalDeviceSurfaceFormatsKHR(devices[i], surface, &formats, NULL) != VK_SUCCESS || !formats ||
                        vkGetPhysicalDeviceSurfacePresentModesKHR(devices[i], surface, &modes, NULL) != VK_SUCCESS || !modes) continue;
                    std::vector<VkSurfaceFormatKHR> surface_formats(formats);
                    std::vector<VkPresentModeKHR> present_modes(modes);
                    if (vkGetPhysicalDeviceSurfaceFormatsKHR(devices[i],surface,&formats,surface_formats.data()) != VK_SUCCESS ||
                        vkGetPhysicalDeviceSurfacePresentModesKHR(devices[i],surface,&modes,present_modes.data()) != VK_SUCCESS) continue;
                    bool format_ok=false, fifo=false, immediate=false;
                    for(uint32_t k=0;k<formats;++k) if(surface_formats[k].format==VK_FORMAT_B8G8R8A8_UNORM && surface_formats[k].colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) format_ok=true;
                    for(uint32_t k=0;k<modes;++k) {if(present_modes[k]==VK_PRESENT_MODE_FIFO_KHR) fifo=true; if(present_modes[k]==VK_PRESENT_MODE_IMMEDIATE_KHR) immediate=true;}
                    if(!format_ok || !fifo || !immediate) continue;
                    vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &qc, NULL);
                    std::vector<VkQueueFamilyProperties> queues(qc);
                    vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &qc, queues.data());
                    for (uint32_t j=0; j<qc; ++j) {
                        VkBool32 present=VK_FALSE;
                        if ((queues[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) && (queues[j].queueFlags & VK_QUEUE_COMPUTE_BIT) && queues[j].queueCount &&
                            vkGetPhysicalDeviceSurfaceSupportKHR(devices[i], j, surface, &present) == VK_SUCCESS && present) {
                            float priority=1.0f;
                            VkDeviceQueueCreateInfo qci={}; qci.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
                            qci.queueFamilyIndex=j; qci.queueCount=1; qci.pQueuePriorities=&priority;
                            const char *swapchain_name=VK_KHR_SWAPCHAIN_EXTENSION_NAME;
                            VkDeviceCreateInfo dci={}; dci.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
                            dci.queueCreateInfoCount=1; dci.pQueueCreateInfos=&qci;
                            dci.enabledExtensionCount=1; dci.ppEnabledExtensionNames=&swapchain_name;
                            VkDevice device=VK_NULL_HANDLE;
                            if (vkCreateDevice(devices[i], &dci, NULL, &device)==VK_SUCCESS) {
                                VkSurfaceCapabilitiesKHR caps={};
                                PFN_vkCreateSwapchainKHR create_swap=(PFN_vkCreateSwapchainKHR)vkGetDeviceProcAddr(device,"vkCreateSwapchainKHR");
                                PFN_vkDestroySwapchainKHR destroy_swap=(PFN_vkDestroySwapchainKHR)vkGetDeviceProcAddr(device,"vkDestroySwapchainKHR");
                                if(create_swap && destroy_swap && vkGetPhysicalDeviceSurfaceCapabilitiesKHR(devices[i],surface,&caps)==VK_SUCCESS &&
                                   caps.currentExtent.width!=UINT32_MAX && caps.currentExtent.width>0 && caps.currentExtent.height>0 &&
                                   (!caps.maxImageCount || caps.minImageCount+1<=caps.maxImageCount) &&
                                   (caps.supportedUsageFlags&VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) && (caps.supportedCompositeAlpha&VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)) {
                                    VkSwapchainCreateInfoKHR sc={}; sc.sType=VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
                                    sc.surface=surface;sc.minImageCount=caps.minImageCount+1;sc.imageFormat=VK_FORMAT_B8G8R8A8_UNORM;
                                    sc.imageColorSpace=VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;sc.imageExtent=caps.currentExtent;
                                    sc.imageArrayLayers=1;sc.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;sc.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;
                                    sc.preTransform=caps.currentTransform;sc.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;sc.presentMode=VK_PRESENT_MODE_FIFO_KHR;
                                    VkSwapchainKHR chain=VK_NULL_HANDLE;
                                    if(create_swap(device,&sc,NULL,&chain)==VK_SUCCESS) {destroy_swap(device,chain,NULL);r->vulkan_ok=1;}
                                }
                                vkDestroyDevice(device, NULL); if(r->vulkan_ok) break;
                            }
                        }
                    }
                }
            }
        }
        vkDestroySurfaceKHR(instance, surface, NULL);
    }
    if (!r->vulkan_ok) wcscpy(r->vulkan_reason, L"Nenhuma GPU com fila grafica, apresentacao e swapchain Vulkan");
    vkDestroyInstance(instance, NULL); FreeLibrary(lib);
}

void vl_probe_graphics(HWND window, vl_graphics_probe *r) {
    ZeroMemory(r, sizeof(*r));
    probe_d3d(r);
    probe_vulkan(window, r);
}
