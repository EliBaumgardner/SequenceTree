#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Editors/LogConsoleView.h>

#include "Processor/Channels/BridgeCommands.h"
#include "RulesDebugSession.h"

#include <functional>

/*
    The Console pane of the rules window's bottom drawer: what scripts print while they play, the
    start, steps and end of each walk when asked to follow playback, and what the window and
    playback report - a script published or failing to compile, playback starting and stopping,
    notes dropped or late, a fault. A print arrives in pieces and is shown as one line once it ends,
    its text read back from the script's debug table. Chips along the top choose which of the three
    streams are kept, and the pane can be cleared or paused. A fault's line can be clicked to ask
    for the Errors pane.

    RulesBottomPanel owns it, hands it each command from the audio thread with the debug session to
    read them by, and turns its requests into drawer changes; the pane knows no other pane.
*/

class ScriptConsolePane : public juce::Component
{
public:

    ScriptConsolePane();

    void resized() override;

    void addCommand(const BridgeCommands::ConsoleCommand& command, const RulesDebugSession& session);
    void addReport (const ArsNovaUI::LogConsoleView::Entry& entry);

    static constexpr int toolbarHeight = 22;
    static constexpr int toolbarWidth  = 300;

    static constexpr const char* scriptCategory = "script";

    std::function<void(int)> onOpenErrorLogRequested;

    ArsNovaUI::ButtonPane     toolbar;
    ArsNovaUI::LogConsoleView log;

    juce::String pendingLine;

    bool showUser      = true;
    bool showRuntime   = false;
    bool showLifecycle = true;
    bool paused        = false;

private:

    void configureToolbar();
    void addPrint        (const BridgeCommands::ConsoleCommand& command, const RulesDebugSession& session);
    void addTrace        (const BridgeCommands::ConsoleCommand& command);

    juce::String pieceText(const BridgeCommands::ConsoleCommand& command, const RulesDebugSession& session) const;
};
