module;

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <map>
#include <vector>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

ErrorLogPane::ErrorLogPane()
{
    rowList.emptyText = "No problems in this rule";

    rowList.onRowClicked = [this](int row) {
        const int locationCount = static_cast<int>(locations.size());

        if (row >= 0 && row < locationCount && onNavigateToLocation != nullptr) {
            const size_t locationIndex = static_cast<size_t>(row);

            onNavigateToLocation(locations[locationIndex]);
        }
    };

    viewport.setViewedComponent(&rowList, false);
    viewport.setScrollBarsShown(true, false);

    addAndMakeVisible(viewport);
}

void ErrorLogPane::resized()
{
    int minimumHeight = 0;
    int listWidth     = 0;
    int listHeight    = 0;

    viewport.setBounds(getLocalBounds());

    minimumHeight         = viewport.getMaximumVisibleHeight();
    listWidth             = viewport.getMaximumVisibleWidth();
    listHeight            = juce::jmax(minimumHeight, rowList.getHeight());
    rowList.minimumHeight = minimumHeight;

    rowList.setSize(listWidth, listHeight);

    rowList.layoutRows();
}

void ErrorLogPane::showDiagnostics(int ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics)
{
    compileProblems.clear();

    for (const ScriptDiagnostic& diagnostic : diagnostics) {
        const juce::String detailText = "Ln " + juce::String(diagnostic.line) + ":" + juce::String(diagnostic.column);
        const juce::String message    = juce::String(diagnostic.message);

        juce::String messageText = message;

        const Location location { ruleId, diagnostic.line, diagnostic.column };

        ArsNovaUI::RowList::Row row;

        if (diagnostic.severity == ScriptDiagnostic::Severity::Warning) {
            messageText = "warning: " + messageText;
        }

        row.style     = ArsNovaUI::RowList::RowStyle::Item;
        row.badgeTone = ArsNovaUI::RowList::BadgeTone::Strong;
        row.text      = messageText;
        row.detail    = detailText;
        row.badge     = ruleName;

        compileProblems.push_back({ row, message, location, diagnostic.severity });
    }

    rebuildRows();
}

void ErrorLogPane::clearStaleFaults(std::uint64_t liveGeneration)
{
    const auto isStale = [liveGeneration](const Fault& fault) { return fault.command.fault.scriptGeneration != liveGeneration; };

    const std::size_t removedCount = std::erase_if(faults, isStale);

    if (removedCount > 0) {
        rebuildRows();
    }
}

void ErrorLogPane::rebuildRows()
{
    rowList.rows.clear();
    locations.clear();

    rowList.hoveredRow = -1;

    for (const CompileProblem& problem : compileProblems) {
        rowList.rows.push_back(problem.row);
        locations.push_back(problem.location);
    }

    for (const Fault& fault : faults) {
        addFaultRows(fault);
    }

    resized();

    repaint();
}

int ErrorLogPane::addFault(const BridgeCommands::RuntimeFaultCommand& command, const RulesDebugSession& session, const juce::String& ruleName)
{
    const ScriptFault& fault = command.fault;

    const auto isSameFault = [&fault](const Fault& known) {
        return known.command.fault.scriptGeneration == fault.scriptGeneration && known.command.fault.kind == fault.kind
               && known.command.fault.frames[0].line == fault.frames[0].line;
    };

    const auto known      = std::ranges::find_if(faults, isSameFault);
    const int  knownIndex = static_cast<int>(std::distance(faults.begin(), known));

    Fault added { command, {}, ruleName };

    if (known != faults.end()) {
        ++known->repeatCount;

        return knownIndex;
    }

    added.frames = session.framesOf(fault);

    if (static_cast<int>(faults.size()) >= maxFaults) {
        faults.erase(faults.begin());
    }

    faults.push_back(added);

    return static_cast<int>(faults.size()) - 1;
}

juce::var ErrorLogPane::problemReport(const ProjectWorkspaceSync& workspace) const
{
    const juce::DynamicObject::Ptr report = new juce::DynamicObject();

    report->setProperty("compileErrors", compileEntries(workspace, ScriptDiagnostic::Severity::Error));
    report->setProperty("compileWarnings", compileEntries(workspace, ScriptDiagnostic::Severity::Warning));
    report->setProperty("runtimeFaults", faultEntries(workspace));

    return juce::var(report.get());
}

juce::Array<juce::var> ErrorLogPane::compileEntries(const ProjectWorkspaceSync& workspace, ScriptDiagnostic::Severity severity) const
{
    juce::Array<juce::var> entries;

    for (const CompileProblem& problem : compileProblems) {
        const Location& location = problem.location;

        const juce::String rulePath = workspace.relativePathOf(location.ruleId);
        const juce::String message  = problem.message;

        if (problem.severity == severity) {
            entries.add(juce::JSONUtils::makeObject({ { "file", rulePath }, { "line", location.line }, { "column", location.column }, { "message", message } }));
        }
    }

    return entries;
}

juce::Array<juce::var> ErrorLogPane::faultEntries(const ProjectWorkspaceSync& workspace) const
{
    juce::Array<juce::var> runtimeFaults;

    for (const Fault& fault : faults) {
        const juce::String reason = faultReason(fault.command.fault);

        juce::Array<juce::var> calls;

        for (const RulesDebugSession::Frame& frame : fault.frames) {
            const juce::String rulePath = workspace.relativePathOf(frame.ruleId);

            calls.add(juce::JSONUtils::makeObject({ { "function", frame.functionName }, { "file", rulePath }, { "line", frame.line } }));
        }

        runtimeFaults.add(juce::JSONUtils::makeObject({ { "reason", reason }, { "rule", fault.ruleName }, { "repeatCount", fault.repeatCount }, { "calls", calls } }));
    }

    return runtimeFaults;
}

juce::String ErrorLogPane::faultReason(const ScriptFault& fault)
{
    const juce::String message { juce::CharPointer_UTF8(fault.message.data()) };

    switch (fault.kind) {
        case ScriptFaultKind::StepBudgetExceeded: return "Ran too many steps in one call - an endless loop?";
        case ScriptFaultKind::MemoryExceeded:     return "Took more memory in one call than a script may use";
        case ScriptFaultKind::None:               break;

        case ScriptFaultKind::RuntimeError: {
            if (message.startsWith("rule:")) {
                return message.fromFirstOccurrenceOf(":", false, false).fromFirstOccurrenceOf(":", false, false).trimStart();
            }

            return message;
        }
    }

    return "The script stopped";
}

void ErrorLogPane::addFaultRows(const Fault& fault)
{
    juce::String reason = faultReason(fault.command.fault);

    ArsNovaUI::RowList::Row heading;

    Location headingLocation;

    if (fault.repeatCount > 1) {
        reason << " - " << juce::String(fault.repeatCount) << "x";
    }

    heading.style     = ArsNovaUI::RowList::RowStyle::Emphasised;
    heading.badgeTone = ArsNovaUI::RowList::BadgeTone::Strong;
    heading.text      = reason;
    heading.badge     = fault.ruleName;

    if (! fault.frames.empty()) {
        heading.detail  = "Ln " + juce::String(fault.frames.front().line);
        headingLocation = { fault.frames.front().ruleId, fault.frames.front().line, 1 };
    }

    rowList.rows.push_back(heading);
    locations.push_back(headingLocation);

    addFrameRows(fault);
}

void ErrorLogPane::addFrameRows(const Fault& fault)
{
    for (std::size_t depth = 0; depth < fault.frames.size(); ++depth) {
        const RulesDebugSession::Frame& frame = fault.frames[depth];

        juce::String framePrefix = "called from ";

        ArsNovaUI::RowList::Row frameRow;

        if (depth == 0) {
            framePrefix = "at ";
        }

        frameRow.depth  = 1;
        frameRow.text   = framePrefix + frame.functionName + "()";
        frameRow.detail = "Ln " + juce::String(frame.line);

        rowList.rows.push_back(frameRow);
        locations.push_back({ frame.ruleId, frame.line, 1 });
    }
}
