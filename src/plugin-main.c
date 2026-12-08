/*
 * Movetron by DarthPoti - mueve, escala y desenfoca fuentes de OBS con
 * animacion suave, sin cambiar de escena.
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef _WIN32
#define _GNU_SOURCE /* dladdr */
#endif
#include <obs-module.h>
#include <util/dstr.h>
#include <util/platform.h>
#include "version.h"
#include "updater.h"
#include "guide.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("movetron", "es-ES")
OBS_MODULE_AUTHOR("DarthPoti")

extern struct obs_source_info movetron_move_info;
extern struct obs_source_info movetron_blur_info;

const char *obs_module_name(void)
{
	return "Movetron";
}

const char *obs_module_description(void)
{
	return "Movetron by DarthPoti: mueve, escala y desenfoca fuentes con animacion suave";
}

/* Deja el plugin cargado en memoria hasta que se cierre OBS del todo. Si al
 * salir hay una ventana del actualizador abierta o una descarga a medias, su
 * hilo sigue teniendo codigo al que volver y OBS no se cuelga ni se cierra
 * con error. */
static void pin_module(void)
{
#ifdef _WIN32
	HMODULE h = NULL;
	if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
				(LPCWSTR)(void *)pin_module, &h))
		blog(LOG_WARNING, "[Movetron] no se pudo fijar el modulo en memoria");
#else
	Dl_info info;
	if (dladdr((void *)pin_module, &info) && info.dli_fname) {
		if (!dlopen(info.dli_fname, RTLD_NOW | RTLD_NODELETE))
			blog(LOG_WARNING, "[Movetron] no se pudo fijar el modulo en memoria");
	}
#endif
}

/* Texto de ayuda del filtro con el logo de Movetron delante. En Windows
 * obs_module_file da una ruta RELATIVA ("../../data/...") con '\\' y
 * espacios ("Program Files"): Qt no encuentra la imagen y sale el icono de
 * archivo roto. Hace falta una URL file:/// absoluta, con '/' y los
 * caracteres raros codificados. */
void movetron_add_info(obs_properties_t *props, const char *name, const char *text)
{
	char *rel = obs_module_file("logo-movetron.png");
	char *logo = rel ? os_get_abs_path_ptr(rel) : NULL;
	bfree(rel);
	if (!logo) {
		obs_properties_add_text(props, name, text, OBS_TEXT_INFO);
		return;
	}
	struct dstr url = {0};
	dstr_copy(&url, "file://");
	if (logo[0] != '/')
		dstr_cat(&url, "/"); /* C:/... -> file:///C:/... */
	for (const unsigned char *c = (const unsigned char *)logo; *c; c++) {
		if (*c == '\\')
			dstr_cat_ch(&url, '/');
		else if (*c <= ' ' || *c >= 0x7f || *c == '%' || *c == '#' || *c == '?' || *c == '"' ||
			 *c == '\'' || *c == '<' || *c == '>')
			dstr_catf(&url, "%%%02X", *c);
		else
			dstr_cat_ch(&url, (char)*c);
	}
	struct dstr s = {0};
	dstr_printf(&s,
		    "<table><tr><td><img src=\"%s\" width=\"48\" "
		    "height=\"48\"></td><td style=\"padding-left:10px;"
		    "vertical-align:middle\">%s</td></tr></table>",
		    url.array, text);
	obs_properties_add_text(props, name, s.array, OBS_TEXT_INFO);
	dstr_free(&s);
	dstr_free(&url);
	bfree(logo);
}

bool obs_module_load(void)
{
	pin_module();
	obs_register_source(&movetron_move_info);
	obs_register_source(&movetron_blur_info);
	blog(LOG_INFO, "[Movetron] by DarthPoti, version %s cargado", MOVETRON_VERSION);
	return true;
}

void obs_module_post_load(void)
{
	movetron_guide_init();
	movetron_updater_init();
}

void obs_module_unload(void)
{
	movetron_guide_shutdown();
	movetron_updater_shutdown();
}
