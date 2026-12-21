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

#include "core/math/color.h"
#include "core/math/rect2.h"
#include "core/math/vector2i.h"
#include "core/os/keyboard.h"
#include "core/templates/rid.h"

class Input;
class MainLoop;
class ProjectSettings;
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
	Size2i size;
	Vector2 pointer;
	uint64_t rendered_frames = 0;
	bool close_requested = false;

	void rectangle(const Rect2 &p_bounds, const Color &p_color) const;
	bool is_key_pressed(Key p_key) const;
};

class NativeGraphicsApplication {
public:
	virtual void startup(GraphicsContext &p_context) = 0;
	virtual void update(GraphicsContext &p_context, double p_delta) = 0;
	virtual void render(const GraphicsContext &p_context) = 0;
	virtual void key_event(GraphicsContext &p_context, const KeyEvent &p_event) {}
	virtual void pointer_event(GraphicsContext &p_context, const PointerEvent &p_event) {}
	virtual void shutdown(GraphicsContext &p_context) = 0;
	virtual ~NativeGraphicsApplication() = default;
};

void configure_native_graphics(ProjectSettings &p_settings);
// The loop owns the application, which must be allocated using memnew.
MainLoop *create_graphics_loop(NativeGraphicsApplication *p_application);
MainLoop *create_native_graphics_loop();

} // namespace Forge
