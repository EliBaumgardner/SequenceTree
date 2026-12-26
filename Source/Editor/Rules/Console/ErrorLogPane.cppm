export module SequenceTree.Editor:ErrorLogPane;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :RulesDebugSession;

/*
    ErrorLogPane shows where a rule failed to compile or run and lets the user navigate to the
    affected line. Repeated playback failures of the same kind on the same line of one compiled
    version share a count so earlier errors remain visible.
*/

export class ErrorLogPane : public juce::Component
{
public:

    ErrorLogPane();

    void resized() override;

    void showDiagnostics (std::optional<int> ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics);
    void clearStaleFaults(std::uint64_t liveGeneration);
    void rebuildRows     ();

    int addFault(const BridgeCommands::RuntimeFaultCommand& command, const RulesDebugSession& session, const juce::String& ruleName);

    juce::var problemReport(const ProjectWorkspaceSync& workspace) const;

    juce::Array<juce::var> compileEntries(const ProjectWorkspaceSync& workspace, ScriptDiagnostic::Severity severity) const;
    juce::Array<juce::var> faultEntries  (const ProjectWorkspaceSync& workspace) const;

    static juce::String faultReason(const ScriptFault& fault);

    struct Location
    {
        std::optional<int> ruleId;

        int line   = 1;
        int column = 1;
    };

    struct CompileProblem
    {
        KitUI::RowList::Row row;

        juce::String message;

        Location location;

        ScriptDiagnostic::Severity severity = ScriptDiagnostic::Severity::Error;
    };

    struct Fault
    {
        BridgeCommands::RuntimeFaultCommand command;

        std::vector<RulesDebugSession::Frame> frames;

        juce::String ruleName;

        int repeatCount = 1;
    };

    static constexpr int maxFaults = 32;

    std::function<void(Location)> onNavigateToLocation;

    juce::Viewport viewport;

    KitUI::RowList rowList;

    std::vector<CompileProblem> compileProblems;
    std::vector<Fault>          faults;
    std::vector<Location>       locations;

private:

    void addFaultRows(const Fault& fault);
    void addFrameRows(const Fault& fault);
};
