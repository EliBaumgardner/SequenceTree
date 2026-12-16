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
    ErrorLogPane shows problems in traversal rules. RulesBottomPanel supplies compiler errors and
    warnings for the current edit and faults from scripts that ran during playback.
    RulesDebugSession identifies the rule and source lines responsible for each fault.

    Selecting an entry asks TraversalRulesWindow::goToLocation to show the relevant line in the
    rule editor.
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
