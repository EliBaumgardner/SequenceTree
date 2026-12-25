module SequenceTree.Processor;

ScriptReporter::ScriptReporter(BridgeWriter& writer)
    : writer(writer)
{
}

AdvanceResult ScriptReporter::advance(int) noexcept [[clang::nonblocking]]
{
    return AdvanceRefused {};
}

double ScriptReporter::noteDuration(NodeInfo::Id) noexcept [[clang::nonblocking]]
{
    return 0;
}

void ScriptReporter::playNote(const ScriptNote&) noexcept [[clang::nonblocking]]
{
}

void ScriptReporter::logConsole(const ScriptConsoleEvent& event) noexcept [[clang::nonblocking]]
{
    AudioUIBridge& bridge = writer.bridge;

    BridgeCommands::ConsoleCommand command { BridgeCommands::ConsoleKind::Print, event.kind, event.scriptGeneration, runId, traversalId, event.nodeId };

    std::optional<std::uint64_t> textStart;

    if (writer.delivery == CommandDelivery::Record) {
        return;
    }

    textStart = bridge.consoleText.write(event.text);

    if (textStart.has_value()) {
        command.textLength = static_cast<int>(event.text.size());
    }
    else {
        command.printKind = ScriptPrintKind::Dropped;
        // A lost console message leaves its text in the buffer. Reporting an empty line at the
        // current write position lets the editor release the stranded text even when the buffer
        // is full.
        textStart         = bridge.consoleText.write({});
    }

    command.textStart = textStart.value_or(0);
    command.sequence  = bridge.audioSequence++;

    bridge.console.push(command);
}

void ScriptReporter::reportFault(const ScriptFault& fault) noexcept [[clang::nonblocking]]
{
    const std::uint64_t sequence = writer.bridge.audioSequence++;

    const BridgeCommands::RuntimeFaultCommand command { fault, runId, traversalId, sequence };

    writer.bridge.faults.push(command);
}
