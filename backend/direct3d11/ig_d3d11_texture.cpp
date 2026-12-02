#include "../../ignite/src/graphics/ig_context.h"
#include "../../ignite/src/graphics/ig_texture.h"
#include "../../ignite/src/external/stb/stb_image.h"
#include "d3d11_device.h"
#include <d3d11.h>
#include <stdio.h>
#include <stdlib.h>

extern "C" ig_texture *ig_context_texture_create(ig_context *context, void *data, const ig_ivec2 *dim) {
    if (!context || !dim || dim->x <= 0 || dim->y <= 0) return NULL;
    ig_texture *t = (ig_texture *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->dim = *dim;
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = dim->x; desc.Height = dim->y; desc.MipLevels = 1; desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT; desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init = {};
    init.pSysMem = data; init.SysMemPitch = (UINT)dim->x * 4;
    ID3D11Texture2D *texture = NULL;
    ID3D11ShaderResourceView *srv = NULL;
    ID3D11Device *device = (ID3D11Device *)vl_d3d11_native_device(context->d3d);
    HRESULT hr = device->CreateTexture2D(&desc, data ? &init : NULL, &texture);
    if (SUCCEEDED(hr)) hr = device->CreateShaderResourceView(texture, NULL, &srv);
    if (FAILED(hr)) {
        fprintf(stderr, "Direct3D 11: falha ao criar textura (0x%08lx)\n", (unsigned long)hr);
        if (texture) texture->Release();
        free(t);
        return NULL;
    }
    t->texture = texture; t->srv = srv; return t;
}
extern "C" ig_texture *ig_context_texture_create_from_file(ig_context *context, const char *file) {
    ig_ivec2 dim = {}; int channels;
    unsigned char *pixels = stbi_load(file, &dim.x, &dim.y, &channels, 4);
    if (!pixels) { fprintf(stderr, "Falha ao carregar textura: %s\n", file); return NULL; }
    ig_texture *t = ig_context_texture_create(context, pixels, &dim);
    stbi_image_free(pixels); return t;
}
extern "C" ig_texture *ig_context_texture_destroy(ig_context *context, ig_texture *t) {
    (void)context;
    if (t) {
        if (t->srv) ((ID3D11ShaderResourceView *)t->srv)->Release();
        if (t->texture) ((ID3D11Texture2D *)t->texture)->Release();
        free(t);
    }
    return NULL;
}
