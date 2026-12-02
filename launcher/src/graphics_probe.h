#ifndef VLITHER_LAUNCHER_GRAPHICS_PROBE_H
#define VLITHER_LAUNCHER_GRAPHICS_PROBE_H
#include <windows.h>

typedef struct vl_graphics_probe {
    int vulkan_ok;
    int d3d11_ok;
    unsigned int d3d_feature_level;
    wchar_t gpu_name[256];
    wchar_t vulkan_reason[256];
    wchar_t d3d_reason[256];
} vl_graphics_probe;

/* The HWND must be a real Win32 window so presentation can be checked. */
void vl_probe_graphics(HWND window, vl_graphics_probe *result);
#endif
