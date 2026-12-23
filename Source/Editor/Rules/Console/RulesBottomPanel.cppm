export module SequenceTree.Editor:RulesBottomPanel;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :ErrorLogPane;
import :ProjectTerminalPane;
import :RulesDebugSession;
import :ScriptConsolePane;

/*
    RulesBottomPanel fills the Console, Errors and Terminal panes at the bottom of
    TraversalRulesWindow. RulesBottomPanel::drainBridge reads script output and faults from
    AudioUIBridge in playback order. Selecting a fault in the console opens its details in
    ErrorLogPane. A fault can arrive after another script has replaced the one that failed;
    RulesDebugSession still names its rule, and only a fault of a script it no longer remembers is
    dropped.

    Once the user opens the terminal workspace, RulesBottomPanel::exportReports writes recent
    output and diagnostics there for tools that read the rule files.
*/

export class RulesBottomPanel : public juce::Component,
                         private juce::Timer
{
public:

    RulesBottomPanel(TraversalRuleState& ruleState, ActiveRulePublisher& activeRule, AudioUIBridge& audioBridge, const std::atomic<bool>& isPlaying, ProjectWorkspaceSync& workspace, KitUI::TerminalSession& terminalSession);
    ~RulesBottomPanel() override;

    void resized() override;

    void showCompileResult(int ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics);
    void showStatus       (const juce::String& text, KitUI::BottomDrawer::StatusTone tone);
    void drainBridge      ();
    void exportReports    ();

    static constexpr int consoleTab       = 0;
    static constexpr int errorsTab        = 1;
    static constexpr int terminalTab      = 2;
    static constexpr int drainIntervalMs  = 33;
    static constexpr int exportIntervalMs = 500;
    static constexpr int consoleTailLines = 200;

    std::function<void()> onScriptPublished;

    RulesDebugSession debugSession;

    ScriptConsolePane   consolePane;
    ErrorLogPane        errorLogPane;
    ProjectTerminalPane terminalPane;

    KitUI::BottomDrawer drawer;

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

    TraversalRuleState&   traversalRuleState;
    ActiveRulePublisher&  activeRule;
    AudioUIBridge&        bridge;
    ProjectWorkspaceSync& workspaceSync;

    const std::atomic<bool>& playing;

    struct ConsoleLine
    {
        BridgeCommands::ConsoleCommand command;

        juce::String text;
    };

    std::vector<ConsoleLine>                         drainedConsole;
    std::vector<BridgeCommands::RuntimeFaultCommand> drainedFaults;

    juce::String compileStatus;

    KitUI::BottomDrawer::StatusTone compileTone = KitUI::BottomDrawer::StatusTone::Neutral;

    int compileErrorCount = 0;

    juce::uint32 lastExportMs = 0;

    bool exportPending = false;
    bool wasPlaying    = false;
};
