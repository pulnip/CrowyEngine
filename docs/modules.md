# Modules

What each module under `Engine/` owns, where to start reading it, and where
the things a change usually touches live. Paths below are under `Engine/`.

A module is `Engine/<Name>/`, declared by `crowy_declare_module`
(`cmake/util.cmake`) as `Crowy::<Name>`.
- `Public/` is on every dependent's include path, so a header is included
  by its bare name (`"StringUtil.hpp"`). `Private/` is the module's own; a
  few modules also export it as `Crowy::<Name>::Private`
  (`crowy_declare_private_interface`) for a test that needs it.
- `Test/` builds the module's `unit` binary, `Crowy<Name>Test`.
- `Sample/`, `Spike/` and `Check/` hold executables and sample libraries.
  A sample library is `Crowy::Sample<Name>`, declared by
  `crowy_declare_sample_library` (`cmake/sample.cmake`). All of them are
  built only with `CROWY_ENABLE_TEST`.
- `Shader/` holds the module's own Slang files; `Engine/Shader` is the
  shared root.

What a module links is the `PUBLIC` and `PRIVATE` lists in its
`CMakeLists.txt`; this file does not copy them.

## The modules

| Module | Owns | Start at | Samples and tests |
|---|---|---|---|
| `Core` | the type aliases, asserts, math and geometry, containers and handles, text, path, file and range helpers, `FixedTickClock` | `Primitives.hpp` (`u32`, `Str`, ...), `Assert.hpp` (`CROWY_ASSERT`), `StringUtil.hpp`, `PathUtil.hpp`, `FileUtil.hpp`, `RangeUtil.hpp`, `LinearAlgebra.hpp` | Test |
| `Log` | log levels, categories and sinks | `Log.hpp` | |
| `Platform` | the window, the loop (`OS` runs a `MainLoop` and owns the `FrameClock`: time, the hold gate, the frame number, the quit request, the fixed step of a counted run), `Main<T>`, input, the command line and runtime flags, the frame profiler; `Entry/D3D12Exports.cpp` is compiled into each windowed executable, since the Agility SDK loader reads the exports from the executable itself | `OS.hpp`, `MainLoop.hpp`, `Main.hpp`, `FrameClock.hpp`, `RuntimeConfig.hpp`, `InputProvider.hpp` | Test |
| `Reflection` | registered types and their properties, property paths and writes | `ClassRegistry.hpp` (`CROWY_STRUCT`), `PropertyTarget.hpp` | Test |
| `Serialization` | the DOM and JSON | `DOM.hpp`, `JsonLoader.hpp` | Test |
| `Remote` | the debug command port, HTTP/JSON on 127.0.0.1, its reflection verbs and `CROWY_COMMAND_PORT` (`commandPortConfigFromEnvironment`) | `CommandPort.hpp` | Test; Sample: `HelloCommandPort`, a struct on the port end to end |
| `UI` | ImGui drawing and the reflection-driven inspector | `UIRenderer.hpp`, `PropertyWalker.hpp` | Test, Sample |
| `RHI` | the device, command lists, resources, barriers and shaders over D3D12 and Metal; `Common/` the shared definitions, `TestSupport/` the recording fakes | `RHIDevice.hpp`, `RHICommandList.hpp`, `Common/RHIDefinitions.hpp`, [rhi.md](rhi.md) | Test; Sample; Spike; Check |
| `DX12RHI`, `MetalRHI` | the two backends, one per platform, chosen at build time | `Private/` only: `DX12Device.cpp`, `MetalDevice.cpp` | through RHI's |
| `Shader` | the shared Slang root: scene data, view, lighting, fullscreen | the `.slang` files | |
| `Render` | the render scene, `RenderAssets` (the mesh and texture stores of one pool) and `RenderSession` (the scene with the material store that fills it, over a `RenderAssets` it owns or borrows so sessions on one pool share their meshes and textures; the scene and materials die together; the app that draws owns it), the frame graph of passes, materials and pipelines, shadows, post, mesh and material assets, material files (`MaterialDesc`) | `SceneRenderer.hpp`, `RenderScene.hpp`, `FrameGraph.hpp`, `StandardFrame.hpp` | Test; Sample: `RenderApp`, the sample class on `FrameHost` (with `FlyCamera`, `OrbitCamera`), `PhysicsSync/` and the examples, `Playground` first, which opens the scene file `Playground/Playground.json` of built-in meshes and material files; Spike |
| `App` | the render host a windowed app runs: `FrameHost` is a `MainLoop` that owns the device-side frame (pipeline, renderer, geometry pool, captures, stats) and draws the `RenderSession` its subclass opens and asks its subclass for the content through private hooks; the command port's frame verbs and the `push_input`/`read_input` codec; the stats overlay and the port status chip. It knows no World | `FrameHost.hpp`, `FramePort.hpp`, `StatsOverlay.hpp` | Sample: `Render/Sample/RenderApp.hpp` |
| `Effects` | GPU fields, compute kernels and particle effects | `EffectSystem.hpp`, `ParticleEffects.hpp`, `FieldPass.hpp`, [writing-an-effect.md](writing-an-effect.md) | Test; Sample: `Island`; Check |
| `Physics` | Jolt behind a deterministic world | `PhysicsWorld.hpp`, `PhysicsRuntime.hpp` | Test; `Sample/Puzzle` |
| `World` | actors, components, systems, the fixed phases and clocks, the transform hierarchy, `ScriptComponent` | `World.hpp`, `Component.hpp` (`CROWY_COMPONENT`), `System.hpp` (`CROWY_SYSTEM`) | Test |
| `WorldRender` | mesh, light, camera and environment components, extracted into a `RenderScene` and a `CameraSnapshot`; `EnvironmentComponent` (one per World, its sun a `LightComponent` on the same actor) holds the ambient and the sky colour the frame clears to; a World may hold many cameras and the lowest `FileId` is the one seen; `MeshComponent` names its assets, `MeshRowComponent` draws a row the code built; `PrimitiveActors`, when the World provides it, names the actor each row draws | `MeshComponent.hpp`, `MeshRowComponent.hpp`, `LightComponent.hpp`, `CameraComponent.hpp`, `EnvironmentComponent.hpp`, `PrimitiveActors.hpp` | Test |
| `WorldEffects` | an actor's position written into an effect's origin | `EffectComponent.hpp` | Test |
| `Scene` | a World's actors saved to a scene file and loaded back | `Scene.hpp` | Test; Sample: `HelloScene`, a scene file of built-in meshes, two material files and its own environment opened and drawn; `Backlot/` (`BacklotImport.hpp`), the headless `ImportBacklot`, which reads Backlot's `scene.json` through its own Stage reader (`StageDocument`, `StageLoad`, `StageScene`) and writes the default lighting key as a scene file, material files, the models and images they name and a copy of the source scene under one content folder (`--backlot`, `--out`; default `Content/Backlot`), the only code in Scene that sees the Stage reader; Test, and two `content` tests: `SampleBacklotSource` of the real `../Backlot` set, `SampleBacklotContent` of the imported copy; Spike: `BacklotSceneSpike`, the imported `Content/Backlot/Backlot.json` opened and drawn |
| `Session` | `WorldSession`: a World with the `RenderSession` it draws into and the services it asks for (`RenderScene`, the mesh and material stores, `PrimitiveActors`, a `CameraSnapshot`), built from the `RenderSession` handed to it, which it then owns, and a registry, loading one scene from a file or a DOM, destroyed together (the World first); `GameSession`: that on every system, plus the game clock (real time times a scale, nothing while paused) the World is advanced by | `WorldSession.hpp`, `GameSession.hpp` | Test; Spike: `BacklotSceneSpike` runs on a `GameSession` |
| `Editor` | editing a World: the session that selects actors by `ActorId` and moves them, the camera outside the World, picking against a `RenderScene`, the gizmo's layout, hover and drag; `SceneViewEditor`: what a host adds to edit through a Scene View (the camera the view looks through, the `WorldEditor` on its image, the "Scene View" window, or its image alone in a window of the caller's (`DrawImage`, interactive or not), the overlay, the panel's selection section, the `sceneCamera` target), shared by `Playground` and `Runtime/Editor`; `ViewCamera`: the World's camera or the editor's | `SceneViewEditor.hpp`, `WorldEditor.hpp`, `EulerInspector.hpp`, `EditorGizmo.hpp`, `EditorPick.hpp`, `EditorCamera.hpp` | Test |
| `Asset` | asset names by mount and normalized path (`engine:` or the content root), each loaded once | `AssetRef.hpp`, `AssetStore.hpp` | Test |
| `Content` | image, mip, mesh and model (FBX) loading, image writing and comparison | `ImageLoader.hpp`, `MeshData.hpp`, `ModelLoader.hpp`, `ImageCompare.hpp` | Test; Check: `ImageCompareCheck`, the picture comparer the goldens use |

## Runtime

`Runtime/`, beside `Engine/`, holds the roots a user runs. Both derive
`FrameHost`. `Game` opens the scene file named on its command line on a
`GameSession` and shows it through the scene's start camera. `Editor` opens
the same kind of file on a `WorldSession` over the systems that are not
gameplay and edits it in memory through a Scene View and a panel
(`SceneViewEditor`; it starts with the view on and the panels off, and
`CROWY_DEBUG` overrides them).
They are built whether or not `CROWY_ENABLE_TEST` is on, declared with
`crowy_declare_runtime`, and have no ctest entry. A root knows `App` and
`Session`, and `Editor` also the `Editor` module and `Crowy::EditorApp`; the
two do not know each other. A scene with no environment actor draws a black
sky in both.

`Crowy::EditorApp` (`Runtime/Editor/Public`, `Private`; the one `unit` binary
under `Runtime/`) holds the editor's CPU rules, which a window run cannot
corner. `SceneDocument` owns the edit session, its path, the text last saved
(the baseline) and `Dirty()`: `Load` and `LoadSaved` build a new session
beside the current one, `Adopt` swaps it in and hands the old one back, a
failed `Save` or `SaveAs` keeps the path and dirty, `SaveAs` refuses an
existing file other than the open one unless `overwrite` (`WouldOverwrite`
asks), and `Track`, once a frame, compares with the baseline only after
`World::Revision()` stopped moving. `ConsoleLog` is the bounded store of log
lines the editor's sink shares: the sink, which may run on any thread, only
`Push`es into a guarded queue, and the main thread `Drain`s it into the store
once a frame (and in the port's report refresh). `SessionRequests` is the
queue of what changes the session or the one drawn (`OpenScene`,
`DiscardEdits`, `StartPlay`, `StopPlay`, `ShowTab`): the
`Editor` runs one at the top of `pollInput`, the one frame boundary, whether a
verb or a panel asked; a load (an open, a discard, a Play) waits at the head
while `GeometryPool::FreesInFlight()` is not zero, and a dirty document
refuses an open that does not drop its edits. It owns the Play session, a
`GameSession` on the document's `RenderAssets` made from the edit World's
`saveScene`, unsaved edits included; `StopPlay` with none is ignored, an open
stops a Play first, and the Scene tab draws the document through the editor
camera, the Game tab the Play session through its camera. The session
changes through `SessionBindings`: `Unbind` drops what points into the old
session, `Adopt`, then `Bind`, which hands the new one to
`FrameHost::DrawSession` (never inside `record`); `Show` draws another
session in a tab, and `Lock` makes the document read-only
(`WorldEditor::SetReadOnly`: the `selection` writers throw the reason, no
gizmo grab) for as long as a Play runs. The center view is one image of the
`SceneView` target, full-window in Explore and Peek; the Game tab draws it
with no input and no overlay. The Editor starts in Panel mode
(`debug.showPanel` is Playground's and the samples' and does nothing here),
where the window is a dock
(`DockLayout.hpp`, the only `imgui_internal.h` user besides `InspectorPanel`):
Hierarchy left, Inspector right, Project and Console as tabs below, the image
in "Viewport" under a tool strip (`ToolStrip`: Scene and Game, Play, Pause,
Stop) and a main menu bar (`MainMenuBar`: Save, Save As). The default layout
is built by `DockBuilder` unless a saved one names the space; the layout is
saved to `Editor.imgui.ini`, which a `--port-input` or `--capture-frame` run
neither reads nor writes. The panels (`HierarchyPanel` over `HierarchyRows`,
`ProjectPanel`, `ConsolePanel`, `InspectorPanel`) draw with ImGui and hold no
session: what they read and do arrives as a parameter or a callback, and a
request they push goes through `SessionRequests` as a verb's does. Two modals
draw whatever the panels show: `SaveAsDialog` (a file it would replace is
confirmed with Replace or Back, a failure stays in it) and
`UnsavedEditsPrompt` (Save, Discard, Cancel, then the open or the quit that
was refused). A window close and the `quit` verb ask `MainLoop::QuitRefusal`,
which the `Editor` answers while the document is dirty; only a window close
then calls `MainLoop::WindowCloseRefused`, where the `Editor` raises the
prompt, so a refused `quit` verb leaves no modal up. A counted run's end is
not asked. `UIRenderer::DrawPanel(title, widget)` submits one window and
`Prepare` ends the frame.

## What a module promises

- Render does not see the World. `WorldRender` and `WorldEffects` see both
  and copy the World's state across at Extract; `Scene` sees the World and
  Serialization.
- A scene file carries its environment: `EnvironmentComponent`'s sky colour
  clears the lit views of the frame, and a World without one leaves the
  clear and `RenderScene::Environment()` as the code set them. A camera
  other than the lowest `FileId` writes no `CameraSnapshot`, and the
  snapshot does not follow a hand-over when the camera seen is destroyed.
- The World records what changed, and a frame where nothing did recomputes
  nothing. An actor's component or transform is a port and panel target
  found again at every access.
- A scene save leaves out a component marked `Transient`, and a component
  with no reflected properties stops the save.
- An `AssetStore` releases an asset at the `Collect` after its last handle
  goes. Render's `MeshStore` and `TextureStore` are owned by a
  `RenderAssets`, which sessions on one pool may share, and its
  `MaterialStore` by a `RenderSession` with the `RenderScene`;
  `engine:Builtin/*` meshes (`Box`, `Sphere`, `Plane` facing +Y, `Quad`
  facing -Z, `Missing`), textures (`White`, `FlatNormal`, `Missing`) and
  materials (`Opaque`, `Translucent`, `Masked`, `Missing`) come from code,
  and any other material ref is a JSON file of one `MaterialDesc`.
- A texture is one asset per path, always with mips (a PNG gets the CPU
  chain, a KTX2 keeps its own). The material's slot (`albedoMap`,
  `emissiveMap`) names the sampler and reads the texture as sRGB; a nearest
  sampler reads one mip. A texture ref that fails to load is told and
  sampled as `engine:Builtin/Missing`, and the file keeps the path. A
  material holds its textures, so `MaterialStore` collects before
  `TextureStore`.
- Physics and the code that feeds it compile with `crowy_fp_contract_off`.

## Where is it

| Looking for | Where |
|---|---|
| A port verb | `RegisterVerb` calls in five files of the engine: `Remote/Private/CommandPort.cpp` (the reflection verbs, whose bodies are in `ReflectionVerbs.cpp`) and, in `App/Private/`, `FramePort.cpp` (`FramePort::RegisterVerbs`, the frame-loop verbs), `FrameHost.cpp`, `FrameCaptures.cpp`, `FrameStatsLog.cpp`; the `Editor`'s own (`open_scene`, `discard`, `save_scene`, `save_scene_as` (`path`, and `overwrite` for an existing file), `play`, `stop`, `set_tab`, `set_mode`, `escape`, and the `scene`, `console`, `view` and, while a Play runs, `game` targets) are in `Runtime/Editor/Private/EditorPort.cpp` (`EditorPort::Expose`, which reaches the editor through `EditorControl`). A running app's `GET /` lists every verb with its keys (`CommandPortImpl::listVerbs`); a key outside a verb's `VerbKeys` is refused. |
| A command-line flag | `applyCommandLine` in `Platform/Private/RuntimeConfig.cpp` parses them into `RuntimeConfig`, and its usage string lists them; the loop reads its own in `Platform/Private/OS.cpp`. An app that opens a scene file declares `static constexpr bool OpensScene = true`: `Main<T>` then takes exactly one positional argument into `RuntimeConfig::scene` and refuses its absence; any other app refuses a positional as an unknown argument. |
| A struct on the port | `CROWY_STRUCT` (`Reflection/Public/ClassRegistry.hpp`) registers it, `CommandPort::Expose` puts an instance on the port; `Remote/Sample/HelloCommandPort.cpp` does both. |
| The other registrations | `CROWY_COMPONENT` in `World/Public/Component.hpp`, `CROWY_SYSTEM` in `World/Public/System.hpp`, `CROWY_ENUM_BEGIN` in `Core/Public/EnumUtil.hpp`. |
| The Editor's modes | `EditorModes.hpp` (`EditorMode`: Explore, Peek, Panel; the one Esc priority, `escapeActionOf`: a held handle is cancelled in any mode, Explore and Peek enter Panel keeping the selection, Panel clears a selection and then leaves; `wantsOf`: relative mouse, panels, who has the mouse and keys, the gizmo, whether the Scene tab's image takes the mouse; `captureOf`: what the UI keeps once the image is hot; `HeldKeyMask`) is pure; `ModeHandlers.cpp` holds every direct key and mouse read, one function per mode, and the reserved keys (Esc, Alt, Ctrl+S or Cmd+S as `KeyCode::Gui`) through the ungated reads; Panel is the start mode: the image under the cursor (`SceneViewEditor::ImageHot`, hovered or a press held, and no modal) takes the mouse, so a click picks, a handle grabs and an RMB held looks and flies as in Playground, with `RequestRelativeMouse` while it is held; `ModeOverlay` draws the crosshair, its name tag (`ProbePacing`: 15 Hz at most, only once the view moved or half a second passed), the Peek card and the mode label; `Editor::pollInput` and `prepareUI` wire them, and the verbs `set_mode` and `escape` (also `view.mode`) go through the same `EditorModes`. |
| Whether a held key counts while ImGui has the keyboard | `SDLInputProvider::IsKeyDown` checks the `InputGate` (`Platform/Private/SDLInputProvider.hpp`), which `OS::Impl::ProcessEvents` in `Platform/Private/OS.cpp` sets every frame from ImGui; a sample can lift it for a frame with `ImGui::SetNextFrameWantCaptureKeyboard(false)` (`Render/Sample/PlaygroundScene.cpp`). `IsKeyDownUngated` and `IsKeyPressedUngated` read past it, for the keys a mode machine reserves; a UI's wish set in `record` reaches the gate two frames later. |
| Scene load and its errors | `loadScene` in `Scene/Private/Scene.cpp`, which gathers every error and throws them together. An unknown scene or actor key is `checkKeys` there; an unknown component field is `applyProperties` in `Reflection/Private/ClassRegistry.cpp`. |
| The windowed app | `MainLoop` and `Main<T>` in `Platform/Public/MainLoop.hpp` and `Main.hpp`, run by `OS` (time and hold in `FrameClock.hpp`); the renderer host in `App/Public/FrameHost.hpp`, which `Render/Sample/RenderApp.hpp` derives; the frame order in [architecture.md](architecture.md). |
| An executable or a test | `ctest -N`, with `-L <label>`, lists the entries; each is declared in its module's CMakeLists through `cmake/sample.cmake` or `crowy_declare_test` (`cmake/util.cmake`). |
