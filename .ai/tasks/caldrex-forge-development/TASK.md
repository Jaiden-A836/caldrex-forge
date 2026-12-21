# Caldrex Forge development

<!-- Rendered from task.json. Change it with `dotfiles ai task`, not by editing this file. -->

Status: active · started 2026-12-20 13:56 · updated 2026-12-21 03:31

## Goal

Transform the verified Godot foundation into a cross-platform code-first engine, implement Stelox, and validate the integrated ecosystem in roadmap order.

## Steps

1. [x] Inspect designs and verify the unmodified baseline on macOS, Linux and Windows
2. [x] Establish code-first runtime and demonstrate a CLI application
3. [~] Implement graphical lifecycle and verify removal of scene architecture
4. [ ] Stabilize engine APIs and review the runtime demonstration with the user
5. [ ] Implement and test Stelox, then replace GDScript
6. [ ] Verify typed bidirectional Stelox and engine communication
7. [ ] Integrate optional Blaze and Standard Terminal workflows
8. [ ] Verify cross-platform regressions and integrate with dotfiles-dev

## Decisions

- 2026-12-20 13:56 Targets: macOS, Linux and Windows from the first milestone. Capabilities are declared explicitly with sensible defaults. First demonstration: a CLI application that exits, followed by a graphical application with engine-managed callbacks.
- 2026-12-20 13:58 Original baseline: exact upstream revision passed CI across macOS, Linux and Windows. Native macOS build and scene/resource/physics smoke passed. Isolated local unit tests reported 1428 passing, 9 failing, 3 skipped; file/environment failures are documented in CALDREX_DEVELOPMENT.md.
- 2026-12-20 14:04 Second design review: native graphical applications use explicit lifecycle functions for startup, update, rendering and shutdown, with typed input events and optional polling.
- 2026-12-20 17:14 Development CI 50673813935: desktop runtime passed on macOS, Windows and two Linux sanitizer builds. Fixed SDL/DBus joystick initialization for keyboard-only native graphics and shortened external godot-cpp archive path. Native graphical startup now bypasses legacy project file loading, scene/editor registration and GDScript registration. Local macOS native and original scene smoke checks passed. Next CI also runs a windowed Linux rendering smoke under Xvfb.
- 2026-12-20 22:40 Native-only desktop template builds without the scene library or modules; macOS dev-mode native CLI and graphical lifecycle smoke passed. Retained shader, material, mesh, navigation geometry and polygon shape resources extracted. Native link archives have no defined Node, SceneTree, PackedScene or GDScript class symbols; NodePath and legacy source remain. New desktop CI matrix validates native-only profile. Keep graphical lifecycle and scene removal step active until remaining dependencies and cross-platform results are verified.

## Handoff

- Done: 2 of 8 steps.
- Next: step 3, Implement graphical lifecycle and verify removal of scene architecture

## Log

- 2026-12-20 17:05 prompt: continue from where you've left off
- 2026-12-20 17:48 prompt: <send_user_message_question_reply> [{"answer":"Yes, commit and push","question":"The local native tests and original scene regression passed
- 2026-12-20 22:13 prompt: continue from where you've left off (designs and ideas are in ../_CALDREX_FORGE_DESIGNS)
- 2026-12-20 22:16 prompt: <send_user_message_question_reply> [{"answer":"Yes, commit and push","question":"The resumed local build, navigation tests, and legacy runti
- 2026-12-20 22:22 prompt: PERFECT! continue to comeplte all tasks
- 2026-12-20 22:22 prompt: PERFECT! go ahead and continue
- 2026-12-20 22:37 prompt: <send_user_message_question_reply> [{"answer":"Yes, commit and push","question":"The native-only executable now builds without linking scene
- 2026-12-20 22:57 prompt: GREAT JOB! ok now you may continue. do this: ceomptel all tasks before Stelox implmentation... once you are done with all those other tasks,
- 2026-12-20 23:07 prompt: <send_user_message_question_reply> [{"answer":"Yes, commit and push","question":"The native runtime now builds without Node, SceneTree, Pack
- 2026-12-21 03:19 prompt: Continue from where you've left off
- 2026-12-21 03:31 prompt: <send_user_message_question_reply> [{"answer":"Yes, commit and push","question":"The expanded native runtime and new branding pass the local
