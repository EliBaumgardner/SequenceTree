module;

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;

ScriptReporter::ScriptReporter(AudioUIBridge& audioBridge)
    : bridge(audioBridge)
{
}

int ScriptReporter::advance(int) noexcept [[clang::nonblocking]]
{
    return -1;
}

double ScriptReporter::noteDuration(int) noexcept [[clang::nonblocking]]
{
    return 0;
}

void ScriptReporter::playNote(const ScriptNote&) noexcept [[clang::nonblocking]]
{
}

void ScriptReporter::logConsole(const ScriptConsoleEvent& event) noexcept [[clang::nonblocking]]
{
    BridgeCommands::ConsoleCommand command { BridgeCommands::ConsoleKind::Print, event.kind, event.scriptGeneration, runId, traversalId, event.nodeId };

    std::optional<std::uint64_t> textStart;

    if (bridge.delivery == CommandDelivery::Record) {
        return;
    }

    textStart = bridge.consoleText.write(event.text);

    if (textStart.has_value()) {
        command.textLength = static_cast<int>(event.text.size());
    }
    else {
        command.printKind = ScriptPrintKind::Throttled;
        textStart         = bridge.consoleText.write({});
    }

    command.textStart = textStart.value_or(0);
    command.sequence  = bridge.audioSequence++;

    bridge.console.push(command);
}

void ScriptReporter::reportFault(const ScriptFault& fault) noexcept [[clang::nonblocking]]
{
    const std::uint64_t sequence = bridge.audioSequence++;

    const BridgeCommands::RuntimeFaultCommand command { fault, runId, traversalId, sequence };

    bridge.faults.push(command);
}
