#ifndef __QINDIE_RMX_H__
#define __QINDIE_RMX_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum gameops_e
{
	OP_GETVAR,
	OP_SETVAR,
	OP_EXECMD,
	OP_CONPRINT,
	OP_DEACTMOUSE,
	OP_GETNORMALSTHRESHVAL
} gameops_t;

typedef union gameparam_u
{
	int32_t intval;
	float fltval;
	const char *strval;
	const int *pintval;
	const float *pfltval;
} gameparam_t;

typedef union gameparamret_u
{
	int32_t intval;
	float fltval;
	char *strval;
	int *pintval;
	float *pfltval;
} gameparamret_t;

typedef gameparamret_t (__cdecl *game_api)(gameops_t op, gameparam_t p0, gameparam_t p1, gameparam_t p2);
typedef void (*rmx_proc_t)(void);
typedef rmx_proc_t (*rmx_get_proc_fn)(const char *name);

typedef void (*fn_rmx_begin_loading_map)(const char *mapname);
typedef void (*fn_rmx_setplayerpos)(const float *origin, const float *direction);
typedef void (*fn_rmx_set_game_api)(game_api fn);
typedef void (*fn_rmx_flashlight_enable)(int val);

enum light_type_e
{
	LIGHT_NONE = 0,
	LIGHT_DYNAMIC = 1,
	LIGHT_CORONA = 2,
	LIGHT_FLASHLIGHT = 4,
	LIGHT_NEW = 8,
	LIGHT_DISTANT = 16,

	LIGHT_ALL = (LIGHT_DYNAMIC | LIGHT_CORONA | LIGHT_FLASHLIGHT | LIGHT_NEW | LIGHT_DISTANT)
};

typedef int (*fn_rmx_light_add)(int light_type, int ord, const float *position, const float *direction, const float *color, float radius);
typedef void (*fn_rmx_lights_clear)(unsigned int light_types);

typedef void (*fn_matrix_print_s)(const float *mat, const char *info);
typedef void (*fn_matrix_update_camera)(const float *mat);
typedef void (*fn_matrix_preferred_address)(const void *addr);

enum qind_global_options_e
{
	OPT_NORMALPTR,
};
typedef void (*fn_global_options_set)(int id, void *data);

extern fn_rmx_begin_loading_map rmx_begin_loading_map;
extern fn_rmx_setplayerpos rmx_setplayerpos;
extern fn_rmx_set_game_api rmx_set_game_api;
extern fn_rmx_flashlight_enable rmx_flashlight_enable;
extern fn_rmx_light_add rmx_light_add;
extern fn_rmx_lights_clear rmx_lights_clear;
extern fn_matrix_print_s qind_mat_print;
extern fn_matrix_update_camera qind_mat_update_camera;
extern fn_matrix_preferred_address qind_mat_preferred_address;
extern fn_global_options_set qind_global_options_set;

void rmx_interface_init(rmx_get_proc_fn getProc);
void rmx_interface_shutdown(void);

#ifdef RMX_ADD_IMPL

static void rmx_noop_begin_loading_map(const char *mapname) { (void)mapname; }
static void rmx_noop_setplayerpos(const float *origin, const float *direction) { (void)origin; (void)direction; }
static void rmx_noop_set_game_api(game_api fn) { (void)fn; }
static void rmx_noop_flashlight_enable(int val) { (void)val; }
static int rmx_noop_light_add(int light_type, int ord, const float *position, const float *direction, const float *color, float radius)
{
	(void)light_type; (void)ord; (void)position; (void)direction; (void)color; (void)radius;
	return 0;
}
static void rmx_noop_lights_clear(unsigned int light_types) { (void)light_types; }
static void rmx_noop_matrix_print(const float *mat, const char *info) { (void)mat; (void)info; }
static void rmx_noop_matrix_update_camera(const float *mat) { (void)mat; }
static void rmx_noop_matrix_preferred_address(const void *addr) { (void)addr; }
static void rmx_noop_global_options_set(int id, void *data) { (void)id; (void)data; }

fn_rmx_begin_loading_map rmx_begin_loading_map = rmx_noop_begin_loading_map;
fn_rmx_setplayerpos rmx_setplayerpos = rmx_noop_setplayerpos;
fn_rmx_set_game_api rmx_set_game_api = rmx_noop_set_game_api;
fn_rmx_flashlight_enable rmx_flashlight_enable = rmx_noop_flashlight_enable;
fn_rmx_light_add rmx_light_add = rmx_noop_light_add;
fn_rmx_lights_clear rmx_lights_clear = rmx_noop_lights_clear;
fn_matrix_print_s qind_mat_print = rmx_noop_matrix_print;
fn_matrix_update_camera qind_mat_update_camera = rmx_noop_matrix_update_camera;
fn_matrix_preferred_address qind_mat_preferred_address = rmx_noop_matrix_preferred_address;
fn_global_options_set qind_global_options_set = rmx_noop_global_options_set;

void rmx_interface_shutdown(void)
{
	rmx_begin_loading_map = rmx_noop_begin_loading_map;
	rmx_setplayerpos = rmx_noop_setplayerpos;
	rmx_set_game_api = rmx_noop_set_game_api;
	rmx_flashlight_enable = rmx_noop_flashlight_enable;
	rmx_light_add = rmx_noop_light_add;
	rmx_lights_clear = rmx_noop_lights_clear;
	qind_mat_print = rmx_noop_matrix_print;
	qind_mat_update_camera = rmx_noop_matrix_update_camera;
	qind_mat_preferred_address = rmx_noop_matrix_preferred_address;
	qind_global_options_set = rmx_noop_global_options_set;
}

void rmx_interface_init(rmx_get_proc_fn getProc)
{
	rmx_proc_t p;

	rmx_interface_shutdown();
	if (!getProc)
		return;

	if ((p = getProc("rmx_begin_loading_map")) != 0) rmx_begin_loading_map = (fn_rmx_begin_loading_map)p;
	if ((p = getProc("rmx_setplayerpos")) != 0) rmx_setplayerpos = (fn_rmx_setplayerpos)p;
	if ((p = getProc("rmx_set_game_api")) != 0) rmx_set_game_api = (fn_rmx_set_game_api)p;
	if ((p = getProc("rmx_flashlight_enable")) != 0) rmx_flashlight_enable = (fn_rmx_flashlight_enable)p;
	if ((p = getProc("rmx_light_add")) != 0) rmx_light_add = (fn_rmx_light_add)p;
	if ((p = getProc("rmx_lights_clear")) != 0) rmx_lights_clear = (fn_rmx_lights_clear)p;
	if ((p = getProc("matrix_print_s")) != 0) qind_mat_print = (fn_matrix_print_s)p;
	if ((p = getProc("matrix_update_camera")) != 0) qind_mat_update_camera = (fn_matrix_update_camera)p;
	if ((p = getProc("matrix_preferred_address")) != 0) qind_mat_preferred_address = (fn_matrix_preferred_address)p;
	if ((p = getProc("global_options_set")) != 0) qind_global_options_set = (fn_global_options_set)p;
}

#endif

#ifdef __cplusplus
}
#endif
#endif
