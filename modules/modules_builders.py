"""Functions used to generate source files during build time"""

import os

import methods


def modules_enabled_builder(target, source, env):
    modules = sorted(source[0].read())
    with methods.generated_wrapper(str(target[0])) as file:
        file.write("// IWYU pragma: always_keep\n\n")
        for module in modules:
            file.write(f"#define MODULE_{module.upper()}_ENABLED\n")


def register_module_types_builder(target, source, env):
    modules = source[0].read()
    mod_inc = "\n".join([f'#include "{value}/register_types.h"' for value in modules.values()])

    def module_calls(prefix):
        calls = []
        for key in modules:
            call = f"{prefix}_{key}_module(p_level);"
            if key == "gdscript":
                call = f"if (p_enable_gdscript) {{\n\t\t{call}\n\t}}"
            calls.append(f"#ifdef MODULE_{key.upper()}_ENABLED\n\t{call}\n#endif")
        return "\n".join(calls)

    mod_init = module_calls("initialize")
    mod_uninit = module_calls("uninitialize")
    with methods.generated_wrapper(str(target[0])) as file:
        file.write(
            f"""\
#include "register_module_types.h"

#include "modules/modules_enabled.gen.h"

// IWYU pragma: begin_keep.
{mod_inc}
// IWYU pragma: end_keep.

void initialize_modules(ModuleInitializationLevel p_level, [[maybe_unused]] bool p_enable_gdscript) {{
{mod_init}
}}

void uninitialize_modules(ModuleInitializationLevel p_level, [[maybe_unused]] bool p_enable_gdscript) {{
{mod_uninit}
}}
"""
        )


def modules_tests_builder(target, source, env):
    headers = sorted([os.path.relpath(src.path, methods.base_folder).replace("\\", "/") for src in source])
    with methods.generated_wrapper(str(target[0])) as file:
        file.write("// IWYU pragma: begin_keep.\n")
        for header in headers:
            file.write(f'#include "{header}"\n')
        file.write("// IWYU pragma: end_keep.\n")
