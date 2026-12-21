/**************************************************************************/
/*  forge_graphics_runtime.h                                              */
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

#pragma once

#include "core/error/error_list.h"
#include "core/math/color.h"
#include "core/math/rect2.h"
#include "core/math/vector2i.h"
#include "core/os/keyboard.h"
#include "core/templates/rid.h"

class AudioServer;
class Input;
class MainLoop;
class ProjectSettings;
class PhysicsServer2D;
class PhysicsServer3D;
class NavigationServer2D;
class NavigationServer3D;
class RenderingServer;

namespace Forge {

struct KeyEvent {
	Key key;
	bool pressed;
	bool repeated;
};

struct PointerEvent {
	Vector2 position;
};

struct GraphicsContext {
	RenderingServer &rendering;
	Input &input;
	RID canvas_item;
	AudioServer *audio;
	PhysicsServer2D *physics_2d;
	PhysicsServer3D *physics_3d;
	NavigationServer2D *navigation_2d;
	NavigationServer3D *navigation_3d;
	Size2i size;
	Vector2 pointer;
	uint64_t rendered_frames = 0;
	bool close_requested = false;

	void rectangle(const Rect2 &p_bounds, const Color &p_color) const;
	bool is_key_pressed(Key p_key) const;
	void request_exit(int p_exit_code = 0);
};

class NativeGraphicsApplication {
public:
	// Shutdown is called even if startup fails, so partial resources can be released.
	virtual Error startup(GraphicsContext &p_context) = 0;
	virtual void update(GraphicsContext &p_context, double p_delta) = 0;
	virtual void physics_update(GraphicsContext &p_context, double p_delta) {}
	virtual void render(const GraphicsContext &p_context) = 0;
	virtual void key_event(GraphicsContext &p_context, const KeyEvent &p_event) {}
	virtual void pointer_event(GraphicsContext &p_context, const PointerEvent &p_event) {}
	virtual void shutdown(GraphicsContext &p_context) = 0;
	virtual ~NativeGraphicsApplication() = default;
};

enum NativeGraphicsCapability : uint32_t {
	NONE = 0,
	AUDIO = 1 << 0,
	PHYSICS_2D = 1 << 1,
	PHYSICS_3D = 1 << 2,
	NAVIGATION_2D = 1 << 3,
	NAVIGATION_3D = 1 << 4,
};

struct NativeGraphicsApplicationSpec {
	const char *name;
	const char *title;
	int width;
	int height;
	uint32_t capabilities;
	NativeGraphicsApplication *(*create)();

	bool has_capability(NativeGraphicsCapability p_capability) const { return (capabilities & p_capability) != 0; }
};

const NativeGraphicsApplicationSpec *find_native_graphics_application(const char *p_name);
void configure_native_graphics(ProjectSettings &p_settings, const NativeGraphicsApplicationSpec &p_application);
// The loop owns the application, which must be allocated using memnew.
MainLoop *create_graphics_loop(NativeGraphicsApplication *p_application);
MainLoop *create_native_graphics_loop(const NativeGraphicsApplicationSpec &p_application);

} // namespace Forge
