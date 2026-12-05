#include "renderer_d3d11.h"
#include "d3d11_device.h"
#include "../../app/src/external/cimgui/imgui/imgui.h"
#include "../../app/src/external/cimgui/imgui/imgui_impl_glfw.h"
#include "../../app/src/external/cimgui/imgui/imgui_impl_dx11.h"
#include <d3d11.h>
#include "shader_bytecode.h"
#include <windows.h>
#include <vector>
#include <new>
#include <cstring>
#include <cstddef>
#include <cstdio>
#include <cstdlib>

struct Pipeline {
    ID3D11VertexShader *vs = nullptr; ID3D11PixelShader *ps = nullptr;
    ID3D11InputLayout *layout = nullptr; ID3D11Buffer *instances = nullptr;
    size_t capacity = 0;
    ~Pipeline() { if(instances) instances->Release(); if(layout) layout->Release(); if(ps) ps->Release(); if(vs) vs->Release(); }
};
struct RenderData {
    ID3D11Device *device = nullptr; ID3D11DeviceContext *ctx = nullptr;
    ID3D11Buffer *quad = nullptr, *constant = nullptr, *indices = nullptr;
    ID3D11BlendState *blend = nullptr, *additive = nullptr;
    ID3D11RasterizerState *raster = nullptr; ID3D11DepthStencilState *depth = nullptr;
    ID3D11SamplerState *linear = nullptr, *nearest = nullptr;
    ID3D11Texture2D *map = nullptr; ID3D11ShaderResourceView *map_srv = nullptr;
    ID3D11ShaderResourceView *bg = nullptr, *sprites = nullptr, *font = nullptr;
    Pipeline bd, bp, food, sprite, text, mm;
    std::vector<bd_instance> bds; std::vector<bp_instance> bps; std::vector<food_instance> foods;
    std::vector<sprite_instance> backgrounds, sprite_items; std::vector<ig_text_instance> texts;
    std::vector<mm_instance> maps; std::vector<unsigned char> map_data; int map_size = 0;
    bool imgui = false;
    bool has_simple_boost = false;
    ~RenderData() {
        if(imgui) { ImGui_ImplDX11_Shutdown(); ImGui_ImplGlfw_Shutdown(); ImGui::DestroyContext(); }
        if(map_srv) map_srv->Release(); if(map) map->Release(); if(nearest) nearest->Release(); if(linear) linear->Release();
        if(depth) depth->Release(); if(raster) raster->Release(); if(additive) additive->Release(); if(blend) blend->Release();
        if(indices) indices->Release(); if(constant) constant->Release(); if(quad) quad->Release();
    }
};
static RenderData *data(renderer *r) { return static_cast<RenderData*>(r->internal); }
static bool failed(HRESULT hr, const char *what) {
    if(SUCCEEDED(hr)) return false; char s[512]; std::snprintf(s,sizeof(s),"%s (HRESULT 0x%08lx)",what,(unsigned long)hr);
    std::fprintf(stderr, "%s\n", s);
    if (!std::getenv("VLITHER_TEST_HEADLESS")) MessageBoxA(NULL,s,"Vlither Direct3D 11",MB_OK|MB_ICONERROR); return true;
}
struct ShaderBytes { const unsigned char *data; size_t size; };
#define SHADER_ENTRY(N) { #N, { vl_##N, sizeof(vl_##N) }, { vl_##N##_93, sizeof(vl_##N##_93) } }
static ShaderBytes shader_bytes(const char *name, bool level93) {
    static const struct { const char *name; ShaderBytes bytes, bytes93; } table[] = {
        SHADER_ENTRY(bd_vs), SHADER_ENTRY(bp_vs), SHADER_ENTRY(food_vs), SHADER_ENTRY(sprite_vs),
        SHADER_ENTRY(text_vs), SHADER_ENTRY(mm_vs), SHADER_ENTRY(bd_ps), SHADER_ENTRY(bp_ps),
        SHADER_ENTRY(food_ps), SHADER_ENTRY(texture_ps), SHADER_ENTRY(mm_ps)
    };
    for (const auto &s : table) if (std::strcmp(name, s.name) == 0) return level93 ? s.bytes93 : s.bytes;
    return { nullptr, 0 };
}
#undef SHADER_ENTRY
#define VERTEX {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0}
#define INST(N,F,O) {"INSTANCE",N,F,1,(UINT)(O),D3D11_INPUT_PER_INSTANCE_DATA,1}
static bool pipeline(ID3D11Device *d, Pipeline &p, const char *vs, const char *ps, const D3D11_INPUT_ELEMENT_DESC *attrs, UINT count) {
    bool level93 = d->GetFeatureLevel() == D3D_FEATURE_LEVEL_9_3;
    ShaderBytes v = shader_bytes(vs,level93), f = shader_bytes(ps,level93);
    if(!v.data || !f.data) return !failed(E_INVALIDARG,"Shader D3D11 ausente no executavel");
    HRESULT hr = d->CreateVertexShader(v.data,v.size,NULL,&p.vs);
    if(SUCCEEDED(hr)) hr = d->CreatePixelShader(f.data,f.size,NULL,&p.ps);
    if(SUCCEEDED(hr)) hr = d->CreateInputLayout(attrs,count,v.data,v.size,&p.layout);
    return !failed(hr,"Falha ao criar pipeline D3D11");
}
static bool setup(RenderData *d) {
    D3D11_INPUT_ELEMENT_DESC bd[] = { VERTEX, INST(0,DXGI_FORMAT_R32G32B32_FLOAT,offsetof(bd_instance,circ)), INST(1,DXGI_FORMAT_R32G32B32_FLOAT,offsetof(bd_instance,color)) };
    D3D11_INPUT_ELEMENT_DESC bp[] = { VERTEX, INST(0,DXGI_FORMAT_R32G32B32A32_FLOAT,offsetof(bp_instance,circ)), INST(1,DXGI_FORMAT_R32G32_FLOAT,offsetof(bp_instance,ratios)), INST(2,DXGI_FORMAT_R32G32B32A32_FLOAT,offsetof(bp_instance,color)), INST(3,DXGI_FORMAT_R32_FLOAT,offsetof(bp_instance,shadow)), INST(4,DXGI_FORMAT_R32_FLOAT,offsetof(bp_instance,eye)) };
    D3D11_INPUT_ELEMENT_DESC food[] = { VERTEX, INST(0,DXGI_FORMAT_R32G32B32_FLOAT,offsetof(food_instance,circ)), INST(1,DXGI_FORMAT_R32G32_FLOAT,offsetof(food_instance,ratios)), INST(2,DXGI_FORMAT_R32G32B32A32_FLOAT,offsetof(food_instance,color)) };
    D3D11_INPUT_ELEMENT_DESC sprite[] = { VERTEX, INST(0,DXGI_FORMAT_R32G32B32A32_FLOAT,offsetof(sprite_instance,rect)), INST(1,DXGI_FORMAT_R32G32_FLOAT,offsetof(sprite_instance,ratios)), INST(2,DXGI_FORMAT_R32G32B32A32_FLOAT,offsetof(sprite_instance,uv_rect)), INST(3,DXGI_FORMAT_R32G32B32A32_FLOAT,offsetof(sprite_instance,color)) };
    D3D11_INPUT_ELEMENT_DESC text[] = { VERTEX, INST(0,DXGI_FORMAT_R32G32B32_FLOAT,offsetof(ig_text_instance,transform)), INST(1,DXGI_FORMAT_R32G32B32A32_FLOAT,offsetof(ig_text_instance,uv_rect)), INST(2,DXGI_FORMAT_R32G32B32A32_FLOAT,offsetof(ig_text_instance,color)) };
    D3D11_INPUT_ELEMENT_DESC mm[] = { VERTEX, INST(0,DXGI_FORMAT_R32G32B32_FLOAT,offsetof(mm_instance,transform)), INST(1,DXGI_FORMAT_R32G32B32_FLOAT,offsetof(mm_instance,color)), INST(2,DXGI_FORMAT_R32_FLOAT,offsetof(mm_instance,usage)) };
    if(!pipeline(d->device,d->bd,"bd_vs","bd_ps",bd,3) || !pipeline(d->device,d->bp,"bp_vs","bp_ps",bp,6) || !pipeline(d->device,d->food,"food_vs","food_ps",food,4) || !pipeline(d->device,d->sprite,"sprite_vs","texture_ps",sprite,5) || !pipeline(d->device,d->text,"text_vs","texture_ps",text,4) || !pipeline(d->device,d->mm,"mm_vs","mm_ps",mm,4)) return false;
    const float quad[] = {0,0,0,1,1,0,1,1}; D3D11_BUFFER_DESC b = {}; b.ByteWidth = sizeof(quad); b.Usage = D3D11_USAGE_IMMUTABLE; b.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA init = {}; init.pSysMem = quad;
    HRESULT hr = d->device->CreateBuffer(&b,&init,&d->quad); if(failed(hr,"quad vertex buffer")) return false;
    const unsigned short indices[] = {0,1,2,3}; b = {}; b.ByteWidth=sizeof(indices); b.Usage=D3D11_USAGE_IMMUTABLE; b.BindFlags=D3D11_BIND_INDEX_BUFFER; init.pSysMem=indices;
    if(SUCCEEDED(hr)) hr=d->device->CreateBuffer(&b,&init,&d->indices); if(failed(hr,"quad index buffer")) return false;
    b = {}; b.ByteWidth = 64; b.Usage = D3D11_USAGE_DEFAULT; b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if(SUCCEEDED(hr)) hr = d->device->CreateBuffer(&b,NULL,&d->constant); if(failed(hr,"constant buffer")) return false;
    D3D11_BLEND_DESC blend = {}; auto &rt = blend.RenderTarget[0]; rt.BlendEnable = TRUE; rt.SrcBlend = D3D11_BLEND_SRC_ALPHA; rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOp = D3D11_BLEND_OP_ADD; rt.SrcBlendAlpha = D3D11_BLEND_ONE; rt.DestBlendAlpha = D3D11_BLEND_ZERO; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD; rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if(SUCCEEDED(hr)) hr = d->device->CreateBlendState(&blend,&d->blend); if(failed(hr,"alpha blend state")) return false; rt.DestBlend = D3D11_BLEND_ONE; if(SUCCEEDED(hr)) hr = d->device->CreateBlendState(&blend,&d->additive); if(failed(hr,"additive blend state")) return false;
    D3D11_RASTERIZER_DESC rs = {}; rs.FillMode = D3D11_FILL_SOLID; rs.CullMode = D3D11_CULL_NONE; rs.DepthClipEnable = d->device->GetFeatureLevel() == D3D_FEATURE_LEVEL_9_3; if(SUCCEEDED(hr)) hr = d->device->CreateRasterizerState(&rs,&d->raster); if(failed(hr,"rasterizer state")) return false;
    D3D11_DEPTH_STENCIL_DESC ds = {}; ds.DepthEnable = FALSE; ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; ds.DepthFunc = D3D11_COMPARISON_ALWAYS; if(SUCCEEDED(hr)) hr = d->device->CreateDepthStencilState(&ds,&d->depth); if(failed(hr,"depth stencil state")) return false;
    D3D11_SAMPLER_DESC s = {}; s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; s.ComparisonFunc = D3D11_COMPARISON_NEVER; s.MaxLOD = D3D11_FLOAT32_MAX;
    if(SUCCEEDED(hr)) hr = d->device->CreateSamplerState(&s,&d->linear); if(failed(hr,"linear sampler")) return false; s.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT; if(SUCCEEDED(hr)) hr = d->device->CreateSamplerState(&s,&d->nearest); if(failed(hr,"nearest sampler")) return false;
    D3D11_TEXTURE2D_DESC t = {}; t.Width=512; t.Height=512; t.MipLevels=1; t.ArraySize=1; t.Format=DXGI_FORMAT_R8_UNORM; t.SampleDesc.Count=1; t.Usage=D3D11_USAGE_DEFAULT; t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    std::vector<unsigned char> white(512*512,255); D3D11_SUBRESOURCE_DATA ti = {}; ti.pSysMem=white.data(); ti.SysMemPitch=512;
    if(SUCCEEDED(hr)) hr = d->device->CreateTexture2D(&t,&ti,&d->map); if(failed(hr,"minimap texture")) return false; if(SUCCEEDED(hr)) hr = d->device->CreateShaderResourceView(d->map,NULL,&d->map_srv);
    return !failed(hr,"Falha ao criar recursos D3D11");
}

renderer *renderer_create(game *, ig_context *context, ig_window *window, const ig_texture *sprite_sheet, unsigned int, unsigned int, unsigned int, ig_texture *font_sheet, ig_texture *bg_tex, unsigned int) {
    renderer *r = new (std::nothrow) renderer(); RenderData *d = new (std::nothrow) RenderData();
    if(!r || !d) { delete r; delete d; return nullptr; }
    r->context=context; r->internal=d;
    r->bd_renderer=new bd_renderer(); r->bp_renderer=new bp_renderer(); r->food_renderer=new food_renderer();
    r->bg_renderer=new sprite_renderer(); r->sprite_renderer=new sprite_renderer(); r->text_renderer=new text_renderer(); r->mm_renderer=new mm_renderer();
    d->device=(ID3D11Device*)vl_d3d11_native_device(context->d3d); d->ctx=(ID3D11DeviceContext*)vl_d3d11_native_context(context->d3d);
    d->sprites=(ID3D11ShaderResourceView*)sprite_sheet->srv; d->bg=(ID3D11ShaderResourceView*)bg_tex->srv; d->font=(ID3D11ShaderResourceView*)font_sheet->srv;
    if(!setup(d)) { renderer_destroy(r); return nullptr; }
    ImGui::CreateContext(); ImGuiIO &io=ImGui::GetIO(); io.IniFilename=nullptr; io.LogFilename=nullptr;
    ImGuiStyle &style=ImGui::GetStyle(); style.FrameRounding=15; style.PopupRounding=10; style.GrabRounding=15; ImGui::StyleColorsClassic();
    if(!ImGui_ImplGlfw_InitForOther(window->native_handle,true)) { ImGui::DestroyContext(); renderer_destroy(r); return nullptr; }
    if(!ImGui_ImplDX11_Init(d->device,d->ctx)) { ImGui_ImplGlfw_Shutdown(); ImGui::DestroyContext(); renderer_destroy(r); return nullptr; }
    d->imgui=true;
    r->fonts[RENDERER_FONT_BIG]=io.Fonts->AddFontFromFileTTF("app/res/fonts/Poppins-Regular.ttf",28);
    r->fonts[RENDERER_FONT_MED]=io.Fonts->AddFontFromFileTTF("app/res/fonts/Poppins-Regular.ttf",24);
    r->fonts[RENDERER_FONT_MED_BOLD]=io.Fonts->AddFontFromFileTTF("app/res/fonts/Poppins-Bold.ttf",24);
    r->fonts[RENDERER_FONT_SMALL]=io.Fonts->AddFontFromFileTTF("app/res/fonts/Poppins-Regular.ttf",20);
    r->fonts[RENDERER_FONT_SMALL_BOLD]=io.Fonts->AddFontFromFileTTF("app/res/fonts/Poppins-Bold.ttf",20);
    return r;
}
void renderer_start_imgui_frame(renderer *) { ImGui_ImplDX11_NewFrame(); ImGui_ImplGlfw_NewFrame(); ImGui::NewFrame(); }
void renderer_push_bg(renderer *r, const sprite_instance *v) { data(r)->backgrounds.push_back(*v); r->bg_renderer->instance_count++; }
void renderer_push_bd(renderer *r, const bd_instance *v) { data(r)->bds.push_back(*v); r->bd_renderer->instance_count++; }
void renderer_push_food(renderer *r, const food_instance *v) { data(r)->foods.push_back(*v); r->food_renderer->instance_count++; }
void renderer_push_bp(renderer *r, const bp_instance *v) { data(r)->bps.push_back(*v); if (v->shadow > 1.5f) data(r)->has_simple_boost = true; r->bp_renderer->instance_count++; }
void renderer_push_sprite(renderer *r, const sprite_instance *v) { data(r)->sprite_items.push_back(*v); r->sprite_renderer->instance_count++; }
void renderer_push_mm(renderer *r, const mm_instance *v, int size) { if(size<0 || size>512) return; data(r)->maps.push_back(*v); data(r)->map_size=size; r->mm_renderer->instance_count++; }
void renderer_set_map_data(renderer *r, const uint8_t *v) { RenderData *d=data(r); d->map_data.assign(v,v+(size_t)d->map_size*d->map_size); }
void renderer_push_text(renderer *r, const char *str, const ig_vec3 *transform, const ig_vec4 *color, ig_vec3 *out) {
    *out=*transform; while(*str) { ig_text_instance item = {}; item.transform=*out; item.uv_rect.x=((*str-32)%10)/10.0f; item.uv_rect.y=((*str-32)/10)/10.0f; item.uv_rect.z=item.uv_rect.w=0.1f; item.color=*color; data(r)->texts.push_back(item); out->x+=transform->z+transform->z/7; ++str; r->text_renderer->instance_count++; }
}
template<typename T> static void draw(RenderData *d, Pipeline &p, std::vector<T> &items, ID3D11ShaderResourceView *texture, ID3D11SamplerState *sampler, bool additive=false, bool split_boost=false) {
    if(items.empty()) return; size_t bytes=items.size()*sizeof(T);
    if(bytes>p.capacity) {
        size_t capacity=bytes+bytes/2+256; if(capacity>UINT_MAX) return;
        D3D11_BUFFER_DESC b={}; b.ByteWidth=(UINT)capacity; b.Usage=D3D11_USAGE_DYNAMIC; b.BindFlags=D3D11_BIND_VERTEX_BUFFER; b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        ID3D11Buffer *replacement=nullptr; if(failed(d->device->CreateBuffer(&b,nullptr,&replacement),"Falha ao criar buffer de instâncias")) return;
        if(p.instances) p.instances->Release(); p.instances=replacement; p.capacity=capacity;
    }
    D3D11_MAPPED_SUBRESOURCE mapped={}; if(failed(d->ctx->Map(p.instances,0,D3D11_MAP_WRITE_DISCARD,0,&mapped),"Falha ao atualizar buffer")) return;
    std::memcpy(mapped.pData,items.data(),bytes); d->ctx->Unmap(p.instances,0);
    ID3D11Buffer *buffers[]={d->quad,p.instances}; UINT strides[]={sizeof(float)*2,sizeof(T)}, offsets[]={0,0};
    d->ctx->IASetVertexBuffers(0,2,buffers,strides,offsets); d->ctx->IASetInputLayout(p.layout); d->ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    d->ctx->VSSetShader(p.vs,nullptr,0); d->ctx->PSSetShader(p.ps,nullptr,0); d->ctx->PSSetShaderResources(0,1,&texture); d->ctx->PSSetSamplers(0,1,&sampler);
    d->ctx->OMSetBlendState(additive?d->additive:d->blend,nullptr,0xffffffff);
    d->ctx->IASetIndexBuffer(d->indices, DXGI_FORMAT_R16_UINT, 0);
	if (split_boost) {
		const bp_instance *instances = reinterpret_cast<const bp_instance*>(items.data());
		for (size_t start = 0; start < items.size();) {
			bool glow = instances[start].shadow > 1.5f;
			size_t end = start + 1;
			while (end < items.size() && (instances[end].shadow > 1.5f) == glow) ++end;
			d->ctx->OMSetBlendState(glow ? d->additive : d->blend, nullptr, 0xffffffff);
			d->ctx->DrawIndexedInstanced(4, (UINT)(end - start), 0, 0, (UINT)start);
			start = end;
		}
	} else d->ctx->DrawIndexedInstanced(4,(UINT)items.size(),0,0,0);
    items.clear();
}
void renderer_flush(renderer *r) {
    RenderData *d=data(r); float w=(float)r->context->default_frame.resolution.x, h=(float)r->context->default_frame.resolution.y; if(w<=0 || h<=0) return;
    ID3D11RenderTargetView *target=(ID3D11RenderTargetView*)vl_d3d11_native_target(r->context->d3d);
    const float clear[]={0.086f,0.11f,0.13f,1.0f}; d->ctx->OMSetRenderTargets(1,&target,nullptr); d->ctx->ClearRenderTargetView(target,clear);
    D3D11_VIEWPORT vp={0,0,w,h,0,1}; d->ctx->RSSetViewports(1,&vp); d->ctx->RSSetState(d->raster); d->ctx->OMSetDepthStencilState(d->depth,0);
    // D3D viewport maps NDC +Y to the top; Vulkan's viewport in Vlither maps -Y to the top.
    float projection[16]={2/w,0,0,0, 0,-2/h,0,0, 0,0,1,0, -1,1,0,1};
    // 9_3 requires depth clipping enabled; rendering is explicitly 2D and
    // depth testing is disabled, so place all instances inside the clip range.
    if (d->device->GetFeatureLevel() == D3D_FEATURE_LEVEL_9_3) projection[10]=0;
    d->ctx->UpdateSubresource(d->constant,0,nullptr,projection,0,0); d->ctx->VSSetConstantBuffers(0,1,&d->constant);
    if(d->map_size>0 && d->map_data.size()==(size_t)d->map_size*d->map_size) { D3D11_BOX box={0,0,0,(UINT)d->map_size,(UINT)d->map_size,1}; ID3D11ShaderResourceView *null_srv=nullptr; d->ctx->PSSetShaderResources(0,1,&null_srv); d->ctx->UpdateSubresource(d->map,0,&box,d->map_data.data(),d->map_size,0); d->map_data.clear(); }
    draw(d,d->sprite,d->backgrounds,d->bg,d->linear); draw(d,d->food,d->foods,nullptr,d->nearest,true); draw(d,d->bp,d->bps,nullptr,d->nearest,false,d->has_simple_boost); d->has_simple_boost = false;
    draw(d,d->bd,d->bds,nullptr,d->nearest); draw(d,d->mm,d->maps,d->map_srv,d->nearest); draw(d,d->sprite,d->sprite_items,d->sprites,d->linear); draw(d,d->text,d->texts,d->font,d->nearest);
    r->bg_renderer->instance_count=r->food_renderer->instance_count=r->bp_renderer->instance_count=r->bd_renderer->instance_count=r->mm_renderer->instance_count=r->sprite_renderer->instance_count=r->text_renderer->instance_count=0;
    ImGui::Render(); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
void renderer_destroy(renderer *r) {
    if(!r) return; delete data(r); delete r->bd_renderer; delete r->bp_renderer; delete r->food_renderer; delete r->bg_renderer; delete r->sprite_renderer; delete r->text_renderer; delete r->mm_renderer; delete r;
}
