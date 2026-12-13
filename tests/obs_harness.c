/* Movetron by DarthPoti - prueba con libobs real (Linux, sin interfaz)
 * Crea una escena con un fondo partido rojo/azul y una "camara", pone el
 * filtro Movetron en la camara (y luego en un grupo), pulsa sus botones,
 * activa el modo foco y comprueba posicion, tamano y desenfoque leyendo
 * los pixeles de la escena renderizada.
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <obs.h>
#include <obs-module.h>
#include <util/platform.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>

static int warnings = 0;
static void log_handler(int lvl, const char *fmt, va_list args, void *p)
{
	char buf[4096];
	(void)p;
	vsnprintf(buf, sizeof(buf), fmt, args);
	if (lvl <= LOG_WARNING && (strstr(buf, "ovetron") || strstr(buf, "effect") || strstr(buf, "shader"))) {
		warnings++;
		printf("AVISO: %s\n", buf);
	} else if (strstr(buf, "Movetron")) {
		printf("%s\n", buf);
	}
}

/* fuente de prueba: rectangulo de color; "partido" = mitad roja, mitad azul */
struct tsrc { uint32_t w, h; bool split; uint32_t color; };
static const char *ts_name(void *u) { (void)u; return "prueba"; }
static void *ts_create(obs_data_t *s, obs_source_t *src)
{
	(void)src;
	struct tsrc *t = bzalloc(sizeof(*t));
	t->w = (uint32_t)obs_data_get_int(s, "w");
	t->h = (uint32_t)obs_data_get_int(s, "h");
	t->split = obs_data_get_bool(s, "split");
	t->color = (uint32_t)obs_data_get_int(s, "color");
	return t;
}
static void ts_destroy(void *d) { bfree(d); }
static uint32_t ts_w(void *d) { return ((struct tsrc *)d)->w; }
static uint32_t ts_h(void *d) { return ((struct tsrc *)d)->h; }
static void rect(gs_effect_t *solid, uint32_t argb, float x, float y, float w, float h)
{
	struct vec4 c;
	vec4_from_rgba(&c, argb);
	gs_effect_set_vec4(gs_effect_get_param_by_name(solid, "color"), &c);
	gs_matrix_push();
	gs_matrix_translate3f(x, y, 0.0f);
	while (gs_effect_loop(solid, "Solid"))
		gs_draw_sprite(NULL, 0, (uint32_t)w, (uint32_t)h);
	gs_matrix_pop();
}
static void ts_render(void *d, gs_effect_t *e)
{
	struct tsrc *t = d;
	(void)e;
	gs_effect_t *solid = obs_get_base_effect(OBS_EFFECT_SOLID);
	if (t->split) {
		rect(solid, 0xFF0000FF, 0, 0, t->w / 2.0f, t->h); /* rojo (formato ABGR) */
		rect(solid, 0xFFFF0000, t->w / 2.0f, 0, t->w / 2.0f, t->h); /* azul */
	} else {
		rect(solid, t->color, 0, 0, t->w, t->h);
	}
}
static struct obs_source_info ts_info = {
	.id = "prueba_color", .type = OBS_SOURCE_TYPE_INPUT, .output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW,
	.get_name = ts_name, .create = ts_create, .destroy = ts_destroy,
	.get_width = ts_w, .get_height = ts_h, .video_render = ts_render,
};

static obs_source_t *color_src(const char *name, int w, int h, bool split, uint32_t color)
{
	obs_data_t *s = obs_data_create();
	obs_data_set_int(s, "w", w);
	obs_data_set_int(s, "h", h);
	obs_data_set_bool(s, "split", split);
	obs_data_set_int(s, "color", color);
	obs_source_t *src = obs_source_create("prueba_color", name, s, NULL);
	obs_data_release(s);
	return src;
}

/* renderiza la escena y devuelve el pixel (x,y) como 0xRRGGBB */
static uint8_t frame[1920 * 1080 * 4];
static void grab(obs_source_t *scene)
{
	obs_enter_graphics();
	gs_texrender_t *tr = gs_texrender_create(GS_RGBA, GS_ZS_NONE);
	gs_stagesurf_t *st = gs_stagesurface_create(1920, 1080, GS_RGBA);
	if (gs_texrender_begin(tr, 1920, 1080)) {
		struct vec4 z;
		vec4_zero(&z);
		gs_clear(GS_CLEAR_COLOR, &z, 0, 0);
		gs_ortho(0, 1920, 0, 1080, -100, 100);
		obs_source_video_render(scene);
		gs_texrender_end(tr);
	}
	gs_stage_texture(st, gs_texrender_get_texture(tr));
	uint8_t *data;
	uint32_t ls;
	if (gs_stagesurface_map(st, &data, &ls)) {
		for (int y = 0; y < 1080; y++)
			memcpy(frame + y * 1920 * 4, data + y * ls, 1920 * 4);
		gs_stagesurface_unmap(st);
	}
	gs_stagesurface_destroy(st);
	gs_texrender_destroy(tr);
	obs_leave_graphics();
}
static const char *shots_dir = NULL;
static void save_shot(const char *name)
{
	if (!shots_dir)
		return;
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s.ppm", shots_dir, name);
	FILE *f = fopen(path, "wb");
	if (!f)
		return;
	fprintf(f, "P6\n1920 1080\n255\n");
	for (int i = 0; i < 1920 * 1080; i++)
		fwrite(frame + i * 4, 1, 3, f);
	fclose(f);
}

static void px(int x, int y, int *r, int *g, int *b)
{
	uint8_t *p = frame + (y * 1920 + x) * 4;
	*r = p[0];
	*g = p[1];
	*b = p[2];
}

/* espera hasta 4 s a que el elemento llegue a (x,y) */
static void wait_pos(obs_sceneitem_t *it, float x, float y)
{
	struct vec2 v;
	for (int i = 0; i < 80; i++) {
		obs_sceneitem_get_pos(it, &v);
		if (fabsf(v.x - x) < 1.0f && fabsf(v.y - y) < 1.0f)
			break;
		os_sleep_ms(50);
	}
	os_sleep_ms(100);
}

static int fails = 0;
#define CHECK(c, ...) do { if (c) { printf("ok: " __VA_ARGS__); printf("\n"); } else { printf("FALLO: " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void click(obs_source_t *filter, const char *name)
{
	obs_properties_t *props = obs_source_properties(filter);
	obs_property_t *p = obs_properties_get(props, name);
	if (!p)
		printf("FALLO: no existe el boton %s\n", name), fails++;
	else
		obs_property_button_clicked(p, filter);
	obs_properties_destroy(props);
}

static void set_bool(obs_source_t *f, const char *k, bool v)
{
	obs_data_t *s = obs_source_get_settings(f);
	obs_data_set_bool(s, k, v);
	obs_data_release(s);
}

static void set_int(obs_source_t *f, const char *k, long long v)
{
	obs_data_t *s = obs_source_get_settings(f);
	obs_data_set_int(s, k, v);
	obs_data_release(s);
}

/* nitidez del borde rojo/azul del fondo: cuanto cambia el rojo en 6 px */
static int edge_mix(void)
{
	int r, g, b;
	px(954, 100, &r, &g, &b);
	return r; /* nitido: 255 (rojo puro); desenfocado: bastante menos */
}

int main(int argc, char **argv)
{
	if (argc < 3) {
		fprintf(stderr, "uso: harness modulo.so carpeta_data\n");
		return 2;
	}
	base_set_log_handler(log_handler, NULL);
	if (argc > 3)
		shots_dir = argv[3];
	if (!obs_startup("es-ES", NULL, NULL)) { printf("obs_startup fallo\n"); return 1; }
	struct obs_video_info ovi = {0};
	ovi.graphics_module = "libobs-opengl";
	ovi.fps_num = 30; ovi.fps_den = 1;
	ovi.base_width = ovi.output_width = 1920;
	ovi.base_height = ovi.output_height = 1080;
	ovi.output_format = VIDEO_FORMAT_NV12;
	ovi.adapter = 0; ovi.gpu_conversion = true;
	ovi.colorspace = VIDEO_CS_709; ovi.range = VIDEO_RANGE_PARTIAL;
	ovi.scale_type = OBS_SCALE_BICUBIC;
	int vr = obs_reset_video(&ovi);
	if (vr != OBS_VIDEO_SUCCESS) { printf("obs_reset_video fallo (%d)\n", vr); return 1; }
	obs_register_source(&ts_info);

	obs_module_t *mod = NULL;
	int r = obs_open_module(&mod, argv[1], argv[2]);
	if (r != MODULE_SUCCESS || !obs_init_module(mod)) { printf("no se pudo cargar el modulo (%d)\n", r); return 1; }
	printf("modulo cargado: %s\n", obs_source_get_display_name("movetron_move"));

	obs_scene_t *scene = obs_scene_create("Escena");
	obs_source_t *scene_src = obs_scene_get_source(scene);
	obs_source_t *fondo = color_src("Fondo", 1920, 1080, true, 0);
	obs_source_t *cam = color_src("Camara", 400, 300, false, 0xFF00FF00);
	obs_scene_add(scene, fondo);
	obs_sceneitem_t *it = obs_scene_add(scene, cam);
	struct vec2 v;
	vec2_set(&v, 1400, 700);
	obs_sceneitem_set_pos(it, &v);
	obs_set_output_source(0, scene_src);

	/* ---- 1) filtro en una fuente ---- */
	obs_source_t *f = obs_source_create("movetron_move", "Movetron", NULL, NULL);
	obs_source_filter_add(cam, f);
	for (int i = 0; i < 60 && obs_source_enabled(f); i++)
		os_sleep_ms(50); /* espera al primer fotograma (en CI puede tardar) */
	CHECK(!obs_source_enabled(f), "un filtro nuevo empieza en NORMAL (ojo apagado)");
	click(f, "cap_normal");
	set_int(f, "preset", 7); /* modo charla con desenfoque */
	set_bool(f, "preset_escalar", false); /* primero: solo mover, sin escalar */
	click(f, "aplicar_preset");
	obs_data_t *s = obs_source_get_settings(f);
	CHECK(fabs(obs_data_get_double(s, "f_sx") - obs_data_get_double(s, "n_sx")) < 0.001,
	      "preset sin cambiar tamano: solo mueve (escala %.2f)", obs_data_get_double(s, "f_sx"));
	CHECK(fabs(obs_data_get_double(s, "f_px") - 760) < 2, "preset sin cambiar tamano: centrado (x %.0f)",
	      obs_data_get_double(s, "f_px"));
	obs_data_release(s);
	set_bool(f, "preset_escalar", true);
	click(f, "aplicar_preset");
	s = obs_source_get_settings(f);
	printf("foco automatico: x %.0f y %.0f escala %.2f\n", obs_data_get_double(s, "f_px"),
	       obs_data_get_double(s, "f_py"), obs_data_get_double(s, "f_sx"));
	CHECK(fabs(obs_data_get_double(s, "f_sx") - 2.52) < 0.05, "preset modo charla agranda al 70%% del alto");
	CHECK(obs_data_get_int(s, "desenfoque_modo") == 1, "preset modo charla activa el desenfoque del fondo");
	obs_data_release(s);

	grab(scene_src);
	save_shot("1-normal");
	CHECK(edge_mix() > 240, "fondo nitido en NORMAL (rojo %d)", edge_mix());

	obs_source_set_enabled(f, true);
	os_sleep_ms(400);
	obs_sceneitem_get_pos(it, &v);
	printf("a mitad de camino: x %.0f y %.0f\n", v.x, v.y);
	CHECK(v.x < 1399 && v.x > 455, "se mueve poco a poco (no salta)");
	wait_pos(it, 456.0f, 162.0f);
	obs_sceneitem_get_pos(it, &v);
	struct vec2 sc;
	obs_sceneitem_get_scale(it, &sc);
	printf("en foco: x %.1f y %.1f escala %.2f\n", v.x, v.y, sc.x);
	CHECK(fabsf(v.x - 456.0f) < 2 && fabsf(v.y - 162.0f) < 2 && fabsf(sc.x - 2.52f) < 0.01f,
	      "llega a la posicion de foco centrada");
	obs_source_t *bf = obs_source_get_filter_by_name(fondo, "Movetron desenfoque");
	CHECK(bf != NULL, "el fondo recibe el filtro de desenfoque");
	obs_source_release(bf);
	grab(scene_src);
	save_shot("2-foco");
	int rr, gg, bb;
	px(960, 540, &rr, &gg, &bb);
	CHECK(gg > 200 && rr < 30, "la camara se ve en el centro (%d,%d,%d)", rr, gg, bb);
	CHECK(edge_mix() < 230, "fondo desenfocado en FOCO (gaussiano, rojo %d)", edge_mix());
	px(100, 100, &rr, &gg, &bb);
	CHECK(rr < 230 && rr > 120, "fondo oscurecido un 30%% (rojo %d)", rr);

	const char *tipos[] = {"gaussiano", "caja", "pixel", "movimiento", "zoom"};
	for (int t = 1; t <= 4; t++) {
		s = obs_source_get_settings(f);
		obs_data_set_int(s, "desenfoque_tipo", t);
		obs_data_set_double(s, "oscurecer", 0.0);
		obs_source_update(f, s);
		obs_data_release(s);
		/* OBS aplica los ajustes de filtros en los siguientes fotogramas */
		for (int w = 0; w < 30; w++) {
			os_sleep_ms(100);
			grab(scene_src);
			px(100, 100, &rr, &gg, &bb);
			if (rr > 245)
				break;
		}
		{
			char n[64];
			snprintf(n, sizeof(n), "3-tipo-%s", tipos[t]);
			save_shot(n);
		}
		px(100, 100, &rr, &gg, &bb);
		printf("tipo %s: borde %d, lejos (%d,%d,%d)\n", tipos[t], edge_mix(), rr, gg, bb);
		CHECK(rr > 245 && bb < 10, "tipo %s no ensucia lejos del borde", tipos[t]);
		if (t == 1 || t == 3)
			CHECK(edge_mix() < 240, "tipo %s desenfoca el borde", tipos[t]);
	}

	obs_source_set_enabled(f, false);
	wait_pos(it, 1400.0f, 700.0f);
	obs_sceneitem_get_pos(it, &v);
	CHECK(fabsf(v.x - 1400) < 1 && fabsf(v.y - 700) < 1, "vuelve a NORMAL (x %.1f y %.1f)", v.x, v.y);
	grab(scene_src);
	CHECK(edge_mix() > 240, "fondo nitido otra vez (rojo %d)", edge_mix());

	/* preset de esquina, solo movimiento */
	set_int(f, "preset", 0);
	click(f, "aplicar_preset");
	s = obs_source_get_settings(f);
	obs_data_set_bool(s, "animar_escala", false);
	obs_source_update(f, s);
	CHECK(obs_data_get_int(s, "desenfoque_modo") == 0, "preset de esquina quita el desenfoque");
	obs_data_release(s);
	os_sleep_ms(200);
	obs_source_set_enabled(f, true);
	wait_pos(it, 32.4f, 32.4f);
	obs_sceneitem_get_pos(it, &v);
	obs_sceneitem_get_scale(it, &sc);
	CHECK(fabsf(v.x - 32.4f) < 1 && fabsf(v.y - 32.4f) < 1 && fabsf(sc.x - 1.0f) < 0.01f,
	      "preset esquina superior izquierda, mismo tamano (x %.1f y %.1f escala %.2f)", v.x, v.y, sc.x);
	obs_source_set_enabled(f, false);
	wait_pos(it, 1400.0f, 700.0f);
	obs_source_filter_remove(cam, f);
	obs_source_release(f);

	/* ---- 2) filtro en un grupo ---- */
	obs_source_t *marco = color_src("Marco", 500, 400, false, 0xFFFFFFFF);
	obs_sceneitem_t *im = obs_scene_add(scene, marco);
	vec2_set(&v, 1350, 650);
	obs_sceneitem_set_pos(im, &v);
	obs_sceneitem_set_order(im, OBS_ORDER_MOVE_DOWN);
	obs_sceneitem_t *items[2] = {im, it};
	obs_sceneitem_t *grp = obs_scene_insert_group(scene, "Grupo", items, 2);
	CHECK(grp != NULL, "grupo creado");
	obs_source_t *gsrc = obs_sceneitem_get_source(grp);
	struct vec2 g0;
	obs_sceneitem_get_pos(grp, &g0);
	obs_source_t *f2 = obs_source_create("movetron_move", "Movetron", NULL, NULL);
	obs_source_filter_add(gsrc, f2);
	for (int i = 0; i < 60 && obs_source_enabled(f2); i++)
		os_sleep_ms(50);
	click(f2, "cap_normal");
	set_int(f2, "preset", 7);
	click(f2, "aplicar_preset");
	obs_source_set_enabled(f2, true);
	os_sleep_ms(1500);
	obs_sceneitem_get_pos(grp, &v);
	obs_sceneitem_get_scale(grp, &sc);
	printf("grupo en foco: x %.1f y %.1f escala %.2f\n", v.x, v.y, sc.x);
	CHECK(sc.x > 1.5f && fabsf(v.x - g0.x) > 100, "el grupo entero se mueve y crece");
	grab(scene_src);
	px(960, 540, &rr, &gg, &bb);
	CHECK(gg > 200, "la camara del grupo queda en el centro (%d,%d,%d)", rr, gg, bb);
	CHECK(edge_mix() < 230, "fondo desenfocado con el grupo en foco (rojo %d)", edge_mix());
	obs_source_set_enabled(f2, false);
	wait_pos(grp, g0.x, g0.y);
	obs_sceneitem_get_pos(grp, &v);
	CHECK(fabsf(v.x - g0.x) < 1 && fabsf(v.y - g0.y) < 1, "el grupo vuelve a su sitio");

	obs_source_filter_remove(gsrc, f2);
	obs_source_release(f2);

	/* ---- 3) grupo camara + marco de 1920x1080 escalado (como Marcotron) ----
	 * El marco apunta su zona visible (codepoti_util_*): el preset debe centrar
	 * y ampliar esa zona, no la caja entera de 1920x1080. */
	obs_sceneitem_set_visible(grp, false);
	obs_source_t *ov = color_src("Overlay", 1920, 1080, false, 0x00000000);
	obs_data_t *pv = obs_source_get_private_settings(ov);
	obs_data_set_int(pv, "codepoti_util_x", 585);
	obs_data_set_int(pv, "codepoti_util_y", 310);
	obs_data_set_int(pv, "codepoti_util_w", 750);
	obs_data_set_int(pv, "codepoti_util_h", 560);
	obs_data_release(pv);
	obs_source_t *cam2 = color_src("Camara2", 320, 180, false, 0xFF00FF00);
	obs_sceneitem_t *io = obs_scene_add(scene, ov);
	obs_sceneitem_t *ic = obs_scene_add(scene, cam2);
	struct vec2 half;
	vec2_set(&half, 0.5f, 0.5f);
	obs_sceneitem_set_scale(io, &half);
	vec2_set(&v, 100, 100);
	obs_sceneitem_set_pos(io, &v);
	vec2_set(&v, 420, 280);
	obs_sceneitem_set_pos(ic, &v);
	obs_sceneitem_t *items3[2] = {ic, io};
	obs_sceneitem_t *grp3 = obs_scene_insert_group(scene, "Grupo marco", items3, 2);
	os_sleep_ms(200);
	obs_source_t *f3 = obs_source_create("movetron_move", "Movetron", NULL, NULL);
	obs_source_filter_add(obs_sceneitem_get_source(grp3), f3);
	for (int i = 0; i < 60 && obs_source_enabled(f3); i++)
		os_sleep_ms(50);
	struct vec2 p3;
	obs_sceneitem_get_pos(grp3, &p3);
	click(f3, "cap_normal");
	set_int(f3, "preset", 5); /* centro y grande */
	click(f3, "aplicar_preset");
	obs_data_t *s3 = obs_source_get_settings(f3);
	float fx = (float)obs_data_get_double(s3, "f_px"), fy = (float)obs_data_get_double(s3, "f_py");
	float fs = (float)obs_data_get_double(s3, "f_sx");
	obs_data_release(s3);
	/* zona visible dentro del grupo (el grupo empieza en la esquina del marco, 100,100) */
	float zx = 585 * 0.5f + 100 - p3.x, zy = 310 * 0.5f + 100 - p3.y, zh = 560 * 0.5f, zw = 750 * 0.5f;
	float cx = fx + fs * (zx + zw / 2), cy = fy + fs * (zy + zh / 2);
	printf("grupo con marco: pos %.1f,%.1f escala %.2f -> zona centrada en %.1f,%.1f alto %.0f\n", fx, fy, fs, cx, cy,
	       zh * fs);
	CHECK(fabsf(cx - 960) < 3 && fabsf(cy - 540) < 3, "la zona visible del marco queda en el centro");
	CHECK(fabsf(zh * fs - 0.7f * 1080) < 4, "la zona visible ocupa el 70%% del alto (no la caja de 1920x1080)");
	obs_source_filter_remove(obs_sceneitem_get_source(grp3), f3);
	obs_source_release(f3);
	obs_source_release(ov);
	obs_source_release(cam2);

	obs_set_output_source(0, NULL);
	obs_source_release(marco);
	obs_source_release(cam);
	obs_source_release(fondo);
	obs_scene_release(scene);
	obs_shutdown();
	printf("avisos del registro: %d\n", warnings);
	bool ok = fails == 0 && warnings == 0;
	printf(ok ? "PRUEBA OK\n" : "PRUEBA FALLIDA (%d)\n", fails);
	return ok ? 0 : 1;
}
