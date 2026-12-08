/* Movetron by DarthPoti - piezas compartidas entre filtros
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <obs-module.h>

#define MOVETRON_MOVE_ID "movetron_move"
#define MOVETRON_BLUR_ID "movetron_blur"
/* nombre del filtro de desenfoque que Movetron anade solo a las fuentes */
#define MOVETRON_BLUR_AUTO_NAME "Movetron desenfoque"

enum movetron_blur_type {
	MOVETRON_BLUR_GAUSS = 0,
	MOVETRON_BLUR_BOX = 1,
	MOVETRON_BLUR_PIXEL = 2,
	MOVETRON_BLUR_MOTION = 3,
	MOVETRON_BLUR_ZOOM = 4,
};

/* Cuanto del desenfoque se aplica (0 = nada, 1 = completo) en un filtro de
 * desenfoque controlado por Movetron. No hace nada si no es nuestro filtro. */
void movetron_blur_set_mix(obs_source_t *filter, float mix);
float movetron_blur_get_mix(obs_source_t *filter);
void movetron_add_blur_type_list(obs_properties_t *props, const char *key);

/* texto de ayuda con el logo delante (plugin-main.c) */
void movetron_add_info(obs_properties_t *props, const char *name, const char *text);
