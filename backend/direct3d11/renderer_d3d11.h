#ifndef VLITHER_RENDERER_D3D11_H
#define VLITHER_RENDERER_D3D11_H
#include <stdint.h>
#include <math/ig_vec2.h>
#include <math/ig_vec3.h>
#include <math/ig_vec4.h>
#include <graphics/ig_context.h>
#include <graphics/ig_texture.h>

typedef struct bd_instance { ig_vec3 circ, color; } bd_instance;
typedef struct bp_instance { ig_vec4 circ; ig_vec2 ratios; ig_vec4 color; float shadow, eye; } bp_instance;
typedef struct food_instance { ig_vec3 circ; ig_vec2 ratios; ig_vec4 color; } food_instance;
typedef struct sprite_instance { ig_vec4 rect; ig_vec2 ratios; ig_vec4 uv_rect, color; } sprite_instance;
typedef struct mm_instance { ig_vec3 transform, color; float usage; } mm_instance;
typedef struct ig_text_instance { ig_vec3 transform; ig_vec4 uv_rect, color; } ig_text_instance;
typedef struct bd_renderer { unsigned int instance_count; void *internal; } bd_renderer;
typedef struct bp_renderer { unsigned int instance_count; void *internal; } bp_renderer;
typedef struct food_renderer { unsigned int instance_count; void *internal; } food_renderer;
typedef struct sprite_renderer { unsigned int instance_count; void *internal; } sprite_renderer;
typedef struct mm_renderer { unsigned int instance_count; void *internal; } mm_renderer;
typedef struct text_renderer { unsigned int instance_count; void *internal; } text_renderer;
typedef struct ImFont ImFont;
typedef enum { RENDERER_FONT_BIG, RENDERER_FONT_MED, RENDERER_FONT_MED_BOLD, RENDERER_FONT_SMALL, RENDERER_FONT_SMALL_BOLD } renderer_font;
typedef struct renderer {
    ig_context *context;
    bd_renderer *bd_renderer;
    sprite_renderer *bg_renderer;
    food_renderer *food_renderer;
    bp_renderer *bp_renderer;
    sprite_renderer *sprite_renderer;
    text_renderer *text_renderer;
    mm_renderer *mm_renderer;
    ImFont *fonts[5];
    void *internal;
} renderer;
typedef struct game game;
#ifdef __cplusplus
extern "C" {
#endif
renderer *renderer_create(game*, ig_context*, ig_window*, const ig_texture*, unsigned int, unsigned int, unsigned int, ig_texture*, ig_texture*, unsigned int);
void renderer_start_imgui_frame(renderer*);
void renderer_push_bg(renderer*, const sprite_instance*);
void renderer_push_bd(renderer*, const bd_instance*);
void renderer_push_food(renderer*, const food_instance*);
void renderer_push_bp(renderer*, const bp_instance*);
void renderer_push_sprite(renderer*, const sprite_instance*);
void renderer_set_map_data(renderer*, const uint8_t*);
void renderer_push_mm(renderer*, const mm_instance*, int);
void renderer_push_text(renderer*, const char*, const ig_vec3*, const ig_vec4*, ig_vec3*);
void renderer_flush(renderer*);
void renderer_destroy(renderer*);
#ifdef __cplusplus
}
#endif
#endif
