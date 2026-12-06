/*
 * Movetron by DarthPoti - guia de primeros pasos
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * La primera vez que se abre OBS con Movetron instalado aparece una guia
 * corta, paso a paso, con ventanas del propio sistema (Windows, macOS y
 * Linux). Se puede volver a ver en Herramientas > Movetron: guia de uso.
 * Tras cada actualizacion aparece una guia corta con las novedades de la
 * version (que se ha anadido, mejorado o cambiado).
 */
#include <obs-module.h>
#include <obs-frontend-api.h>
#include <util/dstr.h>
#include <util/platform.h>
#include <util/threading.h>
#include <string.h>
#include <stdio.h>
#include "guide.h"
#include "version.h"

#define GUIDE_STEPS 7
#define GUIDE_URL "https://github.com/DarthPoti/Obs-Movetron-DarthPoti#uso-r%C3%A1pido"

static volatile bool guide_open = false;

/* Muestra un paso. Devuelve true para seguir, false para cerrar la guia. */
#if defined(_WIN32)
#include <windows.h>
static wchar_t *wide(const char *s)
{
	int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
	wchar_t *w = bmalloc(sizeof(wchar_t) * (n > 0 ? n : 1));
	if (n <= 0 || !MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n))
		w[0] = 0;
	return w;
}
static bool show_step(const char *title, const char *text, bool last)
{
	struct dstr t = {0};
	dstr_printf(&t, "%s\n\n%s", text, obs_module_text(last ? "Guia.PieFinal" : "Guia.PieWin"));
	wchar_t *wt = wide(t.array), *wc = wide(title);
	int r = MessageBoxW(NULL, wt, wc,
			    (last ? MB_OK : MB_OKCANCEL) | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
	bfree(wt);
	bfree(wc);
	dstr_free(&t);
	return r == IDOK;
}
#else
#include <sys/wait.h>
#include <unistd.h>
/* ejecuta un programa y devuelve su codigo de salida y lo que escribe */
static int run_capture(char *const argv[], char *out, size_t outsz)
{
	int fd[2];
	if (pipe(fd) != 0)
		return -1;
	pid_t pid = fork();
	if (pid == 0) {
		dup2(fd[1], 1);
		close(fd[0]);
		execvp(argv[0], argv);
		_exit(127);
	}
	close(fd[1]);
	int st = 0;
	if (pid > 0) {
		ssize_t n = read(fd[0], out, outsz - 1);
		out[n > 0 ? n : 0] = 0;
		waitpid(pid, &st, 0);
	}
	close(fd[0]);
	return pid > 0 && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static bool show_step(const char *title, const char *text, bool last)
{
	const char *next = obs_module_text("Guia.Siguiente");
	const char *close = obs_module_text(last ? "Guia.Terminar" : "Guia.Cerrar");
	char out[256] = {0};
#ifdef __APPLE__
	struct dstr esc = {0}, script = {0};
	dstr_copy(&esc, text);
	dstr_replace(&esc, "\\", "\\\\");
	dstr_replace(&esc, "\"", "\\\"");
	if (last)
		dstr_printf(&script,
			    "button returned of (display dialog \"%s\" with title \"%s\" buttons {\"%s\"} "
			    "default button 1)",
			    esc.array, title, close);
	else
		dstr_printf(&script,
			    "button returned of (display dialog \"%s\" with title \"%s\" buttons {\"%s\", \"%s\"} "
			    "default button 2 cancel button 1)",
			    esc.array, title, close, next);
	char *argv[] = {"osascript", "-e", script.array, NULL};
	int code = run_capture(argv, out, sizeof(out));
	dstr_free(&esc);
	dstr_free(&script);
	return !last && code == 0 && strstr(out, next) != NULL;
#else
	struct dstr t = {0}, ti = {0}, ok = {0}, no = {0};
	dstr_printf(&t, "--text=%s", text);
	dstr_printf(&ti, "--title=%s", title);
	dstr_printf(&ok, "--ok-label=%s", last ? close : next);
	dstr_printf(&no, "--cancel-label=%s", close);
	char *argv_q[] = {"zenity", "--question", "--no-markup", "--width=460", ti.array, t.array, ok.array, no.array, NULL};
	char *argv_i[] = {"zenity", "--info", "--no-markup", "--width=460", ti.array, t.array, ok.array, NULL};
	int code = run_capture(last ? argv_i : argv_q, out, sizeof(out));
	if (code == 127 || code < 0) {
		/* sin zenity: la guia queda en el registro y en la web */
		blog(LOG_INFO, "[Movetron] %s: %s", title, text);
		code = 0;
	}
	dstr_free(&t);
	dstr_free(&ti);
	dstr_free(&ok);
	dstr_free(&no);
	return !last && code == 0;
#endif
}
#endif

static void *guide_thread(void *param)
{
	bool update = param != NULL;
	os_set_thread_name("movetron-guia");
	if (update) {
		/* guia de actualizacion: novedades + recordatorio de la guia completa */
		struct dstr title = {0}, text = {0};
		dstr_printf(&title, "Movetron by DarthPoti %s - %s", MOVETRON_VERSION,
			    obs_module_text("Novedades.Titulo"));
		dstr_printf(&text, "%s\n\n%s", obs_module_text("Novedades.Texto"),
			    obs_module_text("Novedades.Pie"));
		show_step(title.array, text.array, true);
		dstr_free(&title);
		dstr_free(&text);
		guide_open = false;
		return NULL;
	}
	for (int i = 1; i <= GUIDE_STEPS; i++) {
		char key[32], tkey[32];
		snprintf(key, sizeof(key), "Guia.%d", i);
		snprintf(tkey, sizeof(tkey), "Guia.Titulo%d", i);
		struct dstr title = {0};
		dstr_printf(&title, "Movetron by DarthPoti (%d/%d) - %s", i, GUIDE_STEPS, obs_module_text(tkey));
		bool go = show_step(title.array, obs_module_text(key), i == GUIDE_STEPS);
		dstr_free(&title);
		if (!go)
			break;
	}
	guide_open = false;
	return NULL;
}

static void start_guide(bool update)
{
	if (guide_open)
		return;
	guide_open = true;
	pthread_t th;
	if (pthread_create(&th, NULL, guide_thread, update ? (void *)1 : NULL) == 0)
		pthread_detach(th);
	else
		guide_open = false;
}

static void menu_guide(void *data)
{
	(void)data;
	start_guide(false);
}

static void menu_news(void *data)
{
	(void)data;
	start_guide(true);
}

enum guide_kind { GUIDE_NONE, GUIDE_FULL, GUIDE_UPDATE };

/* Decide que guia toca (primera instalacion, actualizacion o ninguna) y
 * guarda la version vista en la carpeta de ajustes del plugin. */
static enum guide_kind guide_check_and_mark(void)
{
	char *dir = obs_module_config_path("");
	char *path = obs_module_config_path("estado.json");
	enum guide_kind kind = GUIDE_NONE;
	if (dir && path) {
		os_mkdirs(dir);
		obs_data_t *d = obs_data_create_from_json_file(path);
		if (!d)
			d = obs_data_create();
		const char *seen = obs_data_get_string(d, "guia_version");
		if (!*seen && !obs_data_get_bool(d, "guia_vista"))
			kind = GUIDE_FULL; /* primera instalacion */
		else if (strcmp(seen, MOVETRON_VERSION) != 0)
			kind = GUIDE_UPDATE; /* version nueva (o 0.1.0-beta.2, que solo guardaba guia_vista) */
		if (kind != GUIDE_NONE) {
			obs_data_set_bool(d, "guia_vista", true);
			obs_data_set_string(d, "guia_version", MOVETRON_VERSION);
			obs_data_save_json_safe(d, path, "tmp", "bak");
		}
		obs_data_release(d);
	}
	bfree(dir);
	bfree(path);
	return kind;
}

static void on_event(enum obs_frontend_event ev, void *data)
{
	(void)data;
	if (ev != OBS_FRONTEND_EVENT_FINISHED_LOADING)
		return;
	enum guide_kind k = guide_check_and_mark();
	if (k != GUIDE_NONE)
		start_guide(k == GUIDE_UPDATE);
}

void movetron_guide_init(void)
{
	obs_frontend_add_tools_menu_item(obs_module_text("Menu.Guia"), menu_guide, NULL);
	obs_frontend_add_tools_menu_item(obs_module_text("Menu.Novedades"), menu_news, NULL);
	obs_frontend_add_event_callback(on_event, NULL);
}

void movetron_guide_shutdown(void)
{
	obs_frontend_remove_event_callback(on_event, NULL);
}
