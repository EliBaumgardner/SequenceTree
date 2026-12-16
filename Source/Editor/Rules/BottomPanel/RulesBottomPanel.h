#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Bars/BottomDrawer.h>

#include "Processor/AudioModel/AudioSnapshotPublisher.h"
#include "Processor/Channels/AudioUIBridge.h"
#include "Processor/Document/Rules/TraversalRuleState.h"
#include "ErrorLogPane.h"
#include "ProjectTerminalPane.h"
#include "RulesDebugSession.h"
#include "ScriptConsolePane.h"

/*
    RulesBottomPanel connects the Console, Errors and Terminal panes in TraversalRulesWindow.
    RulesBottomPanel::drainBridge reads script output and faults from AudioUIBridge in playback
    order. Selecting a fault in the console opens its details in ErrorLogPane.

    Once the user opens the terminal workspace, RulesBottomPanel::exportReports writes recent
    output and diagnostics there for tools that read the rule files.
*/

class RulesBottomPanel : public juce::Component,
                         private juce::Timer
{
public:

    RulesBottomPanel(TraversalRuleState& ruleState, AudioSnapshotPublisher& publisher, AudioUIBridge& audioBridge, const std::atomic<bool>& isPlaying, ProjectWorkspaceSync& workspace, ArsNovaUI::TerminalSession& terminalSession);
    ~RulesBottomPanel() override;

    void resized() override;

    void showCompileResult(int ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics);
    void showStatus       (const juce::String& text, ArsNovaUI::BottomDrawer::StatusTone tone);
    void drainBridge      ();
    void exportReports    ();

    static constexpr int consoleTab       = 0;
    static constexpr int errorsTab        = 1;
    static constexpr int terminalTab      = 2;
    static constexpr int drainIntervalMs  = 33;
    static constexpr int exportIntervalMs = 500;
    static constexpr int consoleTailLines = 200;

    RulesDebugSession debugSession;

    ScriptConsolePane   consolePane;
    ErrorLogPane        errorLogPane;
    ProjectTerminalPane terminalPane;

    ArsNovaUI::BottomDrawer drawer;

private:

    void timerCallback() override;

    void configureCallbacks();
    void wireWorkspace     ();
    void showFault         (const BridgeCommands::RuntimeFaultCommand& command);
    void deliverDrained    ();
    void reportPlayback    ();
    void scriptPublished   (int ruleId, const ScriptProgram& script);
    void refreshStatus     ();

    juce::String ruleName       (int ruleId) const;
    juce::String readConsoleText(const BridgeCommands::ConsoleCommand& command);

    TraversalRuleState&     traversalRuleState;
    AudioSnapshotPublisher& snapshots;
    AudioUIBridge&          bridge;
    ProjectWorkspaceSync&   workspaceSync;

    const std::atomic<bool>& playing;

    struct ConsoleLine
    {
        BridgeCommands::ConsoleCommand command;

        juce::String text;
    };

    std::vector<ConsoleLine>                         drainedConsole;
    std::vector<BridgeCommands::RuntimeFaultCommand> drainedFaults;

    juce::String compileStatus;

    ArsNovaUI::BottomDrawer::StatusTone compileTone = ArsNovaUI::BottomDrawer::StatusTone::Neutral;

    int compileErrorCount = 0;

    juce::uint32 lastExportMs = 0;

    bool exportPending = false;
    bool wasPlaying    = false;
};
