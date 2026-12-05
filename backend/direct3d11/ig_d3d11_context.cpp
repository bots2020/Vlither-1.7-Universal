#include "../../ignite/src/graphics/ig_context.h"
#include "d3d11_device.h"
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../app/src/launcher_ipc.h"
static int context_graphics_failure;
extern "C" int ig_context_graphics_failure(void) { return context_graphics_failure; }

static void report_error(const char *stage, long hr) {
    char text[512];
    if (vl_d3d11_last_error()[0] && strcmp(stage, "criacao do dispositivo") == 0)
        snprintf(text, sizeof(text), "%s", vl_d3d11_last_error());
    else snprintf(text, sizeof(text), "Direct3D 11: %s falhou (0x%08lX). Verifique o driver da GPU e o suporte ao feature level 10.0 ou superior.", stage, (unsigned long)hr);
    fprintf(stderr, "%s\n", text);
    if (!vl_launcher_is_managed()) MessageBoxA(NULL, text, "Vlither - erro grafico", MB_OK | MB_ICONERROR);
}

extern "C" ig_context *ig_context_create(ig_window *window, float resolution, int vsync) {
    context_graphics_failure = 0;
    if (!window || !window->native_handle || window->dim.x <= 0 || window->dim.y <= 0) return NULL;
    ig_context *c = (ig_context *)calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->default_frame.resolution.x = (int)(window->dim.x * resolution);
    c->default_frame.resolution.y = (int)(window->dim.y * resolution);
    c->fif = 1; c->frame_idx = 0; c->vsync = vsync;
    long hr = vl_d3d11_create(glfwGetWin32Window(window->native_handle), window->dim.x, window->dim.y, &c->d3d);
    if (FAILED(hr)) { context_graphics_failure = 1; report_error("criacao do dispositivo", hr); free(c); return NULL; }
    return c;
}
extern "C" int ig_context_begin(ig_context *c) { (void)c; return 1; }
extern "C" int ig_context_end(ig_context *c) {
    long hr = vl_d3d11_present(c->d3d, c->vsync);
    if (FAILED(hr)) { report_error("apresentacao", hr); return 0; }
    return 1;
}
extern "C" void ig_context_finish(ig_context *c) { (void)c; }
extern "C" void ig_context_resize(ig_context *c, ig_window *window, float resolution, int vsync) {
    c->vsync = vsync;
    if (window->dim.x <= 0 || window->dim.y <= 0) return;
    fprintf(stderr, "Direct3D 11 %u-bit: redimensionando %dx%d para %dx%d.\n", (unsigned)(sizeof(void*) * 8), c->default_frame.resolution.x, c->default_frame.resolution.y, window->dim.x, window->dim.y);
    long hr = vl_d3d11_resize(c->d3d, window->dim.x, window->dim.y);
    if (FAILED(hr)) { report_error("redimensionamento", hr); exit(EXIT_FAILURE); }
    c->default_frame.resolution.x = (int)(window->dim.x * resolution);
    c->default_frame.resolution.y = (int)(window->dim.y * resolution);
    fprintf(stderr, "Direct3D 11: swapchain redimensionada.\n");
}
extern "C" void ig_context_destroy(ig_context *c) {
    if (c) { vl_d3d11_destroy(c->d3d); free(c); }
}
