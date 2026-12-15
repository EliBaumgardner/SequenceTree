#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/RowList.h>

#include "Core/Script/ScriptCompiler.h"
#include "Processor/Channels/BridgeCommands.h"
#include "Processor/Document/Rules/ProjectWorkspaceSync.h"
#include "RulesDebugSession.h"

#include <cstdint>
#include <functional>
#include <vector>

/*
    The Errors pane of the rules window's bottom drawer, in two parts. First every error the
    compiler found in the rule being edited and every warning the type checker gave about it, one
    row each, with the message, where in the text it is and the rule's name; that part replaces
    itself each time the rule is compiled. Then the
    faults that stopped the playing script: why it stopped, then the function and line it was in
    and each caller out to main. The same fault again only raises its count, and faults of a script
    that has since been replaced are cleared. Clicking any row asks the owner to take the editor to
    that place. It also words every problem, by the workspace file each is in, as a structured
    report for the workspace's diagnostics file, with the compile errors and the checker's warnings
    in lists of their own.

    RulesBottomPanel owns it and hands it compile results and faults, with the debug session that
    places a fault's functions and lines in the rule its script came from.
*/

class ErrorLogPane : public juce::Component
{
public:

    struct Location;
    struct CompileProblem;
    struct Fault;

    ErrorLogPane();

    void resized() override;

    void showDiagnostics (int ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics);
    void clearStaleFaults(std::uint64_t liveGeneration);
    void rebuildRows     ();

    int addFault(const BridgeCommands::RuntimeFaultCommand& command, const RulesDebugSession& session, const juce::String& ruleName);

    juce::var problemReport(const ProjectWorkspaceSync& workspace) const;

    juce::Array<juce::var> compileEntries(const ProjectWorkspaceSync& workspace, ScriptDiagnostic::Severity severity) const;
    juce::Array<juce::var> faultEntries  (const ProjectWorkspaceSync& workspace) const;

    static juce::String faultReason(const ScriptFault& fault);

    struct Location
    {
        int ruleId = -1;
        int line   = 1;
        int column = 1;
    };

    struct CompileProblem
    {
        ArsNovaUI::RowList::Row row;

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

    ArsNovaUI::RowList rowList;

    std::vector<CompileProblem> compileProblems;
    std::vector<Fault>          faults;
    std::vector<Location>       locations;

private:

    void addFaultRows(const Fault& fault);
    void addFrameRows(const Fault& fault);
};
