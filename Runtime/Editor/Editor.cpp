#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <imgui.h>

#include "ClassRegistry.hpp"
#include "ConsoleLog.hpp"
#include "ConsolePanel.hpp"
#include "DockLayout.hpp"
#include "EditorModes.hpp"
#include "EditorPort.hpp"
#include "FrameHost.hpp"
#include "GameSession.hpp"
#include "HierarchyPanel.hpp"
#include "InspectorPanel.hpp"
#include "Log.hpp"
#include "Main.hpp"
#include "MainMenuBar.hpp"
#include "ModeHandlers.hpp"
#include "ModeOverlay.hpp"
#include "PathUtil.hpp"
#include "PortStatusChip.hpp"
#include "ProjectPanel.hpp"
#include "PropertyWalker.hpp"
#include "RenderAssets.hpp"
#include "SaveAsDialog.hpp"
#include "SceneDocument.hpp"
#include "SceneViewEditor.hpp"
#include "SessionRequests.hpp"
#include "StatsOverlay.hpp"
#include "ToolStrip.hpp"
#include "UIRenderer.hpp"
#include "UnsavedEditsPrompt.hpp"
#include "ViewCamera.hpp"
#include "ViewportPanel.hpp"
#include "WorldSession.hpp"

namespace Crowy
{
    // The scene file named on the command line, edited in memory through a
    // Scene View. The World runs no gameplay system.
    class Editor: public FrameHost, public EditorControl {
    public:
        static constexpr bool OpensScene = true;

    private:
        static constexpr CStr IniFile = "Editor.imgui.ini";
        static constexpr CStr PlayLock =
            "Play is running: stop it before changing the scene";

        // what points into the document's session, taken down and put up
        // around a swap
        class Bindings final: public SessionBindings {
        private:
            Editor& editor;

        public:
            explicit Bindings(Editor& editor)
                : editor(editor) {}

            void Unbind() override {
                editor.panel = Column({});
                editor.hierarchyPanel.Reset();
                editor.modeOverlay.Forget();
                static_cast<ViewCamera&>(editor.Camera()).Show(nullptr);
                editor.sceneView.reset();
            }

            void Bind(WorldSession& session) override {
                editor.show(session);
                editor.sceneView.emplace(
                    session.GetWorld(),
                    session.Render().Scene(),
                    editorCutOf(session.Camera()),
                    editor.Port()
                );
                editor.shownDebug = editor.Debug();
                editor.panel = editor.buildPanel();
            }

            bool FreesLanded() const override {
                return editor.Geometry().FreesInFlight() == 0;
            }

            void Show(WorldSession& drawn, ViewTab tab) override {
                editor.tab = tab;
                editor.show(drawn);
            }

            void Lock(GameSession* playing) override { editor.lock(playing); }
        };

        std::shared_ptr<ConsoleLog> console;
        Bindings bindings{*this};
        AssetRoots roots;
        // the meshes and textures every session of the document borrows
        RAII<RenderAssets> assets;
        std::optional<SceneDocument> document;
        std::optional<SessionRequests> requests;
        // what the host draws, which is the document's session or the Play
        // session
        WorldSession* drawn = nullptr;
        ViewTab tab = ViewTab::Scene;
        // before the panel, whose rotation fields point into it
        std::optional<SceneViewEditor> sceneView;
        RAII<UIRenderer> uiRenderer;
        // a value changed behind the panel's widgets, which seed only when
        // they are built
        bool panelDirty = false;
        Widget panel = Column({});
        // what the panel's debug section was built from
        RenderDebug shownDebug;
        StatsOverlay statsOverlay;
        // what the window title was last made from
        std::filesystem::path titledPath;
        bool titledDirty = false;
        // where the viewport's image was drawn this frame
        std::optional<SceneImage> viewport;
        HierarchyPanel hierarchyPanel;
        ProjectPanel projectPanel;
        ConsolePanel consolePanel;
        InspectorPanel inspectorPanel;
        ViewportPanel viewportPanel;
        MainMenuBar menuBar;
        EditorModes modes;
        HeldKeyMask heldKeys;
        ModeOverlay modeOverlay;
        // what the modes changed since the input was last polled
        Transition pending;
        SaveAsDialog saveAsDialog{
            [this](const std::filesystem::path& file, bool overwrite) {
                return SaveAs(file, overwrite);
            },
            [this](const std::filesystem::path& file) {
                return document->WouldOverwrite(file);
            }
        };
        UnsavedEditsPrompt unsavedPrompt{
            {.save = [this] { return Save(); },
             .open = [this](OpenScene open) { pushOpen(std::move(open)); },
             .quit = [] { OS::Get()->Clock().RequestQuit(); }}
        };
        // after everything the targets' callbacks reach, and before the
        // queue's Play session in destruction
        EditorPort editorPort{*this};

    public:
        Editor()
            : FrameHost(
                  Config{
                      // the fit spans a whole set and its 128 m grid
                      .shadowMapSize = 4096,
                      .vertexPoolCapacity = 1u << 18,
                      .indexPoolCapacity = 1u << 19,
                      .showsSceneView = true
                  },
                  std::make_unique<ViewCamera>()
              ),
              console(ConsoleLog::Attach()) {
            Debug().sceneView = true;
        }

        SceneDocument& Document() override { return *document; }

        SessionRequests& Requests() override { return *requests; }

        ConsoleLog& Console() override { return *console; }

        ConsolePanel& ConsoleView() override { return consolePanel; }

        ViewTab Tab() const override { return tab; }

        EditorMode Mode() const override { return modes.Mode(); }

        const std::optional<SceneImage>& Viewport() const override {
            return viewport;
        }

        bool ModalUp() const override {
            return saveAsDialog.IsOpen() || unsavedPrompt.Asking();
        }

        void SetMode(EditorMode mode) override { note(modes.Enter(mode)); }

        // Esc, from the key and from the verb alike
        EscapeAction Escape() override {
            auto& editor = sceneView->Editor();
            const auto result = modes.Escape(
                editor.Held() != GizmoHandle::None,
                editor.Selection().has_value()
            );
            if(result.action == EscapeAction::CancelHandle ||
               result.action == EscapeAction::ClearSelection)
                sceneView->Escape();
            note(result.transition);

            return result.action;
        }

        std::expected<void, Str> Save() override {
            return logged(document->Save());
        }

        std::expected<void, Str> SaveAs(
            const std::filesystem::path& file,
            bool overwrite
        ) override {
            return logged(document->SaveAs(file, overwrite));
        }

    private:
        RenderSession& openSession(
            RHIDevice& device,
            GeometryPool& pool,
            const AssetRoots& assetRoots
        ) override {
            roots = assetRoots;
            assets = std::make_unique<RenderAssets>(device, pool, roots);
            document.emplace([&shared = *assets, assetRoots] {
                return std::make_unique<WorldSession>(
                    std::make_unique<RenderSession>(shared, assetRoots),
                    SystemRegistry::Global().WithoutGameplay()
                );
            });
            requests
                .emplace(*document, bindings, [&shared = *assets, assetRoots] {
                    return std::make_unique<GameSession>(
                        std::make_unique<RenderSession>(shared, assetRoots)
                    );
                });

            return session().Render();
        }

        void buildGeometry(GeometryPool&) override {}

        void extractScene(RenderScene&) override {
            document->Open(*Runtime().scene);
            bindings.Bind(session());
            if(auto* port = Port())
                editorPort.Expose(*port);
        }

        Str quitRefusal() override {
            return document->Dirty() ? unsavedEdits(*document) : Str{};
        }

        void windowCloseRefused() override {
            unsavedPrompt.AskQuit(documentName());
        }

        void pollInput(const InputProvider& input) override {
            // the one boundary where the session may change: after the port
            // drained and before the frame reads or draws it
            requests->RunNext();

            // a modal needs the UI's mouse and keys, whatever mode it came in
            if(ModalUp()) {
                note(modes.Enter(EditorMode::Panel));
                sceneView->ReleaseHold();
            }
            const auto& io = ImGui::GetIO();
            const auto keys = readReservedKeys(
                input,
                io.WantTextInput || ImGui::IsPopupOpen(
                                        "",
                                        ImGuiPopupFlags_AnyPopupId |
                                            ImGuiPopupFlags_AnyPopupLevel
                                    )
            );
            if(keys.escape)
                Escape();
            note(modes.PollAlt(keys.altPressed, keys.altDown));
            if(keys.save) {
                Save();
                // the S of Ctrl+S is not a step back
                armHeldKeys(input, heldKeys);
            }
            if(!modes.Wants().uiHasKeyboard && statsTogglePressed(input))
                Debug().showStats = !Debug().showStats;

            const auto edgesSpent = applyPending(input);
            if(runsHandlers()) {
                const HandlerContext context{
                    input,
                    *sceneView,
                    modeOverlay,
                    heldKeys,
                    OS::Get()->ReadInput().relativeMouse,
                    edgesSpent,
                    imageHot(),
                    sceneView->ImageHeld() && !ModalUp()
                };
                switch(modes.Mode()) {
                    using enum EditorMode;
                case Explore:
                    handleExplore(context);
                    break;
                case Peek:
                    handlePeek(context);
                    break;
                case Panel:
                    if(handlePanel(context))
                        RequestRelativeMouse();
                    break;
                }
            }
            // The first Explore frame takes no click: SDL's relative mode
            // lands after `update`, so that frame's mouse is still the UI's.
            if(modes.Wants().relativeMouse)
                RequestRelativeMouse();
        }

        void updateScene(f64 seconds) override {
            const bool runs = runsHandlers();
            sceneView->Update(
                seconds,
                static_cast<ViewCamera&>(Camera()),
                SceneViewID() != 0 && tab == ViewTab::Scene
            );
            if(runs && modes.Mode() == EditorMode::Explore)
                modeOverlay.Probe(seconds, *sceneView);
            if(auto* playing = requests->Playing()) {
                // the document is frozen: no frame, no tracking
                playing->Frame(seconds);
                // the host collects the one it draws
                (drawn == playing ? session() : *playing).Render().Collect();
            }
            else {
                session().Frame(seconds);
                document->Track();
            }
            showDrawnCamera();
            showTitle();
        }

        void initUI(RHIDevice& device, const OverlayFormats& formats) override {
            uiRenderer = std::make_unique<UIRenderer>(
                device,
                formats.color,
                formats.depth
            );
            // a scripted or captured run sees the default layout
            const auto& runtime = Runtime();
            ImGui::GetIO().IniFilename =
                runtime.portInput || !runtime.captures.empty() ? nullptr
                                                               : IniFile;

            LOG_INFO(
                "Editor",
                "Esc goes between Panel and Explore, Alt peeks from Explore, I "
                "toggles the frame stats"
            );
        }

        std::span<const RHITextureBarrier> prepareUI(
            RHICommandList& cmdList
        ) override {
            console->Drain();
            const bool docked = modes.Wants().panels;
            if(docked)
                menuBar.Draw(menuActions());
            submitDockSpace(docked);

            // first, so the windows after it sit above the full-window view
            const bool hasImage = SceneViewID() != 0;
            if(docked) {
                viewport = viewportPanel.DrawDocked(
                    hasImage,
                    toolState(),
                    toolActions(),
                    viewportHooks()
                );
            }
            else {
                viewport = viewportPanel.DrawFull(hasImage, viewportHooks());
            }

            // their own windows
            if(auto* port = Port())
                drawPortStatusChip(port->Status());
            if(Debug().showStats)
                statsOverlay.Draw(LastFrameStats());

            if(docked)
                drawPanels();

            if(sceneView->UpdateOverlay({.gizmo = modes.Wants().gizmo}))
                panelDirty = true;
            modeOverlay
                .DrawOnImage(*sceneView, session().GetWorld(), modes.Mode());
            if(viewport) {
                drawModeLabel(
                    *viewport,
                    modes.Mode(),
                    requests->Playing() != nullptr
                );
            }

            // the port, the keys or the panel itself may have moved it
            const auto& debug = Debug();
            if(debug != shownDebug) {
                shownDebug = debug;
                panelDirty = true;
            }
            // here, before the draw: a callback runs inside the tree's submit
            // and may only raise the flag
            if(std::exchange(panelDirty, false))
                panel = buildPanel();

            if(docked) {
                inspectorPanel
                    .Draw(*uiRenderer, panel, requests->Playing() != nullptr);
            }
            saveAsDialog.Draw();
            unsavedPrompt.Draw(saveAsDialog.IsOpen());

            // the UI's wish for the frame after: the mode decides who holds
            // the mouse and the keys
            const auto capture = captureOf(
                modes.Wants(),
                imageHot(),
                sceneView->ImageHeld() && !ModalUp()
            );
            ImGui::SetNextFrameWantCaptureMouse(capture.mouse);
            ImGui::SetNextFrameWantCaptureKeyboard(capture.keyboard);

            uiRenderer->Prepare(cmdList);

            return uiRenderer->TextureAcquires();
        }

        void recordUI(RHICommandList& cmdList) override {
            uiRenderer->Record(cmdList);
        }

        WorldSession& session() { return document->Session(); }

        // the image shows the document, so the mode's handlers have a view to
        // act on; the Game tab shows the Play session
        bool runsHandlers() const {
            return SceneViewID() != 0 && tab == ViewTab::Scene;
        }

        // a modal holds the mouse even where a press on the image is held
        bool imageHot() const { return sceneView->ImageHot() && !ModalUp(); }

        void note(const Transition& transition) {
            pending.changed |= transition.changed;
            pending.releaseHold |= transition.releaseHold;
            pending.consumeEdge |= transition.consumeEdge;
        }

        // what a change of mode asks of the frame; whether the frame's edges
        // are spent
        bool applyPending(const InputProvider& input) {
            const auto transition = std::exchange(pending, Transition{});
            if(transition.releaseHold)
                sceneView->ReleaseHold();
            if(transition.changed) {
                armHeldKeys(input, heldKeys);
                modeOverlay.Forget();
                sceneView->HaltCamera();
            }

            return transition.consumeEdge;
        }

        void show(WorldSession& next) {
            drawn = &next;
            DrawSession(next.Render());
            showDrawnCamera();
        }

        void showDrawnCamera() {
            static_cast<ViewCamera&>(Camera()).Snapshot() = drawn->Camera();
        }

        ViewportPanel::Hooks viewportHooks() {
            return {
                .drawImage =
                    [this](std::optional<Vec2> size) {
                        // the Game tab shows the image with no input
                        return size ? sceneView->DrawImage(
                                          SceneViewID(),
                                          *size,
                                          tab == ViewTab::Scene
                                      )
                                    : sceneView->DrawImage(0, Vec2{}, false);
                    },
                .resize =
                    [this](u32 width, u32 height) {
                        SetSceneViewSize(width, height);
                    }
            };
        }

        void drawPanels() {
            hierarchyPanel.Draw(
                session().GetWorld(),
                sceneView->Editor().Selection(),
                [this](ActorId actor) { sceneView->Editor().Select(actor); }
            );
            projectPanel.Draw(roots, [this](const std::filesystem::path& file) {
                pushOpen(OpenScene{file});
            });
            consolePanel.Draw(*console);
        }

        MainMenuBar::Actions menuActions() {
            return {
                .save = [this] { Save(); },
                .saveAs = [this] { saveAsDialog.Open(document->Path()); }
            };
        }

        ToolStrip::State toolState() {
            const auto* playing = requests->Playing();

            return {
                .tab = tab,
                .playing = playing != nullptr,
                .paused = playing != nullptr && playing->Paused()
            };
        }

        ToolStrip::Actions toolActions() {
            return {
                .showTab =
                    [this](ViewTab next) { requests->Push(ShowTab{next}, {}); },
                .play = [this] { requests->Push(StartPlay{}, {}); },
                .togglePause =
                    [this] {
                        if(auto* playing = requests->Playing())
                            playing->SetPaused(!playing->Paused());
                    },
                .stop = [this] { requests->Push(StopPlay{}, {}); }
            };
        }

        // a refused open asks what to do with the edits; any other failure is
        // already in the Console
        void pushOpen(OpenScene open) {
            const auto file = open.path;
            requests->Push(
                std::move(open),
                [this, file](const Str&, Refusal refusal) {
                    if(refusal == Refusal::UnsavedEdits)
                        unsavedPrompt.AskOpen(OpenScene{file}, documentName());
                }
            );
        }

        Str documentName() const {
            return toUTF8String(document->Path().filename());
        }

        std::expected<void, Str> logged(std::expected<void, Str> saved) {
            if(!saved)
                LOG_ERROR("Editor", "cannot save: {}", saved.error());

            return saved;
        }

        void lock(GameSession* playing) {
            editorPort.SetGame(playing);
            sceneView->Editor().SetReadOnly(playing ? Str(PlayLock) : Str{});
            // a field mid-edit would commit through the read-only inspector
            inspectorPanel.CloseEdit();
            panelDirty = true;
        }

        void showTitle() {
            if(document->Path() == titledPath &&
               document->Dirty() == titledDirty)
                return;

            titledPath = document->Path();
            titledDirty = document->Dirty();
            OS::Get()->SetWindowTitle(
                std::format(
                    "{}{} - {}",
                    toUTF8String(titledPath.filename()),
                    titledDirty ? "*" : "",
                    Runtime().window.title
                )
            );
        }

        Widget buildPanel() {
            // record reads debug every frame; no dirty consumer
            std::vector<Widget> sections{buildPropertyTree(
                "debug",
                &Debug(),
                *getDesc<RenderDebug>(),
                [] {}
            )};
            const DirtyCallback refresh = [this] {
                panelDirty = true;
            };
            if(auto selection = sceneView->SelectionSection(refresh))
                sections.push_back(std::move(*selection));

            return Column(std::move(sections));
        }
    };
}

int main(int argc, char** argv) {
    using namespace Crowy;

    const WindowConfig windowConfig{
        .width = 1280,
        .height = 720,
        .format = RHIPixelFormat::RGBA8_UNORM,
        .resizable = true,
    };
    return Main<Editor>(argc, argv, windowConfig);
}
