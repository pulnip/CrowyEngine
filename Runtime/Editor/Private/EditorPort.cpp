#include "EditorPort.hpp"

#include <stdexcept>
#include <utility>

#include "ClassRegistry.hpp"
#include "DOM.hpp"
#include "EnumUtil.hpp"
#include "PathUtil.hpp"
#include "PropertyTarget.hpp"

namespace
{
    constexpr Crowy::CStr ModalRefusal =
        "a dialog is open: answer it first, it holds Panel";
}

namespace Crowy
{
    void EditorPort::Expose(CommandPort& commandPort) {
        port = &commandPort;
        exposures = PortExposures(port);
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
                        "view is read-only: set_tab, set_mode, play and "
                        "stop change it"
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
                    control.Console().Clear();
                control.ConsoleView().SetMinimum(consoleReport.filter);
                refreshReports();
            }
        );

        // a held loop runs no frame, so a queued verb answers when the
        // loop runs again
        commandPort.RegisterVerb(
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
        commandPort.RegisterVerb(
            "discard",
            {},
            [this](const DOM::Value&, Reply reply) {
                push(DiscardEdits{}, std::move(reply));
            }
        );
        commandPort.RegisterVerb(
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
        commandPort
            .RegisterVerb("stop", {}, [this](const DOM::Value&, Reply reply) {
                push(StopPlay{}, std::move(reply));
            });
        // answers at once: it cannot fail, and a held loop queues as
        // many as it likes
        commandPort.RegisterVerb(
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
                control.Requests().Push(ShowTab{*next}, {});
                DOM::Table result;
                result.emplace("tab", DOM::Value(Str(enumName(*next))));
                reply.Ok(std::move(result));
            }
        );
        // the frame's input polling does what the change asks of it
        commandPort.RegisterVerb(
            "set_mode",
            {"mode"},
            [this](const DOM::Value& args, Reply reply) {
                const auto name = args.get<Str>("mode");
                const auto next =
                    name ? enumFromName<EditorMode>(*name) : std::nullopt;
                if(!next) {
                    reply.Error("\"mode\" is Explore, Peek or Panel");

                    return;
                }
                if(*next != EditorMode::Panel && control.ModalUp()) {
                    reply.Error(ModalRefusal);

                    return;
                }
                control.SetMode(*next);
                DOM::Table result;
                result.emplace("mode", DOM::Value(Str(enumName(*next))));
                reply.Ok(std::move(result));
            }
        );
        commandPort
            .RegisterVerb("escape", {}, [this](const DOM::Value&, Reply reply) {
                if(control.ModalUp()) {
                    reply.Error(ModalRefusal);

                    return;
                }
                const auto action = control.Escape();
                DOM::Table result;
                result.emplace("action", DOM::Value(Str(enumName(action))));
                result.emplace(
                    "mode",
                    DOM::Value(Str(enumName(control.Mode())))
                );
                reply.Ok(std::move(result));
            });
        commandPort.RegisterVerb(
            "save_scene",
            {},
            [this](const DOM::Value&, Reply reply) {
                answerSave(control.Save(), std::move(reply));
            }
        );
        commandPort.RegisterVerb(
            "save_scene_as",
            {"path", "overwrite"},
            [this](const DOM::Value& args, Reply reply) {
                const auto path = args.get<Str>("path");
                if(!path || path->empty()) {
                    reply.Error("\"path\" is missing or not a string");

                    return;
                }
                const bool overwrite =
                    args.get<bool>("overwrite").value_or(false);
                answerSave(
                    control.SaveAs(toPath(*path), overwrite),
                    std::move(reply)
                );
            }
        );
    }

    void EditorPort::SetGame(GameSession* playing) {
        gameExposures = PortExposures(port);
        if(playing != nullptr)
            exposeGame(*playing);
    }

    void EditorPort::refreshReports() {
        control.Console().Drain();
        const auto& document = control.Document();
        sceneReport.path = toUTF8String(document.Path());
        sceneReport.dirty = document.Dirty();
        consoleReport = ConsoleReport{
            .trace = count(LogLevel::Trace),
            .debug = count(LogLevel::Debug),
            .info = count(LogLevel::Info),
            .warn = count(LogLevel::Warn),
            .error = count(LogLevel::Error),
            .fatal = count(LogLevel::Fatal),
            .lines = static_cast<u32>(control.Console().Lines().size()),
            .filter = control.ConsoleView().Minimum()
        };
    }

    void EditorPort::refreshView() {
        const auto& viewport = control.Viewport();
        viewReport = ViewReport{
            .tab = control.Tab(),
            .mode = control.Mode(),
            .playing = control.Requests().Playing() != nullptr,
            .x = viewport ? viewport->origin.x : 0.0f,
            .y = viewport ? viewport->origin.y : 0.0f,
            .width = viewport ? viewport->size.x : 0.0f,
            .height = viewport ? viewport->size.y : 0.0f,
            .visible = viewport.has_value()
        };
    }

    void EditorPort::refreshGame(const GameSession& playing) {
        gameReport = GameReport{
            .timeScale = playing.TimeScale(),
            .paused = playing.Paused(),
            .ticks = playing.GetWorld().Ticks()
        };
    }

    void EditorPort::exposeGame(GameSession& playing) {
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

    void EditorPort::push(SessionRequest request, Reply reply) {
        control.Requests().Push(
            std::move(request),
            [this,
             reply = std::move(reply)](const Str& error, Refusal) mutable {
                answer(error, std::move(reply));
            }
        );
    }

    void EditorPort::answerSave(
        const std::expected<void, Str>& saved,
        Reply reply
    ) {
        if(!saved) {
            reply.Error(saved.error());

            return;
        }
        answer({}, std::move(reply));
    }

    void EditorPort::answer(const Str& error, Reply reply) {
        if(!error.empty()) {
            reply.Error(error);

            return;
        }

        DOM::Table result;
        result.emplace(
            "path",
            DOM::Value(toUTF8String(control.Document().Path()))
        );
        reply.Ok(std::move(result));
    }

    u32 EditorPort::count(LogLevel level) {
        return static_cast<u32>(control.Console().Count(level));
    }

    // clang-format off
    CROWY_STRUCT(SceneReport)
        .AddProperty("path", &SceneReport::path)
        .AddProperty("dirty", &SceneReport::dirty)
    CROWY_STRUCT_END(SceneReport)

    CROWY_STRUCT(ViewReport)
        .AddProperty("tab", &ViewReport::tab)
        .AddProperty("mode", &ViewReport::mode)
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
        .AddProperty("filter", &ConsoleReport::filter)
        .AddProperty("clear", &ConsoleReport::clear)
    CROWY_STRUCT_END(ConsoleReport)
    // clang-format on
}
