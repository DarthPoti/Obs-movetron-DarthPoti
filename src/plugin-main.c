/*
 * Movetron by DarthPoti - mueve, escala y desenfoca fuentes de OBS con
 * animacion suave, sin cambiar de escena.
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <obs-module.h>
#include "version.h"
#include "updater.h"
#include "guide.h"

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

bool obs_module_load(void)
{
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
