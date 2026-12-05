/* Movetron by DarthPoti - curvas de animacion
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

enum movetron_easing {
	MOVETRON_EASE_LINEAR = 0,
	MOVETRON_EASE_SUAVE = 1,   /* entrada y salida suaves (cubica) */
	MOVETRON_EASE_ENTRADA = 2, /* empieza despacio */
	MOVETRON_EASE_SALIDA = 3,  /* termina despacio */
	MOVETRON_EASE_REBOTE = 4,  /* rebota al llegar */
	MOVETRON_EASE_ELASTICO = 5,
	MOVETRON_EASE_RETROCESO = 6, /* se pasa un poco y vuelve */
	MOVETRON_EASE_COUNT
};

/* t en [0,1] -> progreso (puede salirse algo de [0,1] en elastico/retroceso) */
float movetron_ease(int type, float t);
static inline float movetron_lerp(float a, float b, float t)
{
	return a + (b - a) * t;
}
