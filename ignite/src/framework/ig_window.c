#include "ig_window.h"
#include <stdlib.h>
#include <stdio.h>

void framebuffer_resize_callback(GLFWwindow* window, int width, int height) {
	user_data* ud = glfwGetWindowUserPointer(window);
	if (!ud || !ud->window) return;
	fprintf(stderr, "Janela: framebuffer %dx%d -> %dx%d; fullscreen=%d maximizada=%d minimizada=%d.\n", ud->window->dim.x, ud->window->dim.y, width, height, ud->window->fullscreen, glfwGetWindowAttrib(window, GLFW_MAXIMIZED), glfwGetWindowAttrib(window, GLFW_ICONIFIED));
	ud->window->dim.x = width;
	ud->window->dim.y = height;
	ud->window->resize_requested = true;
}

ig_window* ig_window_create_asp(float asp_ratio, const char* title, const GLFWimage* icons, int icons_count) {
	if (!glfwInit()) return NULL;
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

	ig_window* r = (ig_window*) calloc(1, sizeof(ig_window));
	if (!r) { glfwTerminate(); return NULL; }
	r->resize_requested = false;
	r->ud.window = r;
	const GLFWvidmode* vidmode = glfwGetVideoMode(glfwGetPrimaryMonitor());
	if (!vidmode) { free(r); glfwTerminate(); return NULL; }

    int window_width = vidmode->width * 0.75f;
    int window_height = window_width / asp_ratio;

    if (window_height > vidmode->height * 0.75f) {
        window_height = vidmode->height * 0.75f;
        window_width = window_height * asp_ratio;
    }

	r->dim.x = window_width;
	r->dim.y = window_height;
	r->last_dim.x = window_width;
	r->last_dim.y = window_height;

	r->native_handle = glfwCreateWindow(r->dim.x, r->dim.y, title, NULL, NULL);
	if (!r->native_handle) { free(r); glfwTerminate(); return NULL; }
	if (icons && icons_count > 0) {
		for (int i = 0; i < icons_count; ++i)
			if (!icons[i].pixels || icons[i].width <= 0 || icons[i].height <= 0) { icons_count = 0; break; }
		if (icons_count) glfwSetWindowIcon(r->native_handle, icons_count, icons);
	}
	glfwSetWindowPos(r->native_handle, (vidmode->width / 2) - (r->dim.x / 2), (vidmode->height / 2) - (r->dim.y / 2));
	glfwSetFramebufferSizeCallback(r->native_handle, framebuffer_resize_callback);
	glfwSetWindowUserPointer(r->native_handle, &r->ud);

	return r;
}

ig_window* ig_window_create(const ig_ivec2* dim, const char* title, int full_screen, int monitor, const GLFWimage* icons, int icons_count) {
	if (!glfwInit()) return NULL;
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

	ig_window* r = (ig_window*) calloc(1, sizeof(ig_window));
	if (!r) { glfwTerminate(); return NULL; }
	r->ud.window = r;
	r->resize_requested = false;
	int monitor_count;
	GLFWmonitor** monitors = glfwGetMonitors(&monitor_count);
	if (!monitors || monitor < 0 || monitor >= monitor_count) { free(r); glfwTerminate(); return NULL; }
	const GLFWvidmode* vidmode = glfwGetVideoMode(monitors[monitor]);
	if (!vidmode) { free(r); glfwTerminate(); return NULL; }
	r->dim = *dim;
	r->last_dim.x = r->dim.x;
	r->last_dim.y = r->dim.y;

	r->native_handle = glfwCreateWindow(r->dim.x, r->dim.y, title, NULL, NULL);
	if (!r->native_handle) { free(r); glfwTerminate(); return NULL; }
	if (icons && icons_count > 0) {
		for (int i = 0; i < icons_count; ++i)
			if (!icons[i].pixels || icons[i].width <= 0 || icons[i].height <= 0) { icons_count = 0; break; }
		if (icons_count) glfwSetWindowIcon(r->native_handle, icons_count, icons);
	}
	glfwSetFramebufferSizeCallback(r->native_handle, framebuffer_resize_callback);
	int mx, my;
	glfwGetMonitorPos(monitors[monitor], &mx, &my);
	glfwSetWindowPos(r->native_handle, mx + (vidmode->width / 2) - (r->dim.x / 2), my + (vidmode->height / 2) - (r->dim.y / 2));
	glfwSetWindowUserPointer(r->native_handle, &r->ud);
	if (full_screen) ig_window_set_fullscreen(r, true);

	return r;
}

void ig_window_input(ig_window* window) {
	glfwPollEvents();
}

void ig_window_set_fullscreen(ig_window* window, bool fullscreen) {
	if (window->fullscreen == fullscreen) return;
	if (fullscreen) {
		int x, y, width, height, count;
		glfwGetWindowPos(window->native_handle, &x, &y);
		glfwGetWindowSize(window->native_handle, &width, &height);
		GLFWmonitor** monitors = glfwGetMonitors(&count);
		GLFWmonitor* selected = NULL;
		long long best = -1;
		for (int i = 0; monitors && i < count; ++i) {
			int mx, my;
			const GLFWvidmode* mode = glfwGetVideoMode(monitors[i]);
			if (!mode) continue;
			glfwGetMonitorPos(monitors[i], &mx, &my);
			int left = x > mx ? x : mx, top = y > my ? y : my;
			int right = x + width < mx + mode->width ? x + width : mx + mode->width;
			int bottom = y + height < my + mode->height ? y + height : my + mode->height;
			long long area = right > left && bottom > top ? (long long)(right - left) * (bottom - top) : 0;
			if (area > best) { best = area; selected = monitors[i]; }
		}
		if (!selected) return;
		const GLFWvidmode* mode = glfwGetVideoMode(selected);
		int mx, my;
		glfwGetMonitorPos(selected, &mx, &my);
		window->was_maximized = glfwGetWindowAttrib(window->native_handle, GLFW_MAXIMIZED);
		if (window->was_maximized) {
			glfwRestoreWindow(window->native_handle);
			glfwGetWindowPos(window->native_handle, &x, &y);
			glfwGetWindowSize(window->native_handle, &width, &height);
		}
		window->last_pos = (ig_ivec2) { .x = x, .y = y };
		window->last_dim = (ig_ivec2) { .x = width, .y = height };
		window->fullscreen = true;
		glfwSetWindowAttrib(window->native_handle, GLFW_DECORATED, GLFW_FALSE);
		glfwSetWindowPos(window->native_handle, mx, my);
		glfwSetWindowSize(window->native_handle, mode->width, mode->height);
	} else {
		window->fullscreen = false;
		glfwSetWindowAttrib(window->native_handle, GLFW_DECORATED, GLFW_TRUE);
		glfwSetWindowPos(window->native_handle, window->last_pos.x, window->last_pos.y);
		glfwSetWindowSize(window->native_handle, window->last_dim.x, window->last_dim.y);
		if (window->was_maximized) glfwMaximizeWindow(window->native_handle);
	}
}

int ig_window_closed(ig_window* window) {
	return glfwWindowShouldClose(window->native_handle);
}

int ig_window_keyboard_key_down(ig_window* window, int key) {
	return glfwGetKey(window->native_handle, key) == GLFW_PRESS;
}

int ig_window_mouse_button_down(ig_window* window, int button) {
	return glfwGetMouseButton(window->native_handle, button);
}

void ig_window_destroy(ig_window* window) {
	glfwDestroyWindow(window->native_handle);
	glfwTerminate();
	free(window);
}
