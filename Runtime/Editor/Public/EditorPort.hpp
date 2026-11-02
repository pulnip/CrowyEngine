#pragma once

#include <expected>
#include <filesystem>
#include <optional>

#include "CommandPort.hpp"
#include "ConsoleLog.hpp"
#include "ConsolePanel.hpp"
#include "EditorModes.hpp"
#include "GameSession.hpp"
#include "LogDefinitions.hpp"
#include "Primitives.hpp"
#include "SceneDocument.hpp"
#include "SceneViewEditor.hpp"
#include "Semantics.hpp"
#include "SessionRequests.hpp"

namespace Crowy
{
    // the `scene` target
    struct SceneReport {
        Str path;
        bool dirty = false;
    };

    // the `console` target: lines held per level and the panel's minimum
    // level; a write of clear empties the store and reads back false
    struct ConsoleReport {
        u32 trace = 0;
        u32 debug = 0;
        u32 info = 0;
        u32 warn = 0;
        u32 error = 0;
        u32 fatal = 0;
        u32 lines = 0;
        LogLevel filter = LogLevel::Trace;
        bool clear = false;
    };

    // the `view` target: the center view's tab, the mode and where its image
    // is, in window points
    struct ViewReport {
        ViewTab tab = ViewTab::Scene;
        EditorMode mode = EditorMode::Panel;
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

    // What the port's targets and verbs reach of the editor. Everything here
    // survives a swap of the document's session.
    class EditorControl {
    public:
        CROWY_DECLARE_INTERFACE(EditorControl)

        virtual SceneDocument& Document() = 0;
        virtual SessionRequests& Requests() = 0;
        virtual ConsoleLog& Console() = 0;
        virtual ConsolePanel& ConsoleView() = 0;
        virtual ViewTab Tab() const = 0;
        virtual EditorMode Mode() const = 0;
        virtual const std::optional<SceneImage>& Viewport() const = 0;
        virtual bool ModalUp() const = 0;
        // takes effect in the frame's input polling
        virtual void SetMode(EditorMode mode) = 0;
        virtual EscapeAction Escape() = 0;
        // a failure is also logged
        virtual std::expected<void, Str> Save() = 0;
        virtual std::expected<void, Str> SaveAs(
            const std::filesystem::path& file,
            bool overwrite
        ) = 0;
    };

    // The editor's targets and verbs, registered once on the command port.
    // They reach the current session only through the EditorControl.
    class EditorPort {
    private:
        EditorControl& control;
        SceneReport sceneReport;
        ConsoleReport consoleReport;
        ViewReport viewReport;
        GameReport gameReport;
        CommandPort* port = nullptr;
        // after the reports their callbacks reach
        PortExposures exposures;
        PortExposures gameExposures;

    public:
        explicit EditorPort(EditorControl& control)
            : control(control) {}

        void Expose(CommandPort& commandPort);
        // the `game` target for the Play session, or none
        void SetGame(GameSession* playing);

    private:
        void refreshReports();
        void refreshView();
        void refreshGame(const GameSession& playing);
        void exposeGame(GameSession& playing);
        void push(SessionRequest request, Reply reply);
        void answerSave(const std::expected<void, Str>& saved, Reply reply);
        void answer(const Str& error, Reply reply);
        u32 count(LogLevel level);
    };
}
