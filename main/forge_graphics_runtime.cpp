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
#include "core/input/input.h"
#include "core/input/input_event.h"
#include "core/object/callable_mp.h"
#include "core/os/main_loop.h"
#include "core/os/os.h"
#include "servers/audio/audio_server.h"
#include "servers/audio/resources/audio_stream_wav.h"
#include "servers/display/display_server.h"
#include "servers/rendering/rendering_server.h"
#include "servers/rendering/resources/material.h"

#include "modules/modules_enabled.gen.h"
#ifndef PHYSICS_2D_DISABLED
#include "servers/physics_2d/physics_server_2d.h"
#endif
#ifndef PHYSICS_3D_DISABLED
#include "servers/physics_3d/physics_server_3d.h"
#endif

#ifndef NAVIGATION_2D_DISABLED
#include "servers/navigation_2d/navigation_mesh_source_geometry_data_2d.h"
#include "servers/navigation_2d/navigation_polygon.h"
#include "servers/navigation_2d/navigation_server_2d.h"
#endif
#ifndef NAVIGATION_3D_DISABLED
#include "servers/navigation_3d/navigation_mesh.h"
#include "servers/navigation_3d/navigation_mesh_source_geometry_data_3d.h"
#include "servers/navigation_3d/navigation_server_3d.h"
#endif

#if defined(FORGE_NATIVE_ONLY) && defined(MODULE_SVG_ENABLED) && (defined(MODULE_TEXT_SERVER_ADV_ENABLED) || defined(MODULE_TEXT_SERVER_FB_ENABLED))
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/resource_loader.h"
#include "core/io/resource_saver.h"
#include "main/forge_font.gen.h"
#include "servers/text/text_server.h"
#endif

#include <cstring>

namespace Forge {

void configure_native_graphics(ProjectSettings &p_settings, const NativeGraphicsApplicationSpec &p_application) {
	p_settings.set_setting("application/config/name", p_application.title);
	p_settings.set_setting("display/window/size/viewport_width", p_application.width);
	p_settings.set_setting("display/window/size/viewport_height", p_application.height);
	p_settings.set_setting("rendering/renderer/rendering_method", "gl_compatibility");
	p_settings.set_setting("debug/file_logging/enable_file_logging.pc", false);
}

void GraphicsContext::rectangle(const Rect2 &p_bounds, const Color &p_color) const {
	rendering.canvas_item_add_rect(canvas_item, p_bounds, p_color);
}

bool GraphicsContext::is_key_pressed(Key p_key) const {
	return input.is_key_pressed(p_key);
}

void GraphicsContext::request_exit(int p_exit_code) {
	if (p_exit_code != 0) {
		OS::get_singleton()->set_exit_code(p_exit_code);
	}
	close_requested = true;
}

class GraphicsLoop final : public MainLoop {
	NativeGraphicsApplication *const application;
	RenderingServer &rendering = *RenderingServer::get_singleton();
	DisplayServer &display = *DisplayServer::get_singleton();
	RID viewport;
	RID canvas;
	bool application_started = false;
	GraphicsContext context = { rendering, *Input::get_singleton(), RID(), AudioServer::get_singleton(),
#ifndef PHYSICS_2D_DISABLED
		PhysicsServer2D::get_singleton(),
#else
		nullptr,
#endif
#ifndef PHYSICS_3D_DISABLED
		PhysicsServer3D::get_singleton(),
#else
		nullptr,
#endif
#ifndef NAVIGATION_2D_DISABLED
		NavigationServer2D::get_singleton(),
#else
		nullptr,
#endif
#ifndef NAVIGATION_3D_DISABLED
		NavigationServer3D::get_singleton(),
#else
		nullptr,
#endif
		Size2i(), Vector2() };

	void window_event(int p_event) {
		if (p_event == DisplayServerEnums::WINDOW_EVENT_CLOSE_REQUEST) {
			context.request_exit();
		}
	}

	void input_event(const Ref<InputEvent> &p_event) {
		if (context.close_requested) {
			return;
		}
		const Ref<InputEventKey> key = p_event;
		if (key.is_valid()) {
			application->key_event(context, { key->get_keycode(), key->is_pressed(), key->is_echo() });
		}
		const Ref<InputEventMouse> mouse = p_event;
		if (mouse.is_valid()) {
			context.pointer = mouse->get_position();
			application->pointer_event(context, { context.pointer });
		}
	}

public:
	explicit GraphicsLoop(NativeGraphicsApplication *p_application) : application(p_application) {}
	~GraphicsLoop() override { memdelete(application); }

	void initialize() override {
		viewport = rendering.viewport_create();
		canvas = rendering.canvas_create();
		context.canvas_item = rendering.canvas_item_create();
		if (!viewport.is_valid() || !canvas.is_valid() || !context.canvas_item.is_valid()) {
			ERR_PRINT("Unable to allocate native graphics rendering handles.");
			context.request_exit(1);
			return;
		}
		context.size = display.window_get_size();
		rendering.viewport_set_size(viewport, context.size.x, context.size.y);
		rendering.viewport_set_disable_3d(viewport, true);
		rendering.viewport_attach_canvas(viewport, canvas);
		rendering.canvas_item_set_parent(context.canvas_item, canvas);
		rendering.viewport_attach_to_screen(viewport);
		rendering.viewport_set_update_mode(viewport, RSE::VIEWPORT_UPDATE_ALWAYS);
		rendering.viewport_set_active(viewport, true);
		display.window_set_title(GLOBAL_GET("application/config/name"));
		display.window_set_window_event_callback(callable_mp(this, &GraphicsLoop::window_event));
		display.window_set_input_event_callback(callable_mp(this, &GraphicsLoop::input_event));
		context.pointer = Vector2(context.size) / 2;
		application_started = true;
		const Error error = application->startup(context);
		if (error != OK) {
			ERR_PRINT(vformat("Native application startup failed with error %d.", error));
			context.request_exit(1);
		}
	}

	bool physics_process(double p_delta) override {
		if (!context.close_requested) {
			application->physics_update(context, p_delta);
		}
		return context.close_requested;
	}

	bool process(double p_delta) override {
		if (context.close_requested) {
			return true;
		}
		const Size2i size = display.window_get_size();
		if (size != context.size && size.x > 0 && size.y > 0) {
			context.size = size;
			rendering.viewport_set_size(viewport, size.x, size.y);
		}
		application->update(context, p_delta);
		if (context.close_requested) {
			return true;
		}
		rendering.canvas_item_clear(context.canvas_item);
		application->render(context);
		context.rendered_frames++;
		return false;
	}

	void finalize() override {
		display.window_set_input_event_callback(Callable());
		display.window_set_window_event_callback(Callable());
		if (application_started) {
			application->shutdown(context);
			rendering.viewport_remove_canvas(viewport, canvas);
		}
		if (context.canvas_item.is_valid()) {
			rendering.free_rid(context.canvas_item);
		}
		if (canvas.is_valid()) {
			rendering.free_rid(canvas);
		}
		if (viewport.is_valid()) {
			rendering.free_rid(viewport);
		}
	}
};

class GraphicsDemo final : public NativeGraphicsApplication {
	Vector2 marker;
	Ref<ShaderMaterial> material;

public:
	Error startup(GraphicsContext &p_context) override {
		marker = p_context.pointer;
		Ref<Shader> shader;
		shader.instantiate();
		shader->set_code("shader_type canvas_item; void fragment() { COLOR.rgb *= vec3(1.0, 0.95, 0.9); }");
		material.instantiate();
		material->set_shader(shader);
		p_context.rendering.canvas_item_set_material(p_context.canvas_item, material->get_rid());
		OS::get_singleton()->print("Caldrex Forge graphics: startup\n");
		return OK;
	}

	void update(GraphicsContext &p_context, double p_delta) override {
		marker = marker.lerp(p_context.pointer, MIN(1.0, p_delta * 8.0));
	}

	void render(const GraphicsContext &p_context) override {
		p_context.rectangle(Rect2(Vector2(), Vector2(p_context.size)), Color(0.05f, 0.07f, 0.1f));
		p_context.rectangle(Rect2(marker - Vector2(24, 24), Vector2(48, 48)), Color(1.0f, 0.55f, 0.16f));
	}

	void key_event(GraphicsContext &p_context, const KeyEvent &p_event) override {
		if (p_event.pressed && p_event.key == Key::ESCAPE) {
			p_context.request_exit();
		}
	}

	void shutdown(GraphicsContext &p_context) override {
		p_context.rendering.canvas_item_set_material(p_context.canvas_item, RID());
		material.unref();
		OS::get_singleton()->print("Caldrex Forge graphics: shutdown after %s frames\n", String::num_uint64(p_context.rendered_frames).utf8().get_data());
	}
};

MainLoop *create_graphics_loop(NativeGraphicsApplication *p_application) {
	ERR_FAIL_NULL_V(p_application, nullptr);
	return memnew(GraphicsLoop(p_application));
}

#if !defined(PHYSICS_2D_DISABLED) && !defined(PHYSICS_3D_DISABLED)
class PhysicsDemo final : public NativeGraphicsApplication {
	RID space_2d, shape_2d, body_2d;
	RID space_3d, shape_3d, body_3d;
	Vector2 position_2d = Vector2(80, 100);
	Vector3 position_3d;
	int steps = 0;

public:
	Error startup(GraphicsContext &p_context) override {
		PhysicsServer2D &physics_2d = *p_context.physics_2d;
		space_2d = physics_2d.space_create();
		ERR_FAIL_COND_V(!space_2d.is_valid(), ERR_CANT_CREATE);
		physics_2d.space_set_active(space_2d, true);
		shape_2d = physics_2d.circle_shape_create();
		ERR_FAIL_COND_V(!shape_2d.is_valid(), ERR_CANT_CREATE);
		physics_2d.shape_set_data(shape_2d, 12.0);
		body_2d = physics_2d.body_create();
		ERR_FAIL_COND_V(!body_2d.is_valid(), ERR_CANT_CREATE);
		physics_2d.body_set_mode(body_2d, PS2DE::BODY_MODE_RIGID);
		physics_2d.body_add_shape(body_2d, shape_2d);
		physics_2d.body_set_space(body_2d, space_2d);
		physics_2d.body_set_state(body_2d, PS2DE::BODY_STATE_TRANSFORM, Transform2D(0, position_2d));
		physics_2d.body_set_state(body_2d, PS2DE::BODY_STATE_LINEAR_VELOCITY, Vector2(120, 0));

		PhysicsServer3D &physics_3d = *p_context.physics_3d;
		space_3d = physics_3d.space_create();
		ERR_FAIL_COND_V(!space_3d.is_valid(), ERR_CANT_CREATE);
		physics_3d.space_set_active(space_3d, true);
		shape_3d = physics_3d.sphere_shape_create();
		ERR_FAIL_COND_V(!shape_3d.is_valid(), ERR_CANT_CREATE);
		physics_3d.shape_set_data(shape_3d, 0.5);
		body_3d = physics_3d.body_create();
		ERR_FAIL_COND_V(!body_3d.is_valid(), ERR_CANT_CREATE);
		physics_3d.body_set_mode(body_3d, PS3DE::BODY_MODE_RIGID);
		physics_3d.body_add_shape(body_3d, shape_3d);
		physics_3d.body_set_space(body_3d, space_3d);
		physics_3d.body_set_state(body_3d, PS3DE::BODY_STATE_TRANSFORM, Transform3D());
		physics_3d.body_set_state(body_3d, PS3DE::BODY_STATE_LINEAR_VELOCITY, Vector3(3, 0, 0));
		OS::get_singleton()->print("Caldrex Forge physics: startup\n");
		return OK;
	}

	void physics_update(GraphicsContext &p_context, double p_delta) override {
		const Transform2D transform_2d = p_context.physics_2d->body_get_state(body_2d, PS2DE::BODY_STATE_TRANSFORM);
		const Transform3D transform_3d = p_context.physics_3d->body_get_state(body_3d, PS3DE::BODY_STATE_TRANSFORM);
		position_2d = transform_2d.get_origin();
		position_3d = transform_3d.origin;
		steps++;
	}

	void update(GraphicsContext &p_context, double p_delta) override {}

	void render(const GraphicsContext &p_context) override {
		p_context.rectangle(Rect2(Vector2(), Vector2(p_context.size)), Color(0.05f, 0.07f, 0.1f));
		p_context.rectangle(Rect2(position_2d - Vector2(12, 12), Vector2(24, 24)), Color(1.0f, 0.55f, 0.16f));
		p_context.rectangle(Rect2(Vector2(80, 230) + Vector2(position_3d.x, position_3d.y) * 40, Vector2(24, 24)), Color(0.3f, 0.7f, 1.0f));
	}

	void shutdown(GraphicsContext &p_context) override {
		if (body_2d.is_valid()) {
			p_context.physics_2d->free_rid(body_2d);
		}
		if (shape_2d.is_valid()) {
			p_context.physics_2d->free_rid(shape_2d);
		}
		if (space_2d.is_valid()) {
			p_context.physics_2d->free_rid(space_2d);
		}
		if (body_3d.is_valid()) {
			p_context.physics_3d->free_rid(body_3d);
		}
		if (shape_3d.is_valid()) {
			p_context.physics_3d->free_rid(shape_3d);
		}
		if (space_3d.is_valid()) {
			p_context.physics_3d->free_rid(space_3d);
		}
		if (steps > 1 && position_2d.x > 80 && position_3d.x > 0) {
			OS::get_singleton()->print("Caldrex Forge physics: 2D and 3D bodies advanced\n");
		}
	}
};
#endif

#if !defined(NAVIGATION_2D_DISABLED) && !defined(NAVIGATION_3D_DISABLED)
class NavigationDemo final : public NativeGraphicsApplication {
	RID map_2d, region_2d;
	RID map_3d, region_3d;
	Vector<Vector2> path_2d;
	Vector<Vector3> path_3d;

public:
	Error startup(GraphicsContext &p_context) override {
		NavigationServer2D &navigation_2d = *p_context.navigation_2d;
		Ref<NavigationPolygon> polygon;
		polygon.instantiate();
		Ref<NavigationMeshSourceGeometryData2D> data_2d;
		data_2d.instantiate();
		polygon->add_outline(PackedVector2Array({ Vector2(20, 20), Vector2(300, 20), Vector2(300, 180), Vector2(20, 180) }));
		data_2d->add_obstruction_outline(PackedVector2Array({ Vector2(130, 60), Vector2(190, 60), Vector2(190, 140), Vector2(130, 140) }));
		navigation_2d.bake_from_source_geometry_data(polygon, data_2d);
		ERR_FAIL_COND_V(polygon->get_polygon_count() == 0, ERR_CANT_CREATE);
		map_2d = navigation_2d.map_create();
		ERR_FAIL_COND_V(!map_2d.is_valid(), ERR_CANT_CREATE);
		region_2d = navigation_2d.region_create();
		ERR_FAIL_COND_V(!region_2d.is_valid(), ERR_CANT_CREATE);
		navigation_2d.map_set_active(map_2d, true);
		navigation_2d.map_set_use_async_iterations(map_2d, false);
		navigation_2d.region_set_use_async_iterations(region_2d, false);
		navigation_2d.region_set_map(region_2d, map_2d);
		navigation_2d.region_set_navigation_polygon(region_2d, polygon);

		NavigationServer3D &navigation_3d = *p_context.navigation_3d;
		Ref<NavigationMesh> mesh;
		mesh.instantiate();
		Ref<NavigationMeshSourceGeometryData3D> data_3d;
		data_3d.instantiate();
		data_3d->add_faces(PackedVector3Array({ Vector3(-10, 0, -10), Vector3(10, 0, 10), Vector3(-10, 0, 10), Vector3(-10, 0, -10), Vector3(10, 0, -10), Vector3(10, 0, 10) }), Transform3D());
		navigation_3d.bake_from_source_geometry_data(mesh, data_3d);
		ERR_FAIL_COND_V(mesh->get_polygon_count() == 0, ERR_CANT_CREATE);
		map_3d = navigation_3d.map_create();
		ERR_FAIL_COND_V(!map_3d.is_valid(), ERR_CANT_CREATE);
		region_3d = navigation_3d.region_create();
		ERR_FAIL_COND_V(!region_3d.is_valid(), ERR_CANT_CREATE);
		navigation_3d.map_set_active(map_3d, true);
		navigation_3d.map_set_use_async_iterations(map_3d, false);
		navigation_3d.region_set_use_async_iterations(region_3d, false);
		navigation_3d.region_set_map(region_3d, map_3d);
		navigation_3d.region_set_navigation_mesh(region_3d, mesh);
		OS::get_singleton()->print("Caldrex Forge navigation: startup\n");
		return OK;
	}

	void update(GraphicsContext &p_context, double p_delta) override {
		if (p_context.navigation_2d->map_get_iteration_id(map_2d) && path_2d.is_empty()) {
			path_2d = p_context.navigation_2d->map_get_path(map_2d, Vector2(50, 100), Vector2(270, 100), true);
		}
		if (p_context.navigation_3d->map_get_iteration_id(map_3d) && path_3d.is_empty()) {
			path_3d = p_context.navigation_3d->map_get_path(map_3d, Vector3(-8, 0, -8), Vector3(8, 0, 8), true);
		}
	}

	void render(const GraphicsContext &p_context) override {
		p_context.rectangle(Rect2(Vector2(), Vector2(p_context.size)), Color(0.05f, 0.07f, 0.1f));
		p_context.rectangle(Rect2(Vector2(130, 60), Vector2(60, 80)), Color(0.4f, 0.2f, 0.15f));
		if (path_2d.size() > 1) {
			p_context.rendering.canvas_item_add_polyline(p_context.canvas_item, path_2d, Vector<Color>({ Color(1.0f, 0.55f, 0.16f) }), 3.0f);
		}
		for (const Vector3 &point : path_3d) {
			p_context.rectangle(Rect2(Vector2(160, 280) + Vector2(point.x, point.z) * 8, Vector2(8, 8)), Color(0.3f, 0.7f, 1.0f));
		}
	}

	void shutdown(GraphicsContext &p_context) override {
		if (region_2d.is_valid()) {
			p_context.navigation_2d->free_rid(region_2d);
		}
		if (map_2d.is_valid()) {
			p_context.navigation_2d->free_rid(map_2d);
		}
		if (region_3d.is_valid()) {
			p_context.navigation_3d->free_rid(region_3d);
		}
		if (map_3d.is_valid()) {
			p_context.navigation_3d->free_rid(map_3d);
		}
		if (path_2d.size() > 2 && path_3d.size() >= 2) {
			OS::get_singleton()->print("Caldrex Forge navigation: 2D and 3D paths found\n");
		}
	}
};
#endif

class AudioDemo final : public NativeGraphicsApplication {
	Vector<Vector2> waveform;
	bool mixed = false;

public:
	Error startup(GraphicsContext &p_context) override {
		Ref<AudioStreamWAV> stream;
		stream.instantiate();
		const int mix_rate = int(p_context.audio->get_mix_rate());
		ERR_FAIL_COND_V(mix_rate <= 0, ERR_CANT_CREATE);
		stream->set_mix_rate(mix_rate);
		stream->set_format(AudioStreamWAV::FORMAT_8_BITS);
		Vector<uint8_t> samples;
		samples.resize(4096);
		for (int i = 0; i < samples.size(); i++) {
			samples.write[i] = uint8_t(int8_t(Math::sin(double(i) * Math::TAU * 440.0 / mix_rate) * 100.0));
		}
		stream->set_data(samples);
		Ref<AudioStreamPlayback> playback = stream->instantiate_playback();
		ERR_FAIL_COND_V(playback.is_null(), ERR_CANT_CREATE);
		playback->start();
		AudioFrame frames[256];
		const int frame_count = playback->mix(frames, 1.0, 256);
		playback->stop();
		for (int i = 0; i < frame_count; i++) {
			waveform.push_back(Vector2(48 + i * 2, 200 + frames[i].left * 100));
			mixed |= Math::abs(frames[i].left) > 0.1f;
		}
		ERR_FAIL_COND_V(!mixed, ERR_INVALID_DATA);
		OS::get_singleton()->print("Caldrex Forge audio: startup\n");
		return OK;
	}

	void update(GraphicsContext &p_context, double p_delta) override {}

	void render(const GraphicsContext &p_context) override {
		p_context.rectangle(Rect2(Vector2(), Vector2(p_context.size)), Color(0.05f, 0.07f, 0.1f));
		if (waveform.size() > 1) {
			p_context.rendering.canvas_item_add_polyline(p_context.canvas_item, waveform, Vector<Color>({ Color(1.0f, 0.55f, 0.16f) }), 3.0f);
		}
	}

	void shutdown(GraphicsContext &p_context) override {
		if (mixed) {
			OS::get_singleton()->print("Caldrex Forge audio: waveform synthesized and mixed\n");
		}
	}
};

#if defined(FORGE_NATIVE_ONLY) && defined(MODULE_SVG_ENABLED) && (defined(MODULE_TEXT_SERVER_ADV_ENABLED) || defined(MODULE_TEXT_SERVER_FB_ENABLED))
class ResourcesDemo final : public NativeGraphicsApplication {
	Ref<TextServer> text;
	RID font;
	RID shaped;
	bool resources_verified = false;

public:
	Error startup(GraphicsContext &p_context) override {
		Ref<Image> image;
		image.instantiate();
		ERR_FAIL_COND_V(image->load_svg_from_string("<svg xmlns='http://www.w3.org/2000/svg' width='8' height='8'><rect width='8' height='8' fill='#ff8000'/></svg>") != OK, ERR_CANT_CREATE);
		Ref<Image> decoded;
		decoded.instantiate();
		ERR_FAIL_COND_V(decoded->load_png_from_buffer(image->save_png_to_buffer()) != OK || decoded->get_size() != Size2i(8, 8) || decoded->get_pixel(4, 4) != image->get_pixel(4, 4), ERR_CANT_CREATE);

		Ref<Shader> shader;
		shader.instantiate();
		shader->set_code("shader_type canvas_item; void fragment() { COLOR = vec4(1.0); }");
		Ref<ShaderMaterial> material;
		material.instantiate();
		material->set_shader(shader);
		String path;
		do {
			path = "user://forge-demo-" + Resource::generate_local_id() + ".res";
		} while (FileAccess::exists(path));
		const Error save_error = ResourceSaver::save(material, path);
		Ref<ShaderMaterial> loaded = save_error == OK ? ResourceLoader::load(path, "ShaderMaterial", ResourceFormatLoader::CACHE_MODE_IGNORE_DEEP) : Ref<Resource>();
		if (FileAccess::exists(path)) {
			ERR_FAIL_COND_V(DirAccess::remove_absolute(path) != OK, ERR_CANT_CREATE);
		}
		ERR_FAIL_COND_V(save_error != OK || loaded.is_null() || loaded->get_shader().is_null() || loaded->get_shader()->get_code() != shader->get_code() || loaded->get_shader()->get_local_id().is_empty(), ERR_CANT_CREATE);

		text = TextServerManager::get_singleton()->get_primary_interface();
		ERR_FAIL_COND_V(text.is_null(), ERR_CANT_CREATE);
		font = text->create_font();
		ERR_FAIL_COND_V(!font.is_valid(), ERR_CANT_CREATE);
		text->font_set_data_ptr(font, forge_font_data, sizeof(forge_font_data));
		shaped = text->create_shaped_text();
		ERR_FAIL_COND_V(!shaped.is_valid(), ERR_CANT_CREATE);
		TypedArray<RID> fonts;
		fonts.push_back(font);
		ERR_FAIL_COND_V(!text->shaped_text_add_string(shaped, "Caldrex Forge", fonts, 34) || text->shaped_text_get_width(shaped) <= 0, ERR_CANT_CREATE);
		resources_verified = true;
		OS::get_singleton()->print("Caldrex Forge resources: startup\n");
		return OK;
	}

	void update(GraphicsContext &p_context, double p_delta) override {}

	void render(const GraphicsContext &p_context) override {
		p_context.rectangle(Rect2(Vector2(), Vector2(p_context.size)), Color(0.05f, 0.07f, 0.1f));
		if (resources_verified) {
			text->shaped_text_draw(shaped, p_context.canvas_item, Vector2(40, 100), -1, -1, Color(1.0f, 0.55f, 0.16f));
		}
	}

	void shutdown(GraphicsContext &p_context) override {
		if (shaped.is_valid()) {
			text->free_rid(shaped);
		}
		if (font.is_valid()) {
			text->free_rid(font);
		}
		text.unref();
		if (resources_verified) {
			OS::get_singleton()->print("Caldrex Forge resources: image, binary resource and text verified\n");
		}
	}
};
#endif

const NativeGraphicsApplicationSpec *find_native_graphics_application(const char *p_name) {
	static const NativeGraphicsApplicationSpec applications[] = {
		{ "graphics-demo", "Caldrex Forge Native Graphics", 640, 400, NativeGraphicsCapability::NONE, []() -> NativeGraphicsApplication * { return memnew(GraphicsDemo); } },
#if !defined(PHYSICS_2D_DISABLED) && !defined(PHYSICS_3D_DISABLED)
		{ "physics-demo", "Caldrex Forge Native Physics", 640, 400, NativeGraphicsCapability::PHYSICS_2D | NativeGraphicsCapability::PHYSICS_3D, []() -> NativeGraphicsApplication * { return memnew(PhysicsDemo); } },
#endif
#if !defined(NAVIGATION_2D_DISABLED) && !defined(NAVIGATION_3D_DISABLED)
		{ "navigation-demo", "Caldrex Forge Native Navigation", 640, 400, NativeGraphicsCapability::NAVIGATION_2D | NativeGraphicsCapability::NAVIGATION_3D, []() -> NativeGraphicsApplication * { return memnew(NavigationDemo); } },
#endif
		{ "audio-demo", "Caldrex Forge Native Audio", 640, 400, NativeGraphicsCapability::AUDIO, []() -> NativeGraphicsApplication * { return memnew(AudioDemo); } },
#if defined(FORGE_NATIVE_ONLY) && defined(MODULE_SVG_ENABLED) && (defined(MODULE_TEXT_SERVER_ADV_ENABLED) || defined(MODULE_TEXT_SERVER_FB_ENABLED))
		{ "resources-demo", "Caldrex Forge Native Resources", 640, 400, NativeGraphicsCapability::NONE, []() -> NativeGraphicsApplication * { return memnew(ResourcesDemo); } },
#endif
	};
	for (const NativeGraphicsApplicationSpec &application : applications) {
		if (std::strcmp(p_name, application.name) == 0) {
			return &application;
		}
	}
	return nullptr;
}

MainLoop *create_native_graphics_loop(const NativeGraphicsApplicationSpec &p_application) {
	return create_graphics_loop(p_application.create());
}

} // namespace Forge
