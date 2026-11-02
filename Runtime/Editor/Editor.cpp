#include <expected>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include <imgui.h>

#include "ClassRegistry.hpp"
#include "ConsoleLog.hpp"
#include "DOM.hpp"
#include "FrameHost.hpp"
#include "GameSession.hpp"
#include "Log.hpp"
#include "Main.hpp"
#include "PathUtil.hpp"
#include "PortStatusChip.hpp"
#include "PropertyWalker.hpp"
#include "RenderAssets.hpp"
#include "SceneDocument.hpp"
#include "SceneViewEditor.hpp"
#include "SessionRequests.hpp"
#include "StatsOverlay.hpp"
#include "UIRenderer.hpp"
#include "ViewCamera.hpp"
#include "WorldSession.hpp"

namespace Crowy
{
    // the `scene` target
    struct SceneReport {
        Str path;
        bool dirty = false;
    };

    // the `console` target: lines held per level; a write of clear empties
    // the store and reads back false
    struct ConsoleReport {
        u32 trace = 0;
        u32 debug = 0;
        u32 info = 0;
        u32 warn = 0;
        u32 error = 0;
        u32 fatal = 0;
        u32 lines = 0;
        bool clear = false;
    };

    // the `view` target: the center view's tab and where its image is, in
    // window points
    struct ViewReport {
        ViewTab tab = ViewTab::Scene;
        bool playing = false;
        f32 x = 0.0f;
        f32 y = 0.0f;
        f32 width = 0.0f;
        f32 height = 0.0f;
        bool visible = false;
    };

    // the `game` target, while a Play session runs: the clock's scale and
    // pause, and the World's ticks, which a write leaves as they were
    struct GameReport {
        f64 timeScale = 1.0;
        bool paused = false;
        u64 ticks = 0;
    };

    // The scene file named on the command line, edited in memory through a
    // Scene View. The World runs no gameplay system.
    class Editor: public FrameHost {
    public:
        static constexpr bool OpensScene = true;

    private:
        static constexpr auto PanelToggleKey = KeyCode::P;
        static constexpr auto StatsToggleKey = KeyCode::I;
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
        SceneReport sceneReport;
        ConsoleReport consoleReport;
        ViewReport viewReport;
        GameReport gameReport;
        // where the viewport's image was drawn this frame
        std::optional<SceneImage> viewport;
        // after everything the targets' callbacks reach
        PortExposures exposures;
        // before the queue, which owns the Play session they point at
        PortExposures gameExposures;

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
            Debug().showPanel = true;
            Debug().sceneView = true;
        }

    private:
        RenderSession& openSession(
            RHIDevice& device,
            GeometryPool& pool,
            const AssetRoots& roots
        ) override {
            assets = std::make_unique<RenderAssets>(device, pool, roots);
            document.emplace([&shared = *assets, roots] {
                return std::make_unique<WorldSession>(
                    std::make_unique<RenderSession>(shared, roots),
                    SystemRegistry::Global().WithoutGameplay()
                );
            });
            requests.emplace(*document, bindings, [&shared = *assets, roots] {
                return std::make_unique<GameSession>(
                    std::make_unique<RenderSession>(shared, roots)
                );
            });

            return session().Render();
        }

        void buildGeometry(GeometryPool&) override {}

        void extractScene(RenderScene&) override {
            document->Open(*Runtime().scene);
            bindings.Bind(session());
            if(auto* port = Port())
                exposeToPort(*port);
        }

        Str quitRefusal() override {
            return document->Dirty() ? unsavedEdits(*document) : Str{};
        }

        void pollInput(const InputProvider& input) override {
            // the one boundary where the session may change: after the port
            // drained and before the frame reads or draws it
            requests->RunNext();

            auto& debug = Debug();
            if(input.IsKeyPressed(PanelToggleKey))
                debug.showPanel = !debug.showPanel;
            if(input.IsKeyPressed(StatsToggleKey))
                debug.showStats = !debug.showStats;

            // the cursor hides while it turns, so a look never meets a screen
            // edge
            if(sceneView->PollInput(
                   input,
                   SceneViewID() != 0 && tab == ViewTab::Scene
               ))
                RequestRelativeMouse();
        }

        void updateScene(f64 seconds) override {
            sceneView->Update(
                seconds,
                static_cast<ViewCamera&>(Camera()),
                SceneViewID() != 0 && tab == ViewTab::Scene
            );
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

            LOG_INFO(
                "Editor",
                "P toggles the inspector panel, I the frame stats"
            );
        }

        std::span<const RHITextureBarrier> prepareUI(
            RHICommandList& cmdList
        ) override {
            // first, so the windows after it sit above the full-window view
            const auto& debug = Debug();
            drawViewport();

            // their own windows, closed before the SetNextWindow* below land
            if(auto* port = Port())
                drawPortStatusChip(port->Status());
            if(debug.showStats)
                statsOverlay.Draw(LastFrameStats());

            // the port, the keys or the panel itself may have moved it
            if(debug != shownDebug) {
                shownDebug = debug;
                panelDirty = true;
            }
            // here, before Prepare: a callback runs inside the tree's submit
            // and may only raise the flag
            if(std::exchange(panelDirty, false))
                panel = buildPanel();

            if(sceneView->UpdateOverlay())
                panelDirty = true;

            if(debug.showPanel) {
                // Prepare opens the shared "Crowy" window, whose saved rect
                // may have been left collapsed or off-screen
                ImGui::SetNextWindowPos(
                    ImVec2(8.0f, 8.0f),
                    ImGuiCond_Appearing
                );
                ImGui::SetNextWindowSize(
                    ImVec2(360.0f, 640.0f),
                    ImGuiCond_Appearing
                );
                ImGui::SetNextWindowCollapsed(false, ImGuiCond_Appearing);

                uiRenderer->Prepare(cmdList, panel);
            }
            else {
                uiRenderer->Prepare(cmdList);
            }

            return uiRenderer->TextureAcquires();
        }

        void recordUI(RHICommandList& cmdList) override {
            uiRenderer->Record(cmdList);
        }

        WorldSession& session() { return document->Session(); }

        void show(WorldSession& next) {
            drawn = &next;
            DrawSession(next.Render());
            showDrawnCamera();
        }

        void showDrawnCamera() {
            static_cast<ViewCamera&>(Camera()).Snapshot() = drawn->Camera();
        }

        // the image fills the window; the Game tab shows it with no input
        void drawViewport() {
            viewport.reset();
            const auto sceneViewId = SceneViewID();
            if(sceneViewId == 0) {
                sceneView->DrawImage(0, Vec2{}, false);

                return;
            }

            const auto* main = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(main->WorkPos);
            ImGui::SetNextWindowSize(main->WorkSize);
            ImGui::PushStyleVar(
                ImGuiStyleVar_WindowPadding,
                ImVec2(0.0f, 0.0f)
            );
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
            constexpr auto Flags = ImGuiWindowFlags_NoDecoration |
                                   ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoBringToFrontOnFocus |
                                   ImGuiWindowFlags_NoBackground;
            if(ImGui::Begin("Viewport", nullptr, Flags)) {
                const auto size = ImGui::GetContentRegionAvail();
                viewport = sceneView->DrawImage(
                    sceneViewId,
                    Vec2{size.x, size.y},
                    tab == ViewTab::Scene
                );
            }
            else {
                sceneView->DrawImage(0, Vec2{}, false);
            }
            ImGui::End();
            ImGui::PopStyleVar(2);

            if(viewport) {
                SetSceneViewSize(
                    static_cast<u32>(viewport->size.x),
                    static_cast<u32>(viewport->size.y)
                );
            }
        }

        void lock(GameSession* playing) {
            gameExposures = PortExposures(Port());
            sceneView->Editor().SetReadOnly(playing ? Str(PlayLock) : Str{});
            panelDirty = true;
            if(playing != nullptr)
                exposeGame(*playing);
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

        void refreshReports() {
            sceneReport.path = toUTF8String(document->Path());
            sceneReport.dirty = document->Dirty();
            consoleReport = ConsoleReport{
                .trace = count(LogLevel::Trace),
                .debug = count(LogLevel::Debug),
                .info = count(LogLevel::Info),
                .warn = count(LogLevel::Warn),
                .error = count(LogLevel::Error),
                .fatal = count(LogLevel::Fatal),
                .lines = static_cast<u32>(console->Lines().size()),
            };
        }

        void refreshView() {
            viewReport = ViewReport{
                .tab = tab,
                .playing = requests->Playing() != nullptr,
                .x = viewport ? viewport->origin.x : 0.0f,
                .y = viewport ? viewport->origin.y : 0.0f,
                .width = viewport ? viewport->size.x : 0.0f,
                .height = viewport ? viewport->size.y : 0.0f,
                .visible = viewport.has_value()
            };
        }

        void refreshGame(const GameSession& playing) {
            gameReport = GameReport{
                .timeScale = playing.TimeScale(),
                .paused = playing.Paused(),
                .ticks = playing.GetWorld().Ticks()
            };
        }

        void exposeGame(GameSession& playing) {
            gameExposures.Expose(
                "game",
                PropertyTarget(
                    [this, &playing]() -> const void* {
                        refreshGame(playing);

                        return &gameReport;
                    },
                    [this, &playing]() -> void* {
                        refreshGame(playing);

                        return &gameReport;
                    },
                    *getDesc<GameReport>()
                ),
                [this, &playing] {
                    playing.SetTimeScale(gameReport.timeScale);
                    playing.SetPaused(gameReport.paused);
                    refreshGame(playing);
                }
            );
        }

        u32 count(LogLevel level) const {
            return static_cast<u32>(console->Count(level));
        }

        void exposeToPort(CommandPort& port) {
            exposures = PortExposures(&port);
            exposures.Expose(
                "scene",
                PropertyTarget(
                    [this]() -> const void* {
                        refreshReports();

                        return &sceneReport;
                    },
                    []() -> void* {
                        throw std::runtime_error(
                            "scene is read-only: open_scene, save_scene_as "
                            "and discard change it"
                        );
                    },
                    *getDesc<SceneReport>()
                )
            );
            exposures.Expose(
                "view",
                PropertyTarget(
                    [this]() -> const void* {
                        refreshView();

                        return &viewReport;
                    },
                    []() -> void* {
                        throw std::runtime_error(
                            "view is read-only: set_tab, play and stop change "
                            "it"
                        );
                    },
                    *getDesc<ViewReport>()
                )
            );
            exposures.Expose(
                "console",
                PropertyTarget(
                    [this]() -> const void* {
                        refreshReports();

                        return &consoleReport;
                    },
                    [this]() -> void* {
                        refreshReports();

                        return &consoleReport;
                    },
                    *getDesc<ConsoleReport>()
                ),
                [this] {
                    if(consoleReport.clear)
                        console->Clear();
                    refreshReports();
                }
            );

            // a held loop runs no frame, so a queued verb answers when the
            // loop runs again
            port.RegisterVerb(
                "open_scene",
                {"path"},
                [this](const DOM::Value& args, Reply reply) {
                    const auto path = args.get<Str>("path");
                    if(!path || path->empty()) {
                        reply.Error("\"path\" is missing or not a string");

                        return;
                    }
                    push(OpenScene{toPath(*path)}, std::move(reply));
                }
            );
            port.RegisterVerb(
                "discard",
                {},
                [this](const DOM::Value&, Reply reply) {
                    push(DiscardEdits{}, std::move(reply));
                }
            );
            port.RegisterVerb(
                "play",
                {"paused"},
                [this](const DOM::Value& args, Reply reply) {
                    const auto* paused = args.at("paused");
                    if(paused != nullptr && !args.get<bool>("paused")) {
                        reply.Error("\"paused\" is not a boolean");

                        return;
                    }
                    push(
                        StartPlay{
                            .paused = args.get<bool>("paused").value_or(false)
                        },
                        std::move(reply)
                    );
                }
            );
            port.RegisterVerb(
                "stop",
                {},
                [this](const DOM::Value&, Reply reply) {
                    push(StopPlay{}, std::move(reply));
                }
            );
            // answers at once: it cannot fail, and a held loop queues as
            // many as it likes
            port.RegisterVerb(
                "set_tab",
                {"tab"},
                [this](const DOM::Value& args, Reply reply) {
                    const auto name = args.get<Str>("tab");
                    const auto next =
                        name ? enumFromName<ViewTab>(*name) : std::nullopt;
                    if(!next) {
                        reply.Error("\"tab\" is Scene or Game");

                        return;
                    }
                    requests->Push(ShowTab{*next}, {});
                    DOM::Table result;
                    result.emplace("tab", DOM::Value(Str(enumName(*next))));
                    reply.Ok(std::move(result));
                }
            );
            port.RegisterVerb(
                "save_scene",
                {},
                [this](const DOM::Value&, Reply reply) {
                    answerSave(document->Save(), std::move(reply));
                }
            );
            port.RegisterVerb(
                "save_scene_as",
                {"path"},
                [this](const DOM::Value& args, Reply reply) {
                    const auto path = args.get<Str>("path");
                    if(!path || path->empty()) {
                        reply.Error("\"path\" is missing or not a string");

                        return;
                    }
                    answerSave(
                        document->SaveAs(toPath(*path)),
                        std::move(reply)
                    );
                }
            );
        }

        void push(SessionRequest request, Reply reply) {
            requests->Push(
                std::move(request),
                [this, reply = std::move(reply)](const Str& error) mutable {
                    answer(error, std::move(reply));
                }
            );
        }

        void answerSave(const std::expected<void, Str>& saved, Reply reply) {
            if(!saved) {
                LOG_ERROR("Editor", "cannot save: {}", saved.error());
                reply.Error(saved.error());

                return;
            }
            answer({}, std::move(reply));
        }

        void answer(const Str& error, Reply reply) {
            if(!error.empty()) {
                reply.Error(error);

                return;
            }

            DOM::Table result;
            result.emplace("path", DOM::Value(toUTF8String(document->Path())));
            reply.Ok(std::move(result));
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

    // clang-format off
    CROWY_STRUCT(SceneReport)
        .AddProperty("path", &SceneReport::path)
        .AddProperty("dirty", &SceneReport::dirty)
    CROWY_STRUCT_END(SceneReport)

    CROWY_STRUCT(ViewReport)
        .AddProperty("tab", &ViewReport::tab)
        .AddProperty("playing", &ViewReport::playing)
        .AddProperty("x", &ViewReport::x)
        .AddProperty("y", &ViewReport::y)
        .AddProperty("width", &ViewReport::width)
        .AddProperty("height", &ViewReport::height)
        .AddProperty("visible", &ViewReport::visible)
    CROWY_STRUCT_END(ViewReport)

    CROWY_STRUCT(GameReport)
        .AddProperty("timeScale", &GameReport::timeScale)
        .AddProperty("paused", &GameReport::paused)
        .AddProperty("ticks", &GameReport::ticks)
    CROWY_STRUCT_END(GameReport)

    CROWY_STRUCT(ConsoleReport)
        .AddProperty("trace", &ConsoleReport::trace)
        .AddProperty("debug", &ConsoleReport::debug)
        .AddProperty("info", &ConsoleReport::info)
        .AddProperty("warn", &ConsoleReport::warn)
        .AddProperty("error", &ConsoleReport::error)
        .AddProperty("fatal", &ConsoleReport::fatal)
        .AddProperty("lines", &ConsoleReport::lines)
        .AddProperty("clear", &ConsoleReport::clear)
    CROWY_STRUCT_END(ConsoleReport)
    // clang-format on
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
