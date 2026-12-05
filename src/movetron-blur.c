/*
 * Movetron by DarthPoti - filtro "Movetron: desenfoque"
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Desenfoca y oscurece una fuente. Se puede usar a mano, como cualquier
 * filtro, o dejar que el filtro de movimiento de Movetron lo anada y lo
 * anime solo (modo controlado: empieza sin efecto y sube a la vez que el
 * movimiento al modo foco).
 */
#include <obs-module.h>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <math.h>
#include <string.h>
#include "movetron.h"

struct blur {
	obs_source_t *ctx;
	gs_effect_t *effect;
	gs_texrender_t *tr;
	bool effect_failed;
	int type;
	float radius;
	float angle;
	float cx, cy;
	float darken;
	bool managed;
	volatile float mix;
};

static const char *blur_name(void *u)
{
	(void)u;
	return obs_module_text("Desenfoque");
}

static void blur_update(void *data, obs_data_t *s)
{
	struct blur *b = data;
	b->type = (int)obs_data_get_int(s, "tipo");
	b->radius = (float)obs_data_get_double(s, "radio");
	b->angle = (float)obs_data_get_double(s, "angulo");
	b->cx = (float)obs_data_get_double(s, "centro_x") / 100.0f;
	b->cy = (float)obs_data_get_double(s, "centro_y") / 100.0f;
	b->darken = (float)obs_data_get_double(s, "oscurecer") / 100.0f;
	b->managed = obs_data_get_bool(s, "controlado");
}

static void *blur_create(obs_data_t *s, obs_source_t *ctx)
{
	struct blur *b = bzalloc(sizeof(*b));
	b->ctx = ctx;
	blur_update(b, s);
	b->mix = b->managed ? 0.0f : 1.0f;
	return b;
}

static void blur_destroy(void *data)
{
	struct blur *b = data;
	obs_enter_graphics();
	gs_effect_destroy(b->effect);
	gs_texrender_destroy(b->tr);
	obs_leave_graphics();
	bfree(b);
}

static void blur_defaults(obs_data_t *s)
{
	obs_data_set_default_int(s, "tipo", MOVETRON_BLUR_GAUSS);
	obs_data_set_default_double(s, "radio", 20.0);
	obs_data_set_default_double(s, "angulo", 0.0);
	obs_data_set_default_double(s, "centro_x", 50.0);
	obs_data_set_default_double(s, "centro_y", 50.0);
	obs_data_set_default_double(s, "oscurecer", 0.0);
	obs_data_set_default_bool(s, "controlado", false);
}

void movetron_add_blur_type_list(obs_properties_t *props, const char *key)
{
	obs_property_t *p = obs_properties_add_list(props, key, obs_module_text("TipoDesenfoque"),
						    OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(p, obs_module_text("Tipo.Gauss"), MOVETRON_BLUR_GAUSS);
	obs_property_list_add_int(p, obs_module_text("Tipo.Caja"), MOVETRON_BLUR_BOX);
	obs_property_list_add_int(p, obs_module_text("Tipo.Pixel"), MOVETRON_BLUR_PIXEL);
	obs_property_list_add_int(p, obs_module_text("Tipo.Movimiento"), MOVETRON_BLUR_MOTION);
	obs_property_list_add_int(p, obs_module_text("Tipo.Zoom"), MOVETRON_BLUR_ZOOM);
}

static bool type_changed(obs_properties_t *props, obs_property_t *p, obs_data_t *s)
{
	(void)p;
	int t = (int)obs_data_get_int(s, "tipo");
	obs_property_set_visible(obs_properties_get(props, "angulo"), t == MOVETRON_BLUR_MOTION);
	obs_property_set_visible(obs_properties_get(props, "centro_x"), t == MOVETRON_BLUR_ZOOM);
	obs_property_set_visible(obs_properties_get(props, "centro_y"), t == MOVETRON_BLUR_ZOOM);
	return true;
}

static obs_properties_t *blur_properties(void *data)
{
	struct blur *b = data;
	obs_properties_t *props = obs_properties_create();
	obs_properties_add_text(props, "info",
				obs_module_text(b && b->managed ? "InfoDesenfoqueControlado" : "InfoDesenfoque"),
				OBS_TEXT_INFO);
	movetron_add_blur_type_list(props, "tipo");
	obs_property_set_modified_callback(obs_properties_get(props, "tipo"), type_changed);
	obs_properties_add_float_slider(props, "radio", obs_module_text("Intensidad"), 0.0, 300.0, 0.5);
	obs_properties_add_float_slider(props, "angulo", obs_module_text("Angulo"), 0.0, 360.0, 1.0);
	obs_properties_add_float_slider(props, "centro_x", obs_module_text("CentroX"), 0.0, 100.0, 0.5);
	obs_properties_add_float_slider(props, "centro_y", obs_module_text("CentroY"), 0.0, 100.0, 0.5);
	obs_properties_add_float_slider(props, "oscurecer", obs_module_text("Oscurecer"), 0.0, 100.0, 1.0);
	return props;
}

static void set_vec2(gs_effect_t *e, const char *n, float x, float y)
{
	struct vec2 v;
	vec2_set(&v, x, y);
	gs_effect_set_vec2(gs_effect_get_param_by_name(e, n), &v);
}

static void set_float(gs_effect_t *e, const char *n, float f)
{
	gs_effect_set_float(gs_effect_get_param_by_name(e, n), f);
}

static void set_params(struct blur *b, gs_effect_t *e, uint32_t cx, uint32_t cy, float r, float dk,
		       bool vertical)
{
	set_vec2(e, "texel", 1.0f / (float)cx, 1.0f / (float)cy);
	set_vec2(e, "tex_size", (float)cx, (float)cy);
	set_float(e, "radius", r);
	set_float(e, "dim_amount", dk);
	set_vec2(e, "center", b->cx, b->cy);
	if (vertical) {
		set_vec2(e, "dir", 0.0f, 1.0f);
	} else if (b->type == MOVETRON_BLUR_MOTION) {
		float a = b->angle * 3.14159265f / 180.0f;
		set_vec2(e, "dir", cosf(a), sinf(a));
	} else {
		set_vec2(e, "dir", 1.0f, 0.0f);
	}
}

static void blur_render(void *data, gs_effect_t *unused)
{
	struct blur *b = data;
	(void)unused;
	float mix = b->managed ? b->mix : 1.0f;
	if (mix < 0.0f)
		mix = 0.0f;
	float r = b->radius * mix;
	float dk = b->darken * mix;
	obs_source_t *target = obs_filter_get_target(b->ctx);
	uint32_t cx = target ? obs_source_get_base_width(target) : 0;
	uint32_t cy = target ? obs_source_get_base_height(target) : 0;

	if (!b->effect && !b->effect_failed) {
		char *f = obs_module_file("effects/movetron-blur.effect");
		b->effect = f ? gs_effect_create_from_file(f, NULL) : NULL;
		b->effect_failed = !b->effect;
		if (b->effect_failed)
			blog(LOG_WARNING, "[Movetron] no se pudo cargar el efecto de desenfoque");
		bfree(f);
	}
	if (!b->effect || !cx || !cy || (r < 0.5f && dk < 0.002f)) {
		obs_source_skip_video_filter(b->ctx);
		return;
	}

	gs_effect_t *e = b->effect;
	const char *tech = "Darken";
	bool two_pass = false;
	if (r >= 0.5f) {
		switch (b->type) {
		case MOVETRON_BLUR_BOX:
			tech = "BoxFinal";
			two_pass = true;
			break;
		case MOVETRON_BLUR_PIXEL:
			tech = "Pixel";
			break;
		case MOVETRON_BLUR_MOTION:
			tech = "Motion";
			break;
		case MOVETRON_BLUR_ZOOM:
			tech = "Zoom";
			break;
		default:
			tech = "GaussFinal";
			two_pass = true;
		}
	}

	if (!obs_source_process_filter_begin(b->ctx, GS_RGBA, OBS_NO_DIRECT_RENDERING))
		return;

	set_params(b, e, cx, cy, r, dk, false);

	if (!two_pass) {
		gs_blend_state_push();
		gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
		obs_source_process_filter_tech_end(b->ctx, e, cx, cy, tech);
		gs_blend_state_pop();
		return;
	}

	/* pasada horizontal a una textura intermedia, vertical a la salida */
	if (!b->tr)
		b->tr = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	gs_texrender_reset(b->tr);
	bool ok = gs_texrender_begin(b->tr, cx, cy);
	if (ok) {
		struct vec4 zero;
		vec4_zero(&zero);
		gs_clear(GS_CLEAR_COLOR, &zero, 0.0f, 0);
		gs_ortho(0.0f, (float)cx, 0.0f, (float)cy, -100.0f, 100.0f);
	}
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
	obs_source_process_filter_tech_end(b->ctx, e, cx, cy,
					   b->type == MOVETRON_BLUR_BOX ? "BoxPass" : "GaussPass");
	gs_blend_state_pop();
	if (!ok)
		return;
	gs_texrender_end(b->tr);

	gs_texture_t *tex = gs_texrender_get_texture(b->tr);
	/* OBS borra los valores del efecto al terminar cada tecnica */
	set_params(b, e, cx, cy, r, dk, true);
	gs_effect_set_texture(gs_effect_get_param_by_name(e, "image"), tex);
	gs_blend_state_push();
	gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
	while (gs_effect_loop(e, tech))
		gs_draw_sprite(tex, 0, cx, cy);
	gs_blend_state_pop();
}

static bool is_ours(obs_source_t *f)
{
	const char *id = f ? obs_source_get_unversioned_id(f) : NULL;
	return id && strcmp(id, MOVETRON_BLUR_ID) == 0;
}

void movetron_blur_set_mix(obs_source_t *filter, float mix)
{
	if (!is_ours(filter))
		return;
	struct blur *b = obs_obj_get_data(filter);
	if (b)
		b->mix = mix;
}

float movetron_blur_get_mix(obs_source_t *filter)
{
	if (!is_ours(filter))
		return 0.0f;
	struct blur *b = obs_obj_get_data(filter);
	return b ? b->mix : 0.0f;
}

struct obs_source_info movetron_blur_info = {
	.id = MOVETRON_BLUR_ID,
	.type = OBS_SOURCE_TYPE_FILTER,
	.output_flags = OBS_SOURCE_VIDEO,
	.get_name = blur_name,
	.create = blur_create,
	.destroy = blur_destroy,
	.update = blur_update,
	.get_defaults = blur_defaults,
	.get_properties = blur_properties,
	.video_render = blur_render,
};
