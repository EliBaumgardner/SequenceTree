#include "ErrorLogPane.h"

#include <algorithm>
#include <iterator>

ErrorLogPane::ErrorLogPane()
{
    ArsNovaUI::IconButton& sendButton = toolbar.addButton("Type every problem into the terminal, ready to send");

    toolbar.look = ArsNovaUI::ButtonPane::Look::Flat;

    sendButton.setText("Send to Terminal");

    sendButton.onClick = [this] {
        if (onSendToTerminal != nullptr) {
            onSendToTerminal();
        }
    };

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

    addAndMakeVisible(toolbar);
    addAndMakeVisible(viewport);
}

void ErrorLogPane::resized()
{
    juce::Rectangle<int> bounds = getLocalBounds();

    int minimumHeight = 0;
    int listWidth     = 0;
    int listHeight    = 0;

    toolbar.setBounds(bounds.removeFromTop(toolbarHeight).withWidth(toolbarWidth));
    viewport.setBounds(bounds);

    minimumHeight         = viewport.getMaximumVisibleHeight();
    listWidth             = viewport.getMaximumVisibleWidth();
    listHeight            = juce::jmax(minimumHeight, rowList.getHeight());
    rowList.minimumHeight = minimumHeight;

    rowList.setSize(listWidth, listHeight);

    rowList.layoutRows();
}

void ErrorLogPane::showDiagnostics(int ruleId, const juce::String& ruleName, const std::vector<ScriptDiagnostic>& diagnostics)
{
    compileRows.clear();
    compileLocations.clear();

    for (const ScriptDiagnostic& diagnostic : diagnostics) {
        const juce::String messageText = juce::String(diagnostic.message);
        const juce::String detailText  = "Ln " + juce::String(diagnostic.line) + ":" + juce::String(diagnostic.column);

        const Location location { ruleId, diagnostic.line, diagnostic.column };

        ArsNovaUI::RowList::Row row;

        row.style     = ArsNovaUI::RowList::RowStyle::Item;
        row.badgeTone = ArsNovaUI::RowList::BadgeTone::Strong;
        row.text      = messageText;
        row.detail    = detailText;
        row.badge     = ruleName;

        compileRows.push_back(row);
        compileLocations.push_back(location);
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
    rowList.rows       = compileRows;
    locations          = compileLocations;
    rowList.hoveredRow = -1;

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
               && known.command.fault.callStack[0] == fault.callStack[0];
    };

    const auto known      = std::ranges::find_if(faults, isSameFault);
    const int  knownIndex = static_cast<int>(std::distance(faults.begin(), known));

    Fault added { command, {}, ruleName };

    if (known != faults.end()) {
        ++known->repeatCount;

        return knownIndex;
    }

    for (int depth = 0; depth < fault.callDepth; ++depth) {
        const int programCounter = fault.callStack[static_cast<std::size_t>(depth)];

        added.frames.push_back(session.frameAt(fault.scriptGeneration, programCounter));
    }

    if (static_cast<int>(faults.size()) >= maxFaults) {
        faults.erase(faults.begin());
    }

    faults.push_back(added);

    return static_cast<int>(faults.size()) - 1;
}

juce::String ErrorLogPane::problemSummary(const ProjectWorkspaceSync& workspace) const
{
    const std::size_t compileCount = compileRows.size();

    juce::String summary = "Please look at these problems in the SequenceTree traversal rules; .sequencetree/diagnostics.json has the details.";

    for (std::size_t index = 0; index < compileCount; ++index) {
        const Location& location = compileLocations[index];

        const juce::String rulePath = workspace.relativePathOf(location.ruleId);

        summary << "\n- " << rulePath << ":" << location.line << ":" << location.column << " " << compileRows[index].text;
    }

    for (const Fault& fault : faults) {
        summary << "\n- " << faultReason(fault.command.fault.kind) << ":";

        for (const RulesDebugSession::Frame& frame : fault.frames) {
            const juce::String rulePath = workspace.relativePathOf(frame.ruleId);

            summary << " " << frame.functionName << "() at " << rulePath << ":" << frame.line;
        }
    }

    return summary;
}

juce::var ErrorLogPane::problemReport(const ProjectWorkspaceSync& workspace) const
{
    const juce::DynamicObject::Ptr report = new juce::DynamicObject();

    report->setProperty("compileErrors", compileErrorEntries(workspace));
    report->setProperty("runtimeFaults", faultEntries(workspace));

    return juce::var(report.get());
}

juce::Array<juce::var> ErrorLogPane::compileErrorEntries(const ProjectWorkspaceSync& workspace) const
{
    const std::size_t compileCount = compileRows.size();

    juce::Array<juce::var> compileErrors;

    for (std::size_t index = 0; index < compileCount; ++index) {
        const Location& location = compileLocations[index];

        const juce::String rulePath = workspace.relativePathOf(location.ruleId);
        const juce::String message  = compileRows[index].text;

        compileErrors.add(juce::JSONUtils::makeObject({ { "file", rulePath }, { "line", location.line }, { "column", location.column }, { "message", message } }));
    }

    return compileErrors;
}

juce::Array<juce::var> ErrorLogPane::faultEntries(const ProjectWorkspaceSync& workspace) const
{
    juce::Array<juce::var> runtimeFaults;

    for (const Fault& fault : faults) {
        const juce::String reason = faultReason(fault.command.fault.kind);

        juce::Array<juce::var> calls;

        for (const RulesDebugSession::Frame& frame : fault.frames) {
            const juce::String rulePath = workspace.relativePathOf(frame.ruleId);

            calls.add(juce::JSONUtils::makeObject({ { "function", frame.functionName }, { "file", rulePath }, { "line", frame.line } }));
        }

        runtimeFaults.add(juce::JSONUtils::makeObject({ { "reason", reason }, { "rule", fault.ruleName }, { "repeatCount", fault.repeatCount }, { "calls", calls } }));
    }

    return runtimeFaults;
}

juce::String ErrorLogPane::faultReason(ScriptFaultKind kind)
{
    switch (kind) {
        case ScriptFaultKind::StepBudgetExceeded: return "Ran too many instructions in one call - an endless loop?";
        case ScriptFaultKind::StackOverflow:      return "Ran out of room on the script's stack";
        case ScriptFaultKind::StackUnderflow:     return "Took a value from an empty stack";
        case ScriptFaultKind::CallDepthExceeded:  return "Calls nested too deeply - endless recursion?";
        case ScriptFaultKind::InvalidFunction:    return "Called a function that does not exist";
        case ScriptFaultKind::InvalidIndex:       return "Read or wrote outside the script's variables";
        case ScriptFaultKind::InvalidInstruction: return "Ran an instruction the player does not know";
        case ScriptFaultKind::None:               break;
    }

    return "The script stopped";
}

void ErrorLogPane::addFaultRows(const Fault& fault)
{
    juce::String reason = faultReason(fault.command.fault.kind);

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
