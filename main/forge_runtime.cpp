/**************************************************************************/
/*  forge_runtime.cpp                                                     */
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

#include "forge_runtime.h"

#include "forge_graphics_runtime.h"

#include <cstdio>
#include <cstring>

namespace Forge {

bool Terminal::write_line(const String &p_message) const {
	const CharString encoded = p_message.utf8();
	const size_t length = encoded.length();
	return std::fwrite(encoded.get_data(), 1, length, stdout) == length && std::fputc('\n', stdout) != EOF && std::fflush(stdout) == 0;
}

int run_cli(const NativeCliApplication &p_application, const Vector<String> &p_arguments) {
	const Terminal terminal;
	const CliContext context = { p_arguments, p_application.terminal_enabled ? &terminal : nullptr };
	return p_application.entry(context);
}

// A native entry point exercises the runtime until Stelox applications can be compiled.
static int count_words(const CliContext &p_context) {
	uint64_t words = 0;
	for (const String &argument : p_context.arguments) {
		words += argument.split_spaces().size();
	}
	return p_context.terminal->write_line(String::num_uint64(words)) ? 0 : 1;
}

bool try_run_native_cli(int p_argc, char *p_argv[], int &r_exit_code) {
	if (p_argc < 2 || std::strcmp(p_argv[1], "--forge-run") != 0) {
		return false;
	}

	if (p_argc >= 3 && find_native_graphics_application(p_argv[2]) != nullptr) {
		return false;
	}

	const NativeCliApplication application = { "word-count", true, count_words };
	if (p_argc < 3 || std::strcmp(p_argv[2], application.name) != 0) {
		std::fputs("Usage: --forge-run <application> [arguments]. See --help for available applications.\n", stderr);
		r_exit_code = 2;
		return true;
	}

	Vector<String> arguments;
	for (int i = 3; i < p_argc; i++) {
		String argument;
		if (argument.append_utf8(p_argv[i]) != OK) {
			std::fputs("Caldrex Forge: invalid UTF-8 argument\n", stderr);
			r_exit_code = 2;
			return true;
		}
		arguments.push_back(argument);
	}
	r_exit_code = run_cli(application, arguments);
	return true;
}

} // namespace Forge
