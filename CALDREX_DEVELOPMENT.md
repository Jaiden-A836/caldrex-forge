# Caldrex Forge development

## Foundation

The original engine is Godot 4.9-dev, revision `4e91a806c8bd3b28659ab27f64f79a7e8697b58c`. This is the merge commit from upstream pull request 125954. The fork was clean when cloned on 2026-12-20 and was 93 commits behind upstream master, with zero fork-only commits.

The first supported platforms are macOS, Linux and Windows. Projects will declare their required capabilities explicitly, with sensible defaults. The first native runtime demonstration will be a CLI application that exits, followed by a graphical application with engine-managed callbacks.

## Baseline verification

Apple Silicon, macOS 15.7.9, Apple Clang 17, SDK 15.5, Python 3.14.0, SCons 4.11.1.

```sh
python3 -m pip install --target .ai/tmp/scons --no-cache-dir scons==4.11.1
PYTHONPATH=.ai/tmp/scons python3 .ai/tmp/scons/bin/scons platform=macos arch=arm64 target=template_debug tests=yes optimize=none debug_symbols=no vulkan=no metal=no angle=no accesskit=no scu_build=yes -j4
```

- Build completed successfully in 2 minutes 43 seconds. The executable reported `4.9.dev.custom_build.4e91a806c`.
- The headless original-engine smoke project created a child Node, generated and checked an image, allocated and freed a physics space, and exited with status zero. It printed `BASELINE_OK scene, image, physics, GDScript` without errors on the final run.
- In the isolated local test environment, 1,428 of 1,437 executed cases passed, with 9 failures and 3 skipped cases. 464,442 of 464,488 assertions passed. The test runner requires a writable cache and an absolute user-data path. Keeping the cache in project scratch required an environment without `HOME`, which failed the OS path and environment tests and affected several file-dependent tests. The remaining local failures are recorded in `.ai/tmp/baseline-tests-absolute.log` and are not established engine defects.
- The exact source revision passed upstream build and test jobs across macOS, Linux and Windows, including several Linux sanitizer configurations. The local machine directly executed only macOS. Upstream run: https://github.com/godotengine/godot/actions/runs/49834680586
- Vulkan, Metal, ANGLE and AccessKit were disabled for the local baseline; their behavior was not locally exercised. No upstream implementation defects were established by these checks.

## Transformation approach

`main/main.cpp` owns engine initialization, scene registration, startup, frame coordination and shutdown. The platform entry points own process startup and OS event-loop integration. Create a shared runtime entry before scene-based initialization for one-shot CLI applications. Extend that runtime with explicit capability initialization and lifecycle callbacks for graphical applications.

Separate reusable resource implementations from the scene layer before removing scene registration. Resource loading currently registers texture, shader and text resource loaders alongside scene types. Audio servers depend directly on audio-stream resources and scene string names. Rendering, navigation, display and platform internals also import scene-layer headers. These dependencies need to be migrated to engine capabilities and data types with explicit ownership and shutdown ordering.

Replace project startup, resource references, and autoload registration with code-driven project configuration. Remove the scene dependencies from modules and tools incrementally, using retained core and server tests to protect behavior. Remove scene classes and scene compilation only after their consumers have working replacements. Temporary native application examples will establish the runtime interface before Stelox compilation and binding work begins.

Validate CLI behavior and graphical lifecycle on all three desktop platforms before claiming cross-platform runtime support. Retain the passing upstream baseline as a comparison for regressions and conduct the next design review after the first meaningful native application run.

## Native runtime demonstrations

The first runtime entry is `--forge-run word-count`. It dispatches a native application with explicitly configured terminal access and typed arguments, using the existing core string implementation. It exits directly without initializing the window, audio, physics or scene systems.

```sh
bin/caldrex-forge.macos.template_debug.arm64 --forge-run word-count "Caldrex Forge" "native CLI"
```

The command prints `4` and returns exit status zero. Missing or unknown entries produce usage diagnostics and return status two.

The graphical example uses explicit startup, update, rendering and shutdown functions, plus typed keyboard and pointer events. The engine coordinates frames and owns the rendering viewport, canvas and canvas item. The application draws through the runtime context and exits when Escape is pressed or its window closes. Pointer state is available in the application context.

The graphical example declares its native startup configuration in code. Run `--forge-run graphics-demo` from an empty application directory. Both editor and template builds can start the example directly without requiring a project file or copying the executable.

```sh
python3 tests/forge_native_runtime.py bin/caldrex-forge.macos.template_debug.arm64
```

The macOS headless test verified eight CLI behaviors and a five-frame graphical lifecycle ending in `Caldrex Forge graphics: shutdown after 5 frames`. The original scene smoke test also passed after the CLI change. A visible graphical window and real input have not been verified locally. The desktop editor CI jobs now run the native runtime tests. The graphical path now initializes retained subsystems without registering SceneTree, Node, PackedScene, GDScript, or editor classes. It still links the original engine and uses some legacy initialization infrastructure. Removal of the remaining scene dependencies is ongoing.

## Desktop CI verification

The first development-branch CI run completed on macOS and Windows, with native runtime tests passing on those platforms and two Linux sanitizer configurations. Linux ThreadSanitizer found a lock-order issue in SDL/DBus joystick initialization. Native keyboard and pointer applications now omit joystick initialization. A separate Linux Mono build exhausted the shell argument limit when archiving godot-cpp object files due to the longer fork checkout path. The CI action now builds the external library from a shorter runner-managed path. Both fixes require confirmation on the next cross-platform run.

The subsequent desktop CI run (50696842680) completed with one failing job, Linux Editor with Mono. The external godot-cpp build completed, and the windowed Xvfb smoke reached the graphics runtime. Its test rejected the graphics driver warning about unsupported V-Sync. The windowed test now permits only that specific X11 diagnostic. Other standard error output remains a failure.

Core resource ownership, binary resource serialization, audio streams, shader includes, basic texture resources and 2D navigation source geometry have been separated from scene registration. The resumed macOS template build passed the native CLI and five-frame graphics smoke, 19 navigation tests (219 assertions), four resource tests (2,698 assertions), and the original scene and audio smoke projects. The broader resource test selection reproduced the baseline GDScript cache failure. The remaining scene-based navigation, material, mesh, editor and startup dependencies still require removal.

## Standalone native runtime build

The `forge_native_only` SCons option builds a desktop template without the scene library or scripting modules. The ASTC codec and GLSL compiler remain available to the graphics drivers. The native runtime retains graphics, input, audio, physics, navigation, text, image codecs, resource serialization, TLS and other scene-independent libraries. XR is disabled for this profile pending its scene integration migration. The ordinary template remains available for transitional regression testing. Shader, material, mesh and navigation geometry resources now live in their respective engine servers. Scene geometry parsing bindings are installed only in the legacy runtime.

```sh
PYTHONPATH=.ai/tmp/scons python3 .ai/tmp/scons/bin/scons platform=macos arch=arm64 target=template_debug forge_native_only=yes tests=no dev_mode=yes optimize=none debug_symbols=no vulkan=no metal=no angle=no accesskit=no scu_build=yes extra_suffix=forge_native -j4
python3 tests/forge_native_runtime.py bin/caldrex-forge.macos.template_debug.arm64.forge_native
```

The Apple Silicon build passed with compiler warnings treated as errors. The native-only link archives contain no defined `Node`, `SceneTree`, `PackedScene` or `GDScript` class symbols. The executable passed the CLI and graphical lifecycle smoke. The graphical example now creates a shader and material in its startup callback and releases them upon shutdown. The ordinary template also passed the native runtime smoke, 40 navigation tests, nine shader preprocessing tests and four resource tests. A full macOS editor build passed and ran the same tests plus three ArrayMesh tests, for 56 passing targeted cases. Desktop CI now includes a native-only template job on macOS, Linux and Windows, with a Linux Xvfb run.

The earlier desktop CI identified a stale editor resource ownership call and an audio codec linked from the scene library. The call now uses the resource owner API, and the QOA codec builds with the audio resources. The core `NodePath` variant and the transitional legacy sources still require removal. The standalone profile establishes the path to a scene-independent runtime while that work proceeds.

## Native runtime identity and architecture

Desktop executable names, generated engine version metadata, user-data directories, and desktop application metadata use Caldrex Forge. The upstream version numbers and contributor credits preserve the foundation's provenance. The native-only command help presents the native application entry points.

The native-only build now excludes the NodePath implementation and conversion bindings, autoload declarations, scene-group caches, and scene startup settings. Legacy NodePath numeric serialization identifiers are reserved so other Variant identifiers retain their existing encoding. Native decoding rejects the legacy identifier. The original editor and ordinary template remain available as the comparison baseline during migration.

`NativeGraphicsApplication` and `GraphicsContext` expose the application lifecycle to native code. The runtime owns frame coordination and rendering handles. Applications own their own data, may handle typed key and pointer events, and can poll key state. A close request stops updates and rendering before shutdown.

The standalone macOS build and five-frame smoke test passed with no legacy scene architecture class or autoload symbols in the native build archives. Desktop CI run 50731205303 exposed an ANGLE link dependency on ASTC and an MSVC warning in a shader compiler switch with no enabled cases. The scene-independent ASTC and GLSL compiler modules are retained, and the unsupported shader-language path no longer relies on a switch with an empty case list. Cross-platform confirmation requires the next CI run.

## Code-first runtime demonstrations

A desktop build without an explicit target selects the standalone native runtime. Explicit editor builds remain available to exercise the inherited regression suite. The native runtime does not link the original scene library or any GDScript module, and it does not expose NodePath, autoload declarations, scene-group caches or scene-local resource management. Binary resources use explicit local resource identifiers and retain their existing serialized identifier layout.

The application specification declares the title, dimensions, factory function and required capabilities. The runtime manages input, frame scheduling, fixed-timestep physics and navigation, initialization and orderly cleanup. Startup functions return an engine error, and shutdown releases partially initialized resources as well as resources from successful runs.

The executable exposes the following native demonstrations through `--forge-run`.

| Application | Behavior |
| --- | --- |
| `word-count` | One-shot terminal application with typed arguments and process exit status. |
| `graphics-demo` | Shader material, pointer input, rectangle drawing and graphical lifecycle. |
| `physics-demo` | Explicit 2D and 3D physics spaces, shapes, rigid bodies and fixed-timestep simulation. |
| `navigation-demo` | Procedural geometry, mesh baking and 2D/3D path queries. |
| `audio-demo` | Generated PCM audio mixed into an in-memory buffer and visualized without device playback. |
| `resources-demo` | SVG and PNG image processing, binary shader material serialization, embedded font shaping and text rendering. |

```sh
python3 tests/forge_native_runtime.py bin/caldrex-forge.macos.template_debug.arm64 --native-only
```

All six demonstrations passed locally using the standalone macOS build. The native-only archive inspection found no defined Node, SceneTree, PackedScene, NodePath, GDScript or autoload symbols. The desktop identity includes an original geometric amber mark, wordmark, boot splash, editor icons, Windows icons, macOS icons and Linux application metadata.

Desktop CI run 50736724803 passed all native-only matrix entries and all other jobs except the Linux Mono editor documentation check. That check exposed changed inferred texture defaults following the resource extraction. All 20 generated documentation corrections were verified against local `--doctool` output. The expanded capability matrix requires a fresh CI run.

The complete macOS editor regression suite passed with an isolated, writable application data and cache environment and the original source fixtures. All 1,465 test cases and 530,259 assertions passed. The earlier nine local failures were caused by the test environment.
