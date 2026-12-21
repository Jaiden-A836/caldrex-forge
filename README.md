# Caldrex Forge

Caldrex Forge is a code-first, general-purpose application engine derived from Godot. Its native runtime targets macOS, Linux and Windows, with explicit application entry points for command-line programs and graphical applications.

## Development

See [Caldrex Forge development](CALDREX_DEVELOPMENT.md) for the current build commands, runtime demonstrations, baseline results and implementation status.

A desktop build without an explicit target defaults to the standalone native runtime. `forge_native_only=yes` can also be used with an explicit template target and `tests=no`. Explicit editor and legacy template targets remain available for regression testing. Run the built executable with `--help` to list native applications.

## License and upstream

Caldrex Forge is based on [Godot Engine](https://github.com/godotengine/godot), licensed under the [MIT license](LICENSE.txt). Original authors and contributors are credited in [AUTHORS.md](AUTHORS.md). The upstream [documentation](https://docs.godotengine.org/en/latest/) remains a reference for inherited engine systems.
