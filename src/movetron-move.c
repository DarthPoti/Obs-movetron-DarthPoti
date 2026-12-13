/*
 * Movetron by DarthPoti - filtro "Movetron" (movimiento animado)
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Se pone directamente en la fuente o en el grupo que se quiere mover.
 * Guarda dos posiciones: NORMAL y FOCO. El ojo del filtro decide en cual esta:
 *   encendido = FOCO, apagado = NORMAL.
 * Al cambiar, el elemento viaja con una curva suave hasta la otra posicion
 * (posicion, tamano y giro) y, si se quiere, el resto de la escena se
 * desenfoca u oscurece a la vez. Asi funciona con el boton del filtro, con
 * atajos de teclado, con Stream Deck (accion de filtro o atajo) y con
 * obs-websocket (SetSourceFilterEnabled), sin nada mas.
 */
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/darray.h>
#include <util/dstr.h>
#include <util/threading.h>
#include <util/platform.h>
#include <graphics/vec2.h>
#include <graphics/vec3.h>
#include <graphics/matrix4.h>
#include <math.h>
#include <string.h>
#include "movetron.h"
#include "easing.h"

enum blur_mode { BLUR_NINGUNO = 0, BLUR_TODO_DETRAS = 1, BLUR_ELEGIDAS = 2 };

enum preset {
	PRESET_SUP_IZQ = 0,
	PRESET_SUP_DER,
	PRESET_INF_IZQ,
	PRESET_INF_DER,
	PRESET_CENTRO,
	PRESET_CENTRO_GRANDE,
	PRESET_ESQUINA_PEQUENA,
	PRESET_FOCO_DESENFOQUE,
	PRESET_FOCO_PIXEL,
};

struct pose {
	struct vec2 pos, scale, bounds;
	float rot;
	int bounds_type;
};

/* Un sitio donde aparece la fuente: el elemento, desde donde sale y, para
 * desenfocar "todo lo de detras", la escena principal y el elemento de esa
 * escena que lo contiene (el propio elemento o su grupo). */
struct target {
	obs_sceneitem_t *it;
	struct pose from;
	obs_scene_t *top_scene;
	obs_sceneitem_t *top_item;
	struct pose to;
};

struct mv {
	obs_source_t *ctx;
	pthread_mutex_t mtx;

	/* ajustes */
	bool n_set, f_set;
	struct pose normal, foco;
	int dur_ms, curve;
	bool scale_too; /* animar tambien el tamano (si no, solo la posicion) */
	int blur_mode;
	obs_data_t *blur_cfg; /* ajustes que se copian a los filtros de desenfoque */
	obs_data_t *chosen;   /* ajustes del filtro (casillas blur_src:<nombre>) */

	/* estado */
	bool inited, state_foco, animating;
	uint64_t start_ns;
	struct pose to;
	bool move_this_anim;
	DARRAY(struct target) targets; /* elementos que se mueven en esta animacion */
	float blur_from, blur_to, blur_cur;
	DARRAY(obs_weak_source_t *) blurred;

	/* atajos */
	obs_weak_source_t *hk_parent;
	obs_hotkey_id hk_toggle, hk_on, hk_off;
};

/* ---------- utilidades de escena ---------- */

struct find_ctx {
	obs_source_t *src;
	obs_scene_t *top_scene;
	obs_sceneitem_t *top_item;
	DARRAY(struct target) out;
};

static bool find_cb(obs_scene_t *scene, obs_sceneitem_t *it, void *param)
{
	struct find_ctx *f = param;
	(void)scene;
	obs_sceneitem_t *prev_top = f->top_item;
	if (!f->top_item)
		f->top_item = it;
	if (obs_sceneitem_get_source(it) == f->src) {
		struct target t = {0};
		t.it = it;
		obs_sceneitem_addref(it);
		t.top_scene = f->top_scene;
		t.top_item = f->top_item;
		da_push_back(f->out, &t);
	} else if (obs_sceneitem_is_group(it)) {
		obs_sceneitem_group_enum_items(it, find_cb, f);
	}
	f->top_item = prev_top;
	return true;
}

static bool scenes_cb(void *param, obs_source_t *scene_src)
{
	struct find_ctx *f = param;
	if (obs_source_is_group(scene_src))
		return true; /* los grupos se recorren dentro de su escena */
	obs_scene_t *sc = obs_scene_from_source(scene_src);
	if (!sc)
		return true;
	f->top_scene = sc;
	f->top_item = NULL;
	obs_scene_enum_items(sc, find_cb, f);
	return true;
}

static void targets_clear(struct mv *m)
{
	for (size_t i = 0; i < m->targets.num; i++)
		obs_sceneitem_release(m->targets.array[i].it);
	da_resize(m->targets, 0);
}

/* Todos los sitios (escenas y grupos) donde esta la fuente del filtro. */
static void find_targets(struct mv *m)
{
	targets_clear(m);
	obs_source_t *src = obs_filter_get_parent(m->ctx);
	if (!src)
		return;
	struct find_ctx f = {.src = src};
	da_init(f.out);
	obs_enum_scenes(scenes_cb, &f);
	da_push_back_da(m->targets, f.out);
	da_free(f.out);
}

/* El elemento que se ve ahora (escena de vista previa en modo estudio,
 * si no la del directo); si no esta ahi, el primero que se encuentre.
 * Devuelve una referencia que hay que soltar. */
static obs_sceneitem_t *current_item(struct mv *m, bool *nested)
{
	obs_source_t *src = obs_filter_get_parent(m->ctx);
	if (!src)
		return NULL;
	struct find_ctx f = {.src = src};
	da_init(f.out);
	obs_source_t *cur = obs_frontend_preview_program_mode_active() ? obs_frontend_get_current_preview_scene()
									: obs_frontend_get_current_scene();
	if (cur) {
		scenes_cb(&f, cur);
		obs_source_release(cur);
	}
	if (!f.out.num)
		obs_enum_scenes(scenes_cb, &f);
	obs_sceneitem_t *res = NULL;
	for (size_t i = 0; i < f.out.num; i++) {
		if (!res) {
			res = f.out.array[i].it;
			if (nested)
				*nested = f.out.array[i].top_item != res;
		} else {
			obs_sceneitem_release(f.out.array[i].it);
		}
	}
	da_free(f.out);
	return res;
}

static void read_pose(obs_sceneitem_t *it, struct pose *p)
{
	obs_sceneitem_get_pos(it, &p->pos);
	obs_sceneitem_get_scale(it, &p->scale);
	obs_sceneitem_get_bounds(it, &p->bounds);
	p->rot = obs_sceneitem_get_rot(it);
	p->bounds_type = (int)obs_sceneitem_get_bounds_type(it);
}

static void apply_pose(obs_sceneitem_t *it, const struct pose *p)
{
	obs_sceneitem_defer_update_begin(it);
	obs_sceneitem_set_pos(it, &p->pos);
	obs_sceneitem_set_scale(it, &p->scale);
	obs_sceneitem_set_rot(it, p->rot);
	if (p->bounds_type != OBS_BOUNDS_NONE)
		obs_sceneitem_set_bounds(it, &p->bounds);
	obs_sceneitem_defer_update_end(it);
}

static void lerp_pose(struct pose *o, const struct pose *a, const struct pose *b, float t)
{
	o->pos.x = movetron_lerp(a->pos.x, b->pos.x, t);
	o->pos.y = movetron_lerp(a->pos.y, b->pos.y, t);
	o->scale.x = movetron_lerp(a->scale.x, b->scale.x, t);
	o->scale.y = movetron_lerp(a->scale.y, b->scale.y, t);
	o->bounds.x = movetron_lerp(a->bounds.x, b->bounds.x, t);
	o->bounds.y = movetron_lerp(a->bounds.y, b->bounds.y, t);
	o->rot = movetron_lerp(a->rot, b->rot, t);
	o->bounds_type = b->bounds_type;
}

/* tamano visible del elemento en el espacio de su escena */
static void visual_size(obs_sceneitem_t *it, const struct pose *p, float *w, float *h)
{
	if (p->bounds_type != OBS_BOUNDS_NONE) {
		*w = p->bounds.x;
		*h = p->bounds.y;
		return;
	}
	obs_source_t *src = obs_sceneitem_get_source(it);
	struct obs_sceneitem_crop c;
	obs_sceneitem_get_crop(it, &c);
	float sw = (float)obs_source_get_width(src) - (float)(c.left + c.right);
	float sh = (float)obs_source_get_height(src) - (float)(c.top + c.bottom);
	*w = (sw > 0 ? sw : 0) * fabsf(p->scale.x);
	*h = (sh > 0 ? sh : 0) * fabsf(p->scale.y);
}

/* Zona que se ve de verdad dentro de una fuente, en sus pixeles (sin recorte
 * ni escala). Un plugin puede apuntarla en los ajustes privados de su fuente
 * (codepoti_util_x/y/w/h): Marcotron lo hace, porque su pagina mide 1920x1080
 * pero el marco solo ocupa el centro. Sin esa marca, la fuente entera. */
static bool util_de_fuente(obs_source_t *src, float *x, float *y, float *w, float *h)
{
	obs_data_t *pv = src ? obs_source_get_private_settings(src) : NULL;
	bool ok = false;
	if (pv) {
		long long uw = obs_data_get_int(pv, "codepoti_util_w"), uh = obs_data_get_int(pv, "codepoti_util_h");
		if (uw > 0 && uh > 0) {
			*x = (float)obs_data_get_int(pv, "codepoti_util_x");
			*y = (float)obs_data_get_int(pv, "codepoti_util_y");
			*w = (float)uw;
			*h = (float)uh;
			ok = true;
		}
		obs_data_release(pv);
	}
	return ok;
}

struct zona {
	float x0, y0, x1, y1;
	bool marcada, alguna;
};

static void zona_sumar(struct zona *z, float x, float y)
{
	if (!z->alguna) {
		z->x0 = z->x1 = x;
		z->y0 = z->y1 = y;
		z->alguna = true;
		return;
	}
	z->x0 = fminf(z->x0, x);
	z->y0 = fminf(z->y0, y);
	z->x1 = fmaxf(z->x1, x);
	z->y1 = fmaxf(z->y1, y);
}

/* rectangulo visible de un elemento en las coordenadas de su contenido ya
 * recortado (0,0 = esquina del recorte) y sin escalar */
static bool zona_elemento(obs_sceneitem_t *it, float *x, float *y, float *w, float *h)
{
	obs_source_t *src = obs_sceneitem_get_source(it);
	struct obs_sceneitem_crop c;
	obs_sceneitem_get_crop(it, &c);
	float sw = (float)obs_source_get_width(src) - (float)(c.left + c.right);
	float sh = (float)obs_source_get_height(src) - (float)(c.top + c.bottom);
	if (sw < 1.0f || sh < 1.0f)
		return false;
	float ux, uy, uw, uh;
	if (!util_de_fuente(src, &ux, &uy, &uw, &uh))
		return false;
	float x0 = fmaxf(ux - (float)c.left, 0.0f), y0 = fmaxf(uy - (float)c.top, 0.0f);
	float x1 = fminf(ux + uw - (float)c.left, sw), y1 = fminf(uy + uh - (float)c.top, sh);
	if (x1 - x0 < 1.0f || y1 - y0 < 1.0f)
		return false;
	*x = x0;
	*y = y0;
	*w = x1 - x0;
	*h = y1 - y0;
	return true;
}

static bool zona_hijo(obs_scene_t *scene, obs_sceneitem_t *it, void *p)
{
	(void)scene;
	struct zona *z = p;
	if (!obs_sceneitem_visible(it))
		return true;
	struct matrix4 m;
	obs_sceneitem_get_box_transform(it, &m);
	float x = 0.0f, y = 0.0f, w = 1.0f, h = 1.0f;
	float vx, vy, vw, vh;
	if (obs_sceneitem_get_bounds_type(it) == OBS_BOUNDS_NONE && zona_elemento(it, &vx, &vy, &vw, &vh)) {
		obs_source_t *src = obs_sceneitem_get_source(it);
		struct obs_sceneitem_crop c;
		obs_sceneitem_get_crop(it, &c);
		float sw = (float)obs_source_get_width(src) - (float)(c.left + c.right);
		float sh = (float)obs_source_get_height(src) - (float)(c.top + c.bottom);
		x = vx / sw;
		y = vy / sh;
		w = vw / sw;
		h = vh / sh;
		z->marcada = true;
	}
	const float px[4] = {x, x + w, x, x + w}, py[4] = {y, y, y + h, y + h};
	for (int i = 0; i < 4; i++) {
		struct vec3 v;
		vec3_set(&v, px[i], py[i], 0.0f);
		vec3_transform(&v, &v, &m);
		zona_sumar(z, v.x, v.y);
	}
	return true;
}

/* Zona visible de un elemento en el espacio de su escena, relativa a la
 * esquina de su caja y ya escalada: (bx, by) desplazamiento y (bw, bh) tamano.
 * Si nada esta marcado, es la caja entera (como siempre). */
static void visible_box(obs_sceneitem_t *it, const struct pose *p, float *bx, float *by, float *bw, float *bh)
{
	float w, h;
	visual_size(it, p, &w, &h);
	*bx = *by = 0.0f;
	*bw = w;
	*bh = h;
	if (p->bounds_type != OBS_BOUNDS_NONE)
		return;
	float sx = fabsf(p->scale.x), sy = fabsf(p->scale.y);
	float vx, vy, vw, vh;
	if (obs_sceneitem_is_group(it)) {
		struct zona z = {0};
		obs_scene_t *g = obs_sceneitem_group_get_scene(it);
		if (g)
			obs_scene_enum_items(g, zona_hijo, &z);
		if (!z.marcada || !z.alguna)
			return;
		/* el grupo empieza en (0,0) de su escena interna; su recorte se descuenta */
		struct obs_sceneitem_crop c;
		obs_sceneitem_get_crop(it, &c);
		vx = fmaxf(z.x0 - (float)c.left, 0.0f);
		vy = fmaxf(z.y0 - (float)c.top, 0.0f);
		vw = fminf(z.x1 - (float)c.left, w / (sx > 0 ? sx : 1.0f)) - vx;
		vh = fminf(z.y1 - (float)c.top, h / (sy > 0 ? sy : 1.0f)) - vy;
		if (vw < 1.0f || vh < 1.0f)
			return;
	} else if (!zona_elemento(it, &vx, &vy, &vw, &vh)) {
		return;
	}
	*bx = vx * sx;
	*by = vy * sy;
	*bw = vw * sx;
	*bh = vh * sy;
}

static void pose_to_data(obs_data_t *s, const char *pre, const struct pose *p)
{
	struct dstr k = {0};
#define PUT(n, v)                          \
	dstr_printf(&k, "%s_%s", pre, n);  \
	obs_data_set_double(s, k.array, v)
	PUT("px", p->pos.x);
	PUT("py", p->pos.y);
	PUT("sx", p->scale.x);
	PUT("sy", p->scale.y);
	PUT("bx", p->bounds.x);
	PUT("by", p->bounds.y);
	PUT("rot", p->rot);
	PUT("bt", p->bounds_type);
#undef PUT
	dstr_printf(&k, "%s_set", pre);
	obs_data_set_bool(s, k.array, true);
	dstr_free(&k);
}

static bool pose_from_data(obs_data_t *s, const char *pre, struct pose *p)
{
	struct dstr k = {0};
#define GET(n) (dstr_printf(&k, "%s_%s", pre, n), (float)obs_data_get_double(s, k.array))
	p->pos.x = GET("px");
	p->pos.y = GET("py");
	p->scale.x = GET("sx");
	p->scale.y = GET("sy");
	p->bounds.x = GET("bx");
	p->bounds.y = GET("by");
	p->rot = GET("rot");
	p->bounds_type = (int)GET("bt");
#undef GET
	dstr_printf(&k, "%s_set", pre);
	bool set = obs_data_get_bool(s, k.array);
	dstr_free(&k);
	return set;
}

/* ---------- desenfoque del resto de la escena ---------- */

struct collect {
	obs_sceneitem_t *stop;   /* elemento movido (o su grupo): se para al llegar */
	obs_data_t *chosen;      /* ajustes con "blur_src:<nombre>"; NULL = todo lo de detras */
	obs_source_t *skip;      /* la propia fuente que se mueve */
	bool done;
	DARRAY(obs_source_t *) out;
};

static bool collect_cb(obs_scene_t *scene, obs_sceneitem_t *it, void *param)
{
	struct collect *c = param;
	(void)scene;
	if (c->done)
		return false;
	if (!c->chosen && it == c->stop) {
		c->done = true;
		return false;
	}
	obs_source_t *src = obs_sceneitem_get_source(it);
	if (src == c->skip)
		return true;
	if (c->chosen) {
		const char *name = obs_source_get_name(src);
		if (name) {
			struct dstr k = {0};
			dstr_printf(&k, "blur_src:%s", name);
			if (obs_data_get_bool(c->chosen, k.array))
				da_push_back(c->out, &src);
			dstr_free(&k);
		}
		if (obs_sceneitem_is_group(it))
			obs_sceneitem_group_enum_items(it, collect_cb, c);
	} else {
		da_push_back(c->out, &src);
	}
	return true;
}

static void blurred_clear(struct mv *m, bool reset_mix)
{
	for (size_t i = 0; i < m->blurred.num; i++) {
		if (reset_mix) {
			obs_source_t *f = obs_weak_source_get_source(m->blurred.array[i]);
			movetron_blur_set_mix(f, 0.0f);
			obs_source_release(f);
		}
		obs_weak_source_release(m->blurred.array[i]);
	}
	da_resize(m->blurred, 0);
}

static void blurred_set_mix(struct mv *m, float mix)
{
	for (size_t i = 0; i < m->blurred.num; i++) {
		obs_source_t *f = obs_weak_source_get_source(m->blurred.array[i]);
		movetron_blur_set_mix(f, mix);
		obs_source_release(f);
	}
}

static void blurred_push_settings(struct mv *m)
{
	for (size_t i = 0; i < m->blurred.num; i++) {
		obs_source_t *f = obs_weak_source_get_source(m->blurred.array[i]);
		if (f)
			obs_source_update(f, m->blur_cfg);
		obs_source_release(f);
	}
}

static void add_blur_to(struct mv *m, obs_source_t *src)
{
	obs_source_t *f = obs_source_get_filter_by_name(src, MOVETRON_BLUR_AUTO_NAME);
	if (!f) {
		f = obs_source_create(MOVETRON_BLUR_ID, MOVETRON_BLUR_AUTO_NAME, m->blur_cfg, NULL);
		if (!f)
			return;
		obs_source_filter_add(src, f);
	} else {
		obs_source_update(f, m->blur_cfg);
	}
	obs_weak_source_t *w = obs_source_get_weak_source(f);
	bool dup = false;
	for (size_t j = 0; j < m->blurred.num; j++)
		dup = dup || m->blurred.array[j] == w;
	if (dup)
		obs_weak_source_release(w);
	else
		da_push_back(m->blurred, &w);
	obs_source_release(f);
}

/* Busca las fuentes a desenfocar en cada escena donde esta la fuente y se
 * asegura de que cada una tenga nuestro filtro de desenfoque controlado. */
static void refresh_blur_targets(struct mv *m)
{
	blurred_clear(m, true);
	if (m->blur_mode == BLUR_NINGUNO)
		return;
	obs_source_t *self = obs_filter_get_parent(m->ctx);
	if (!self)
		return;
	if (!m->targets.num)
		find_targets(m);

	struct collect c = {0};
	c.skip = self;
	da_init(c.out);
	for (size_t i = 0; i < m->targets.num; i++) {
		struct target *t = &m->targets.array[i];
		if (!t->top_scene)
			continue;
		c.done = false;
		c.stop = t->top_item;
		c.chosen = m->blur_mode == BLUR_ELEGIDAS ? m->chosen : NULL;
		obs_scene_enum_items(t->top_scene, collect_cb, &c);
	}
	for (size_t i = 0; i < c.out.num; i++)
		add_blur_to(m, c.out.array[i]);
	da_free(c.out);
}

/* ---------- animacion ---------- */

static void start_anim(struct mv *m, bool to_foco)
{
	m->state_foco = to_foco;
	find_targets(m);
	m->move_this_anim = to_foco ? m->f_set : m->n_set;
	if (m->move_this_anim) {
		m->to = to_foco ? m->foco : m->normal;
		for (size_t i = 0; i < m->targets.num; i++) {
			struct target *t = &m->targets.array[i];
			read_pose(t->it, &t->from);
			if (!m->scale_too) {
				/* solo posicion: el destino conserva el tamano actual */
				struct pose keep = t->from;
				keep.pos = m->to.pos;
				keep.rot = m->to.rot;
				t->to = keep;
				continue;
			}
			t->to = m->to;
			if (m->to.bounds_type != OBS_BOUNDS_NONE && t->from.bounds_type == OBS_BOUNDS_NONE) {
				float w, h;
				visual_size(t->it, &t->from, &w, &h);
				vec2_set(&t->from.bounds, w, h);
			}
			obs_sceneitem_set_bounds_type(t->it, (enum obs_bounds_type)m->to.bounds_type);
		}
	}
	if (to_foco)
		refresh_blur_targets(m);
	m->blur_from = m->blur_cur;
	m->blur_to = to_foco ? 1.0f : 0.0f;
	m->start_ns = os_gettime_ns();
	m->animating = true;
	blog(LOG_INFO, "[Movetron] '%s' (%zu sitios): %s", obs_source_get_name(obs_filter_get_parent(m->ctx)),
	     m->targets.num, to_foco ? "al modo foco" : "a la posicion normal");
}

static void hk_toggle_cb(void *data, obs_hotkey_id id, obs_hotkey_t *k, bool pressed)
{
	struct mv *m = data;
	(void)id;
	(void)k;
	if (pressed)
		obs_source_set_enabled(m->ctx, !obs_source_enabled(m->ctx));
}

static void hk_on_cb(void *data, obs_hotkey_id id, obs_hotkey_t *k, bool pressed)
{
	struct mv *m = data;
	(void)id;
	(void)k;
	if (pressed)
		obs_source_set_enabled(m->ctx, true);
}

static void hk_off_cb(void *data, obs_hotkey_id id, obs_hotkey_t *k, bool pressed)
{
	struct mv *m = data;
	(void)id;
	(void)k;
	if (pressed)
		obs_source_set_enabled(m->ctx, false);
}

static void unregister_hotkeys(struct mv *m)
{
	if (m->hk_toggle != OBS_INVALID_HOTKEY_ID)
		obs_hotkey_unregister(m->hk_toggle);
	if (m->hk_on != OBS_INVALID_HOTKEY_ID)
		obs_hotkey_unregister(m->hk_on);
	if (m->hk_off != OBS_INVALID_HOTKEY_ID)
		obs_hotkey_unregister(m->hk_off);
	m->hk_toggle = m->hk_on = m->hk_off = OBS_INVALID_HOTKEY_ID;
	obs_weak_source_release(m->hk_parent);
	m->hk_parent = NULL;
}

/* Los atajos se registran en la fuente para que salgan en
 * Ajustes > Atajos de teclado, junto a su nombre. */
static void register_hotkeys(struct mv *m, obs_source_t *parent)
{
	const char *fname = obs_source_get_name(m->ctx);
	struct dstr n = {0}, d = {0};
	dstr_printf(&n, "movetron_alternar.%s", fname);
	dstr_printf(&d, obs_module_text("Atajo.Alternar"), fname);
	m->hk_toggle = obs_hotkey_register_source(parent, n.array, d.array, hk_toggle_cb, m);
	dstr_printf(&n, "movetron_foco.%s", fname);
	dstr_printf(&d, obs_module_text("Atajo.Foco"), fname);
	m->hk_on = obs_hotkey_register_source(parent, n.array, d.array, hk_on_cb, m);
	dstr_printf(&n, "movetron_normal.%s", fname);
	dstr_printf(&d, obs_module_text("Atajo.Normal"), fname);
	m->hk_off = obs_hotkey_register_source(parent, n.array, d.array, hk_off_cb, m);
	dstr_free(&n);
	dstr_free(&d);
	m->hk_parent = obs_source_get_weak_source(parent);
}

static void mv_tick(void *data, float seconds)
{
	struct mv *m = data;
	(void)seconds;
	obs_source_t *parent = obs_filter_get_parent(m->ctx);
	if (!parent)
		return;
	pthread_mutex_lock(&m->mtx);

	if (!m->hk_parent)
		register_hotkeys(m, parent);

	bool en = obs_source_enabled(m->ctx);
	if (!m->inited) {
		m->inited = true;
		m->state_foco = en;
		if (en && !m->f_set) {
			/* filtro recien anadido: empieza en NORMAL */
			m->state_foco = false;
			pthread_mutex_unlock(&m->mtx);
			obs_source_set_enabled(m->ctx, false);
			return;
		}
		if (en && m->blur_mode != BLUR_NINGUNO) {
			/* OBS se cerro en modo foco: recuperar el desenfoque */
			find_targets(m);
			refresh_blur_targets(m);
			targets_clear(m);
			m->blur_cur = 1.0f;
			blurred_set_mix(m, 1.0f);
		}
	} else if (en != m->state_foco) {
		start_anim(m, en);
	}

	if (m->animating) {
		/* con reloj real: si OBS va con retraso, el movimiento acaba a tiempo igual */
		float dur = m->dur_ms > 0 ? (float)m->dur_ms / 1000.0f : 0.0001f;
		float el = (float)((double)(os_gettime_ns() - m->start_ns) / 1e9);
		float lin = el / dur >= 1.0f ? 1.0f : el / dur;
		float p = movetron_ease(m->curve, lin);
		if (m->move_this_anim) {
			for (size_t i = 0; i < m->targets.num; i++) {
				struct pose cur;
				lerp_pose(&cur, &m->targets.array[i].from, &m->targets.array[i].to, p);
				apply_pose(m->targets.array[i].it, &cur);
			}
		}
		/* el desenfoque no rebota: sigue la curva suave, sin pasarse */
		float bp = movetron_ease(MOVETRON_EASE_SUAVE, lin);
		m->blur_cur = movetron_lerp(m->blur_from, m->blur_to, bp);
		blurred_set_mix(m, m->blur_cur);
		if (lin >= 1.0f) {
			m->animating = false;
			targets_clear(m);
			if (!m->state_foco)
				blurred_set_mix(m, 0.0f);
		}
	}
	pthread_mutex_unlock(&m->mtx);
}

/* ---------- ciclo de vida ---------- */

static const char *mv_name(void *u)
{
	(void)u;
	return obs_module_text("Movetron");
}

static void mv_update(void *data, obs_data_t *s)
{
	struct mv *m = data;
	pthread_mutex_lock(&m->mtx);
	m->n_set = pose_from_data(s, "n", &m->normal);
	m->f_set = pose_from_data(s, "f", &m->foco);
	m->dur_ms = (int)obs_data_get_int(s, "duracion");
	m->curve = (int)obs_data_get_int(s, "curva");
	m->scale_too = obs_data_get_bool(s, "animar_escala");
	m->blur_mode = (int)obs_data_get_int(s, "desenfoque_modo");

	obs_data_set_int(m->blur_cfg, "tipo", obs_data_get_int(s, "desenfoque_tipo"));
	obs_data_set_double(m->blur_cfg, "radio", obs_data_get_double(s, "desenfoque_radio"));
	obs_data_set_double(m->blur_cfg, "angulo", obs_data_get_double(s, "desenfoque_angulo"));
	obs_data_set_double(m->blur_cfg, "centro_x", 50.0);
	obs_data_set_double(m->blur_cfg, "centro_y", 50.0);
	obs_data_set_double(m->blur_cfg, "oscurecer", obs_data_get_double(s, "oscurecer"));
	obs_data_set_bool(m->blur_cfg, "controlado", true);

	/* las casillas de fuentes elegidas son claves "blur_src:<nombre>" */
	obs_data_addref(s);
	obs_data_release(m->chosen);
	m->chosen = s;

	/* cambios en directo mientras se esta en foco */
	if (m->inited && m->state_foco && !m->animating) {
		if (m->blur_mode == BLUR_NINGUNO) {
			blurred_clear(m, true);
		} else {
			find_targets(m);
			refresh_blur_targets(m);
			targets_clear(m);
			blurred_set_mix(m, m->blur_cur);
		}
	} else {
		blurred_push_settings(m);
	}
	pthread_mutex_unlock(&m->mtx);
}

static void *mv_create(obs_data_t *s, obs_source_t *ctx)
{
	struct mv *m = bzalloc(sizeof(*m));
	m->ctx = ctx;
	pthread_mutex_init(&m->mtx, NULL);
	m->blur_cfg = obs_data_create();
	m->hk_toggle = m->hk_on = m->hk_off = OBS_INVALID_HOTKEY_ID;
	da_init(m->blurred);
	da_init(m->targets);
	mv_update(m, s);
	obs_add_tick_callback(mv_tick, m);
	return m;
}

static void mv_destroy(void *data)
{
	struct mv *m = data;
	obs_remove_tick_callback(mv_tick, m);
	pthread_mutex_lock(&m->mtx);
	unregister_hotkeys(m);
	targets_clear(m);
	da_free(m->targets);
	blurred_clear(m, false);
	da_free(m->blurred);
	obs_data_release(m->blur_cfg);
	obs_data_release(m->chosen);
	pthread_mutex_unlock(&m->mtx);
	pthread_mutex_destroy(&m->mtx);
	bfree(m);
}

static void mv_filter_remove(void *data, obs_source_t *parent)
{
	struct mv *m = data;
	(void)parent;
	pthread_mutex_lock(&m->mtx);
	unregister_hotkeys(m);
	targets_clear(m);
	m->animating = false;
	/* quitar el desenfoque que hubiera puesto */
	blurred_clear(m, true);
	m->blur_cur = 0.0f;
	pthread_mutex_unlock(&m->mtx);
}

static void mv_defaults(obs_data_t *s)
{
	obs_data_set_default_int(s, "duracion", 800);
	obs_data_set_default_int(s, "curva", MOVETRON_EASE_SUAVE);
	obs_data_set_default_int(s, "foco_tam", 70);
	obs_data_set_default_bool(s, "preset_escalar", true);
	obs_data_set_default_int(s, "desenfoque_modo", BLUR_NINGUNO);
	obs_data_set_default_int(s, "preset", PRESET_SUP_DER);
	obs_data_set_default_bool(s, "animar_escala", true);
	obs_data_set_default_int(s, "desenfoque_tipo", MOVETRON_BLUR_GAUSS);
	obs_data_set_default_double(s, "desenfoque_radio", 25.0);
	obs_data_set_default_double(s, "desenfoque_angulo", 0.0);
	obs_data_set_default_double(s, "oscurecer", 30.0);
}

static void mv_render(void *data, gs_effect_t *e)
{
	struct mv *m = data;
	(void)e;
	obs_source_skip_video_filter(m->ctx);
}

/* ---------- propiedades ---------- */

struct item_vec {
	DARRAY(obs_sceneitem_t *) v;
};

static bool vec_cb(obs_scene_t *scene, obs_sceneitem_t *it, void *param)
{
	struct item_vec *iv = param;
	(void)scene;
	da_push_back(iv->v, &it);
	return true;
}

/* Casillas con las fuentes de la escena actual, en el mismo orden que el
 * panel de fuentes de OBS y con lo de cada grupo debajo. */
static void fill_sources(obs_properties_t *group, obs_source_t *skip, obs_scene_t *scene, obs_sceneitem_t *grp,
			 int depth)
{
	struct item_vec iv;
	da_init(iv.v);
	if (grp)
		obs_sceneitem_group_enum_items(grp, vec_cb, &iv);
	else
		obs_scene_enum_items(scene, vec_cb, &iv);
	for (size_t i = iv.v.num; i > 0; i--) {
		obs_sceneitem_t *it = iv.v.array[i - 1];
		obs_source_t *src = obs_sceneitem_get_source(it);
		const char *name = obs_source_get_name(src);
		if (!name || src == skip)
			continue;
		struct dstr label = {0}, k = {0};
		for (int d = 0; d < depth; d++)
			dstr_cat(&label, "    ");
		dstr_cat(&label, name);
		if (obs_sceneitem_is_group(it))
			dstr_cat(&label, obs_module_text("EsGrupo"));
		dstr_printf(&k, "blur_src:%s", name);
		obs_properties_add_bool(group, k.array, label.array);
		dstr_free(&label);
		dstr_free(&k);
		if (obs_sceneitem_is_group(it))
			fill_sources(group, skip, scene, it, depth + 1);
	}
	da_free(iv.v);
}

static void status_text(struct mv *m, struct dstr *out)
{
	pthread_mutex_lock(&m->mtx);
	dstr_copy(out, obs_module_text("Estado.Titulo"));
	dstr_cat(out, "<br>");
	if (m->n_set)
		dstr_catf(out, obs_module_text("Estado.Normal"), m->normal.pos.x, m->normal.pos.y,
			  m->normal.scale.x * 100.0f);
	else
		dstr_cat(out, obs_module_text("Estado.NormalNo"));
	dstr_cat(out, "<br>");
	if (m->f_set)
		dstr_catf(out, obs_module_text("Estado.Foco"), m->foco.pos.x, m->foco.pos.y,
			  m->foco.scale.x * 100.0f);
	else
		dstr_cat(out, obs_module_text("Estado.FocoNo"));
	pthread_mutex_unlock(&m->mtx);
}

static bool capture(struct mv *m, const char *pre)
{
	obs_sceneitem_t *it = current_item(m, NULL);
	if (!it) {
		blog(LOG_INFO, "[Movetron] la fuente no esta en ninguna escena");
		return false;
	}
	struct pose p;
	read_pose(it, &p);
	obs_sceneitem_release(it);
	obs_data_t *s = obs_source_get_settings(m->ctx);
	pose_to_data(s, pre, &p);
	mv_update(m, s); /* OBS aplica los cambios de filtros de video en el siguiente fotograma */
	obs_source_update(m->ctx, NULL);
	obs_data_release(s);
	return true;
}

static bool btn_cap_normal(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)props;
	(void)p;
	return capture(data, "n");
}

static bool btn_cap_foco(obs_properties_t *props, obs_property_t *p, void *data)
{
	(void)props;
	(void)p;
	return capture(data, "f");
}

/* ---------- presets ---------- */


/* Calcula la posicion B a partir de la A: escala k y ancla en el lienzo
 * (ax/ay: 0 = izquierda/arriba, 1 = centro, 2 = derecha/abajo). */
static bool place_b(struct mv *m, obs_sceneitem_t *it, float k, int ax, int ay, struct pose *out)
{
	struct obs_video_info ovi;
	if (!obs_get_video_info(&ovi))
		return false;
	float cw = (float)ovi.base_width, ch = (float)ovi.base_height;
	float margin = ch * 0.03f;
	struct pose n = m->normal, f = m->normal;
	float w, h, bx, by, bw, bh;
	visual_size(it, &n, &w, &h);
	if (w < 1.0f || h < 1.0f)
		return false;
	/* se coloca la zona que se ve (bw x bh, desplazada bx,by dentro de la caja) */
	visible_box(it, &n, &bx, &by, &bw, &bh);
	float nw = w * k, nh = h * k;
	uint32_t al = obs_sceneitem_get_alignment(it);
	float ox = (al & OBS_ALIGN_LEFT) ? 0.0f : (al & OBS_ALIGN_RIGHT) ? nw : nw * 0.5f;
	float oy = (al & OBS_ALIGN_TOP) ? 0.0f : (al & OBS_ALIGN_BOTTOM) ? nh : nh * 0.5f;
	float vw = bw * k, vh = bh * k;
	float tlx = ax == 0 ? margin : ax == 2 ? cw - vw - margin : (cw - vw) * 0.5f;
	float tly = ay == 0 ? margin : ay == 2 ? ch - vh - margin : (ch - vh) * 0.5f;
	f.pos.x = tlx - bx * k + ox;
	f.pos.y = tly - by * k + oy;
	f.scale.x = n.scale.x * k;
	f.scale.y = n.scale.y * k;
	f.bounds.x = n.bounds.x * k;
	f.bounds.y = n.bounds.y * k;
	f.rot = 0.0f;
	*out = f;
	return true;
}

static bool preset_escalar_changed(obs_properties_t *props, obs_property_t *p, obs_data_t *s)
{
	(void)p;
	obs_property_set_visible(obs_properties_get(props, "foco_tam"), obs_data_get_bool(s, "preset_escalar"));
	return true;
}

static bool btn_apply_preset(obs_properties_t *props, obs_property_t *prop, void *data)
{
	struct mv *m = data;
	(void)props;
	(void)prop;
	bool nested = false;
	obs_sceneitem_t *it = current_item(m, &nested);
	if (!it)
		return false;
	if (nested) {
		blog(LOG_INFO, "[Movetron] presets: la fuente esta dentro de un grupo; "
			       "pon el filtro en el grupo o coloca la posicion B a mano");
		obs_sceneitem_release(it);
		return false;
	}
	obs_data_t *s = obs_source_get_settings(m->ctx);
	/* sin posicion A todavia: se usa la actual */
	if (!m->n_set) {
		struct pose a;
		read_pose(it, &a);
		pose_to_data(s, "n", &a);
		mv_update(m, s);
	}
	int preset = (int)obs_data_get_int(s, "preset");
	float big = (float)obs_data_get_int(s, "foco_tam") / 100.0f;
	/* "Cambiar el tamano en los presets" apagado: solo se mueve, sin escalar */
	bool resize = obs_data_get_bool(s, "preset_escalar");
	struct obs_video_info ovi;
	obs_get_video_info(&ovi);
	float bx, by, w, h;
	visible_box(it, &m->normal, &bx, &by, &w, &h);
	float kbig = h > 0 ? big * (float)ovi.base_height / h : 1.0f;
	if (w * kbig > 0.98f * (float)ovi.base_width)
		kbig = 0.98f * (float)ovi.base_width / w;

	float k = 1.0f;
	int ax = 1, ay = 1, blur = BLUR_NINGUNO, type = MOVETRON_BLUR_GAUSS;
	double radio = 25.0, osc = 30.0;
	switch (preset) {
	case PRESET_SUP_IZQ: ax = 0; ay = 0; break;
	case PRESET_SUP_DER: ax = 2; ay = 0; break;
	case PRESET_INF_IZQ: ax = 0; ay = 2; break;
	case PRESET_INF_DER: ax = 2; ay = 2; break;
	case PRESET_CENTRO: break;
	case PRESET_CENTRO_GRANDE: k = kbig; break;
	case PRESET_ESQUINA_PEQUENA: k = 0.5f; ax = 2; ay = 0; break;
	case PRESET_FOCO_DESENFOQUE: k = kbig; blur = BLUR_TODO_DETRAS; break;
	case PRESET_FOCO_PIXEL:
		k = kbig;
		blur = BLUR_TODO_DETRAS;
		type = MOVETRON_BLUR_PIXEL;
		radio = 24.0;
		osc = 20.0;
		break;
	}
	if (!resize)
		k = 1.0f;
	struct pose b;
	bool ok = place_b(m, it, k, ax, ay, &b);
	obs_sceneitem_release(it);
	if (ok) {
		pose_to_data(s, "f", &b);
		obs_data_set_bool(s, "animar_escala", k != 1.0f || obs_data_get_bool(s, "animar_escala"));
		obs_data_set_int(s, "desenfoque_modo", blur);
		if (blur != BLUR_NINGUNO) {
			obs_data_set_int(s, "desenfoque_tipo", type);
			obs_data_set_double(s, "desenfoque_radio", radio);
			obs_data_set_double(s, "oscurecer", osc);
		}
		mv_update(m, s);
		obs_source_update(m->ctx, NULL);
	}
	obs_data_release(s);
	return ok;
}

static bool btn_test_foco(obs_properties_t *props, obs_property_t *p, void *data)
{
	struct mv *m = data;
	(void)props;
	(void)p;
	obs_source_set_enabled(m->ctx, true);
	return false;
}

static bool btn_test_normal(obs_properties_t *props, obs_property_t *p, void *data)
{
	struct mv *m = data;
	(void)props;
	(void)p;
	obs_source_set_enabled(m->ctx, false);
	return false;
}

static bool blur_mode_changed(obs_properties_t *props, obs_property_t *p, obs_data_t *s)
{
	(void)p;
	int mode = (int)obs_data_get_int(s, "desenfoque_modo");
	int type = (int)obs_data_get_int(s, "desenfoque_tipo");
	obs_property_set_visible(obs_properties_get(props, "desenfoque_fuentes"), mode == BLUR_ELEGIDAS);
	obs_property_set_visible(obs_properties_get(props, "desenfoque_tipo"), mode != BLUR_NINGUNO);
	obs_property_set_visible(obs_properties_get(props, "desenfoque_radio"), mode != BLUR_NINGUNO);
	obs_property_set_visible(obs_properties_get(props, "oscurecer"), mode != BLUR_NINGUNO);
	obs_property_set_visible(obs_properties_get(props, "desenfoque_angulo"),
				 mode != BLUR_NINGUNO && type == MOVETRON_BLUR_MOTION);
	return true;
}

static obs_properties_t *mv_properties(void *data)
{
	struct mv *m = data;
	obs_properties_t *props = obs_properties_create();
	obs_source_t *self = m ? obs_filter_get_parent(m->ctx) : NULL;

	movetron_add_info(props, "info", obs_module_text("Info"));

	/* posiciones */
	obs_properties_t *pos = obs_properties_create();
	if (m) {
		struct dstr st = {0};
		status_text(m, &st);
		obs_properties_add_text(pos, "estado", st.array, OBS_TEXT_INFO);
		dstr_free(&st);
	}
	obs_properties_add_button(pos, "cap_normal", obs_module_text("CapturarNormal"), btn_cap_normal);
	obs_properties_add_button(pos, "cap_foco", obs_module_text("CapturarFoco"), btn_cap_foco);
	obs_properties_add_bool(pos, "animar_escala", obs_module_text("AnimarEscala"));
	obs_properties_add_group(props, "g_pos", obs_module_text("Grupo.Posiciones"), OBS_GROUP_NORMAL, pos);

	/* presets para probar rapido */
	obs_properties_t *pr = obs_properties_create();
	obs_properties_add_text(pr, "preset_info", obs_module_text("Preset.Info"), OBS_TEXT_INFO);
	obs_property_t *pl = obs_properties_add_list(pr, "preset", obs_module_text("Preset"), OBS_COMBO_TYPE_LIST,
						     OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(pl, obs_module_text("Preset.SupIzq"), PRESET_SUP_IZQ);
	obs_property_list_add_int(pl, obs_module_text("Preset.SupDer"), PRESET_SUP_DER);
	obs_property_list_add_int(pl, obs_module_text("Preset.InfIzq"), PRESET_INF_IZQ);
	obs_property_list_add_int(pl, obs_module_text("Preset.InfDer"), PRESET_INF_DER);
	obs_property_list_add_int(pl, obs_module_text("Preset.Centro"), PRESET_CENTRO);
	obs_property_list_add_int(pl, obs_module_text("Preset.CentroGrande"), PRESET_CENTRO_GRANDE);
	obs_property_list_add_int(pl, obs_module_text("Preset.EsquinaPequena"), PRESET_ESQUINA_PEQUENA);
	obs_property_list_add_int(pl, obs_module_text("Preset.FocoDesenfoque"), PRESET_FOCO_DESENFOQUE);
	obs_property_list_add_int(pl, obs_module_text("Preset.FocoPixel"), PRESET_FOCO_PIXEL);
	obs_property_t *pe = obs_properties_add_bool(pr, "preset_escalar", obs_module_text("PresetEscalar"));
	obs_property_set_long_description(pe, obs_module_text("PresetEscalar.Ayuda"));
	obs_property_set_modified_callback(pe, preset_escalar_changed);
	obs_properties_add_int_slider(pr, "foco_tam", obs_module_text("FocoTam"), 20, 100, 1);
	obs_property_int_set_suffix(obs_properties_get(pr, "foco_tam"), " %");
	obs_properties_add_button(pr, "aplicar_preset", obs_module_text("AplicarPreset"), btn_apply_preset);
	obs_properties_add_group(props, "g_preset", obs_module_text("Grupo.Presets"), OBS_GROUP_NORMAL, pr);

	/* animacion */
	obs_properties_t *an = obs_properties_create();
	obs_properties_add_int_slider(an, "duracion", obs_module_text("Duracion"), 0, 5000, 50);
	obs_property_int_set_suffix(obs_properties_get(an, "duracion"), " ms");
	obs_property_t *cv = obs_properties_add_list(an, "curva", obs_module_text("Curva"), OBS_COMBO_TYPE_LIST,
						     OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(cv, obs_module_text("Curva.Lineal"), MOVETRON_EASE_LINEAR);
	obs_property_list_add_int(cv, obs_module_text("Curva.Suave"), MOVETRON_EASE_SUAVE);
	obs_property_list_add_int(cv, obs_module_text("Curva.Entrada"), MOVETRON_EASE_ENTRADA);
	obs_property_list_add_int(cv, obs_module_text("Curva.Salida"), MOVETRON_EASE_SALIDA);
	obs_property_list_add_int(cv, obs_module_text("Curva.Rebote"), MOVETRON_EASE_REBOTE);
	obs_property_list_add_int(cv, obs_module_text("Curva.Elastico"), MOVETRON_EASE_ELASTICO);
	obs_property_list_add_int(cv, obs_module_text("Curva.Retroceso"), MOVETRON_EASE_RETROCESO);
	obs_properties_add_group(props, "g_anim", obs_module_text("Grupo.Animacion"), OBS_GROUP_NORMAL, an);

	/* desenfoque del fondo */
	obs_properties_t *bl = obs_properties_create();
	obs_property_t *md = obs_properties_add_list(bl, "desenfoque_modo", obs_module_text("DesenfoqueModo"),
						     OBS_COMBO_TYPE_LIST, OBS_COMBO_FORMAT_INT);
	obs_property_list_add_int(md, obs_module_text("DesenfoqueModo.Ninguno"), BLUR_NINGUNO);
	obs_property_list_add_int(md, obs_module_text("DesenfoqueModo.Todo"), BLUR_TODO_DETRAS);
	obs_property_list_add_int(md, obs_module_text("DesenfoqueModo.Elegir"), BLUR_ELEGIDAS);
	obs_property_set_modified_callback(md, blur_mode_changed);

	obs_properties_t *fuentes = obs_properties_create();
	obs_source_t *cur = obs_frontend_preview_program_mode_active() ? obs_frontend_get_current_preview_scene()
								       : obs_frontend_get_current_scene();
	obs_scene_t *scene = cur ? obs_scene_from_source(cur) : NULL;
	if (scene)
		fill_sources(fuentes, self, scene, NULL, 0);
	obs_source_release(cur);
	obs_properties_add_group(bl, "desenfoque_fuentes", obs_module_text("DesenfoqueFuentes"), OBS_GROUP_NORMAL,
				 fuentes);

	movetron_add_blur_type_list(bl, "desenfoque_tipo");
	obs_property_set_modified_callback(obs_properties_get(bl, "desenfoque_tipo"), blur_mode_changed);
	obs_properties_add_float_slider(bl, "desenfoque_radio", obs_module_text("Intensidad"), 0.0, 300.0, 0.5);
	obs_properties_add_float_slider(bl, "desenfoque_angulo", obs_module_text("Angulo"), 0.0, 360.0, 1.0);
	obs_properties_add_float_slider(bl, "oscurecer", obs_module_text("Oscurecer"), 0.0, 100.0, 1.0);
	obs_property_float_set_suffix(obs_properties_get(bl, "oscurecer"), " %");
	obs_properties_add_group(props, "g_blur", obs_module_text("Grupo.Desenfoque"), OBS_GROUP_NORMAL, bl);

	/* probar y control */
	obs_properties_t *ct = obs_properties_create();
	obs_properties_add_button(ct, "probar_foco", obs_module_text("ProbarFoco"), btn_test_foco);
	obs_properties_add_button(ct, "probar_normal", obs_module_text("ProbarNormal"), btn_test_normal);
	obs_properties_add_text(ct, "control_info", obs_module_text("Control.Info"), OBS_TEXT_INFO);
	obs_properties_add_group(props, "g_ctrl", obs_module_text("Grupo.Control"), OBS_GROUP_NORMAL, ct);
	return props;
}

struct obs_source_info movetron_move_info = {
	.id = MOVETRON_MOVE_ID,
	.type = OBS_SOURCE_TYPE_FILTER,
	.output_flags = OBS_SOURCE_VIDEO,
	.get_name = mv_name,
	.create = mv_create,
	.destroy = mv_destroy,
	.update = mv_update,
	.get_defaults = mv_defaults,
	.get_properties = mv_properties,
	.video_render = mv_render,
	.filter_remove = mv_filter_remove,
};
