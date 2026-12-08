#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/RowList.h>

#include "Core/Script/ScriptCompiler.h"
#include "Processor/Channels/BridgeCommands.h"
#include "Processor/Document/ProjectWorkspaceSync.h"
#include "RulesDebugSession.h"

#include <cstdint>
#include <functional>
#include <vector>

/*
    The Errors pane of the rules window's bottom drawer, in two parts. First every error the
    compiler found in the rule being edited, one row each, with the message, where in the text it
    is and the rule's name; that part replaces itself each time the rule is compiled. Then the
    faults that stopped the playing script: why it stopped, then the function and line it was in
    and each caller out to main. The same fault again only raises its count, and faults of a script
    that has since been replaced are cleared. Clicking any row asks the owner to take the editor to
    that place. A button above the rows asks for every problem to be typed into the terminal, and
    it words the problems two ways, by the workspace file each is in: a summary for a person or a
    command-line tool to read, and a structured report for the workspace's diagnostics file.

    RulesBottomPanel owns it and hands it compile results and faults, with the debug session that
    turns a fault's instructions into functions and lines.
*/

class ErrorLogPane : public juce::Component
{
public:

    struct Location;
    struct Fault;

    ErrorLogPane();

    void resized() override;

    void showDiagnostics (int ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics);
    void clearStaleFaults(std::uint64_t liveGeneration);
    void rebuildRows     ();

    int addFault(const BridgeCommands::RuntimeFaultCommand& command, const RulesDebugSession& session, const juce::String& ruleName);

    juce::String problemSummary(const ProjectWorkspaceSync& workspace) const;

    juce::var problemReport(const ProjectWorkspaceSync& workspace) const;

    juce::Array<juce::var> compileErrorEntries(const ProjectWorkspaceSync& workspace) const;
    juce::Array<juce::var> faultEntries       (const ProjectWorkspaceSync& workspace) const;

    static juce::String faultReason(ScriptFaultKind kind);

    struct Location
    {
        int ruleId = -1;
        int line   = 1;
        int column = 1;
    };

    struct Fault
    {
        BridgeCommands::RuntimeFaultCommand command;

        std::vector<RulesDebugSession::Frame> frames;

        juce::String ruleName;

        int repeatCount = 1;
    };

    static constexpr int maxFaults     = 32;
    static constexpr int toolbarHeight = 22;
    static constexpr int toolbarWidth  = 140;

    std::function<void(Location)> onNavigateToLocation;
    std::function<void()>         onSendToTerminal;

    ArsNovaUI::ButtonPane toolbar;

    juce::Viewport viewport;

    ArsNovaUI::RowList rowList;

    std::vector<ArsNovaUI::RowList::Row> compileRows;
    std::vector<Location>                compileLocations;
    std::vector<Fault>                   faults;
    std::vector<Location>                locations;

private:

    void addFaultRows(const Fault& fault);
    void addFrameRows(const Fault& fault);
};
