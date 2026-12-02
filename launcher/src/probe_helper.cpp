#include <windows.h>
#include "graphics_probe.h"
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    HWND w=CreateWindowExW(0,L"STATIC",L"Vlither GPU probe",WS_OVERLAPPED,0,0,64,64,NULL,NULL,inst,NULL);
    if (!w) return 8;
    vl_graphics_probe p; vl_probe_graphics(w,&p); DestroyWindow(w);
    return (p.vulkan_ok?1:0) | (p.d3d11_ok?2:0);
}
