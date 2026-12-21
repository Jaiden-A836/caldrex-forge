/**************************************************************************/
/*  forge_graphics_runtime.cpp                                            */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "forge_graphics_runtime.h"

#include "core/config/project_settings.h"
#include "core/input/input_event.h"
#include "core/object/callable_mp.h"
#include "core/os/main_loop.h"
#include "core/os/os.h"
#include "servers/display/display_server.h"
#include "servers/rendering/rendering_server.h"
#include "servers/rendering/resources/material.h"

namespace Forge {

void configure_native_graphics(ProjectSettings &p_settings) {
	p_settings.set_setting("application/config/name", "Caldrex Forge Native Graphics");
	p_settings.set_setting("display/window/size/viewport_width", 640);
	p_settings.set_setting("display/window/size/viewport_height", 400);
	p_settings.set_setting("rendering/renderer/rendering_method", "gl_compatibility");
	p_settings.set_setting("debug/file_logging/enable_file_logging.pc", false);
}

struct KeyEvent {
	Key key;
	bool pressed;
};

struct PointerEvent {
	Vector2 position;
};

struct GraphicsContext {
	RenderingServer &rendering;
	RID canvas_item;
	Size2i size;
	Vector2 pointer;
	Vector2 marker;
	Ref<ShaderMaterial> material;
	uint64_t rendered_frames = 0;
	bool close_requested = false;

	void rectangle(const Rect2 &p_bounds, const Color &p_color) const {
		rendering.canvas_item_add_rect(canvas_item, p_bounds, p_color);
	}
};

struct NativeGraphicsApplication {
	void (&startup)(GraphicsContext &);
	void (&update)(GraphicsContext &, double);
	void (&render)(const GraphicsContext &);
	void (&key_event)(GraphicsContext &, const KeyEvent &);
	void (&pointer_event)(GraphicsContext &, const PointerEvent &);
	void (&shutdown)(GraphicsContext &);
};

class GraphicsLoop final : public MainLoop {
	const NativeGraphicsApplication application;
	RenderingServer &rendering = *RenderingServer::get_singleton();
	DisplayServer &display = *DisplayServer::get_singleton();
	RID viewport;
	RID canvas;
	GraphicsContext context = { rendering, RID(), Size2i(), Vector2(), Vector2(), Ref<ShaderMaterial>() };

	void window_event(int p_event) {
		if (p_event == DisplayServerEnums::WINDOW_EVENT_CLOSE_REQUEST) {
			context.close_requested = true;
		}
	}

	void input_event(const Ref<InputEvent> &p_event) {
		const Ref<InputEventKey> key = p_event;
		if (key.is_valid()) {
			application.key_event(context, { key->get_keycode(), key->is_pressed() });
		}
		const Ref<InputEventMouse> mouse = p_event;
		if (mouse.is_valid()) {
			application.pointer_event(context, { mouse->get_position() });
		}
	}

public:
	explicit GraphicsLoop(const NativeGraphicsApplication &p_application) : application(p_application) {}

	void initialize() override {
		viewport = rendering.viewport_create();
		canvas = rendering.canvas_create();
		context.canvas_item = rendering.canvas_item_create();
		context.size = display.window_get_size();
		rendering.viewport_set_size(viewport, context.size.x, context.size.y);
		rendering.viewport_set_disable_3d(viewport, true);
		rendering.viewport_attach_canvas(viewport, canvas);
		rendering.canvas_item_set_parent(context.canvas_item, canvas);
		rendering.viewport_attach_to_screen(viewport);
		rendering.viewport_set_update_mode(viewport, RSE::VIEWPORT_UPDATE_ALWAYS);
		rendering.viewport_set_active(viewport, true);
		display.window_set_title("Caldrex Forge Native Graphics");
		display.window_set_window_event_callback(callable_mp(this, &GraphicsLoop::window_event));
		display.window_set_input_event_callback(callable_mp(this, &GraphicsLoop::input_event));
		context.pointer = Vector2(context.size) / 2;
		application.startup(context);
	}

	bool process(double p_delta) override {
		const Size2i size = display.window_get_size();
		if (size != context.size && size.x > 0 && size.y > 0) {
			context.size = size;
			rendering.viewport_set_size(viewport, size.x, size.y);
		}
		application.update(context, p_delta);
		if (context.close_requested) {
			return true;
		}
		rendering.canvas_item_clear(context.canvas_item);
		application.render(context);
		context.rendered_frames++;
		return false;
	}

	void finalize() override {
		display.window_set_input_event_callback(Callable());
		display.window_set_window_event_callback(Callable());
		application.shutdown(context);
		rendering.free_rid(context.canvas_item);
		rendering.viewport_remove_canvas(viewport, canvas);
		rendering.free_rid(canvas);
		rendering.free_rid(viewport);
	}
};

static void startup(GraphicsContext &p_context) {
	p_context.marker = p_context.pointer;
	Ref<Shader> shader;
	shader.instantiate();
	shader->set_code("shader_type canvas_item; void fragment() { COLOR.rgb *= vec3(1.0, 0.95, 0.9); }");
	p_context.material.instantiate();
	p_context.material->set_shader(shader);
	p_context.rendering.canvas_item_set_material(p_context.canvas_item, p_context.material->get_rid());
	OS::get_singleton()->print("Caldrex Forge graphics: startup\n");
}

static void update(GraphicsContext &p_context, double p_delta) {
	p_context.marker = p_context.marker.lerp(p_context.pointer, MIN(1.0, p_delta * 8.0));
}

static void render(const GraphicsContext &p_context) {
	p_context.rectangle(Rect2(Vector2(), Vector2(p_context.size)), Color(0.05f, 0.07f, 0.1f));
	p_context.rectangle(Rect2(p_context.marker - Vector2(24, 24), Vector2(48, 48)), Color(1.0f, 0.55f, 0.16f));
}

static void key_event(GraphicsContext &p_context, const KeyEvent &p_event) {
	if (p_event.pressed && p_event.key == Key::ESCAPE) {
		p_context.close_requested = true;
	}
}

static void pointer_event(GraphicsContext &p_context, const PointerEvent &p_event) {
	p_context.pointer = p_event.position;
}

static void shutdown(GraphicsContext &p_context) {
	p_context.rendering.canvas_item_set_material(p_context.canvas_item, RID());
	p_context.material.unref();
	OS::get_singleton()->print("Caldrex Forge graphics: shutdown after %s frames\n", String::num_uint64(p_context.rendered_frames).utf8().get_data());
}

MainLoop *create_native_graphics_loop() {
	const NativeGraphicsApplication application = { startup, update, render, key_event, pointer_event, shutdown };
	return memnew(GraphicsLoop(application));
}

} // namespace Forge
