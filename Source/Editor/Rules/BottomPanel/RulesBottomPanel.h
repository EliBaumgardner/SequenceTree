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
    The drawer along the bottom of the rules window and the panes in it, and the one place they
    meet: no pane knows another pane or the window. Thirty times a second it empties the audio
    thread's print and fault queues into the Console and Errors panes in the order they happened,
    reading each printed line's text from the bridge and placing each fault in the rule its script
    came from, which it remembers for each script playback has been given; a new fault
    raises the Errors count and puts a line in the Console that opens the Errors pane. It asks the
    audio thread to report each walk's steps only while the Console is open on its Runtime stream.
    The Console also notes when playback starts and stops, when playback dropped or delayed notes,
    and when the rule being edited stops compiling or its error count changes.

    The status line shows the window's compile result unless the playing script has faulted, and
    clicking it opens the Errors pane when there is a problem and the Console otherwise. Each
    published script is logged and clears the faults of the script it replaced.

    The Terminal pane's shell starts the first time its tab is shown, which opens the patch's
    workspace folder; from then on, twice a second at most, the current problems and the Console's
    recent lines are written into that folder for the tools run there. Rules the workspace changed
    are noted in the Console, and the Terminal tab shows activity while its shell runs behind
    another pane. The shell belongs to the processor, so it keeps running when the window closes.

    TraversalRulesWindow owns it, lays it out at the height its drawer asks for, writes the caret
    text and takes the editor to an error's place when the Errors pane asks.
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
