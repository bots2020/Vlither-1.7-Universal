#ifndef VLITHER_D3D11_DEVICE_H
#define VLITHER_D3D11_DEVICE_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vl_d3d11_device vl_d3d11_device;
/* hwnd is a Win32 HWND. HRESULT values are returned as signed long. */
long vl_d3d11_create(void *hwnd, unsigned width, unsigned height, vl_d3d11_device **out);
long vl_d3d11_resize(vl_d3d11_device *device, unsigned width, unsigned height);
long vl_d3d11_present(vl_d3d11_device *device, int vsync);
void vl_d3d11_destroy(vl_d3d11_device *device);
unsigned vl_d3d11_feature_level(const vl_d3d11_device *device);
/* Optional diagnostic flag: --d3d-feature-level=11_1|11_0|10_1|10_0|9_3. */
const char *vl_d3d11_last_error(void);
void *vl_d3d11_native_device(vl_d3d11_device *device);
void *vl_d3d11_native_context(vl_d3d11_device *device);
void *vl_d3d11_native_target(vl_d3d11_device *device);

#ifdef __cplusplus
}
#endif
#endif
