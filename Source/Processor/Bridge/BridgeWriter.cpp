module SequenceTree.Processor;

static void tryAppend(auto& buffer, const auto& entry) noexcept [[clang::nonblocking]]
{
    if (buffer.count >= buffer.entries.size()) {
        return;
    }

    buffer.entries[buffer.count] = entry;
    ++buffer.count;
}

static void swapEraseIf(auto& buffer, auto&& matches) noexcept [[clang::nonblocking]]
{
    for (std::size_t remaining = buffer.count; remaining > 0; --remaining) {
        const std::size_t index = remaining - 1;

        if (!matches(buffer.entries[index])) {
            continue;
        }

        --buffer.count;
        buffer.entries[index] = buffer.entries[buffer.count];
    }
}

BridgeWriter::BridgeWriter(AudioUIBridge& bridge)
    : bridge(bridge)
{
}

void BridgeWriter::pushTrace(BridgeCommands::ConsoleCommand command) noexcept [[clang::nonblocking]]
{
    const bool following = bridge.runtimeTraceEnabled.load(std::memory_order_relaxed);

    if (! following || delivery == CommandDelivery::Record) {
        return;
    }

    command.sequence = bridge.audioSequence++;

    bridge.console.push(command);
}

void BridgeWriter::beginRecording() noexcept [[clang::nonblocking]]
{
    delivery                   = CommandDelivery::Record;
    recording.clockMs          = 0.0;
    recording.highlights.count = 0;
    recording.arrows.count     = 0;
    recording.counts.count     = 0;
}

void BridgeWriter::deliverRecording() noexcept [[clang::nonblocking]]
{
    delivery = CommandDelivery::Deliver;

    clearAllHighlights();

    send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

    for (std::size_t i = 0; i < recording.highlights.count; ++i) {
        bridge.highlights.push(recording.highlights.entries[i]);
    }

    for (std::size_t i = 0; i < recording.arrows.count; ++i) {
        const BridgeRecording::RecordedArrow& recorded = recording.arrows.entries[i];

        BridgeCommands::ArrowCommand command = recorded.command;

        const int elapsedMs = static_cast<int>(recording.clockMs - recorded.recordedAtMs);

        const bool connectionFinished = command.kind == BridgeCommands::ArrowKind::Connection
                                     && elapsedMs >= command.durationMs;

        if (connectionFinished) {
            continue;
        }

        command.elapsedMs = elapsedMs;

        bridge.arrows.push(command);
    }

    for (std::size_t i = 0; i < recording.counts.count; ++i) {
        bridge.counts.push(recording.counts.entries[i]);
    }
}

void BridgeWriter::send(const BridgeCommands::HighlightCommand& command) noexcept [[clang::nonblocking]]
{
    const bool hidesEveryRun = command.kind == BridgeCommands::HighlightKind::Hide && ! command.runId.has_value();

    if (delivery == CommandDelivery::Deliver) {
        bridge.highlights.push(command);

        return;
    }

    if (command.kind == BridgeCommands::HighlightKind::ClearEveryNode) {
        recording.highlights.count = 0;

        return;
    }

    swapEraseIf(recording.highlights, [&command, hidesEveryRun](const BridgeCommands::HighlightCommand& recorded) noexcept {
        const bool sameRun = hidesEveryRun || recorded.runId == command.runId;

        return recorded.nodeId == command.nodeId && sameRun;
    });

    if (command.kind == BridgeCommands::HighlightKind::Show) {
        tryAppend(recording.highlights, command);
    }
}

void BridgeWriter::send(const BridgeCommands::ArrowCommand& command) noexcept [[clang::nonblocking]]
{
    const bool resetsEveryTrail = command.kind == BridgeCommands::ArrowKind::EveryTrailReset;
    const bool resetsTrail      = command.kind == BridgeCommands::ArrowKind::TrailReset || resetsEveryTrail;

    if (delivery == CommandDelivery::Deliver) {
        bridge.arrows.push(command);

        return;
    }

    swapEraseIf(recording.arrows, [&command, resetsTrail, resetsEveryTrail](const BridgeRecording::RecordedArrow& entry) noexcept {
        const BridgeCommands::ArrowCommand& recorded = entry.command;

        const NodeInfo::Id* const recordedChild = std::get_if<NodeInfo::Id>(&recorded.target);
        const NodeInfo::Id* const commandChild  = std::get_if<NodeInfo::Id>(&command.target);

        const BridgeCommands::DanglingArrow* const recordedDangling = std::get_if<BridgeCommands::DanglingArrow>(&recorded.target);
        const BridgeCommands::DanglingArrow* const commandDangling  = std::get_if<BridgeCommands::DanglingArrow>(&command.target);

        const bool sameChild    = recordedChild != nullptr && commandChild != nullptr && *recordedChild == *commandChild;
        const bool sameDangling = recordedDangling != nullptr && commandDangling != nullptr && *recordedDangling == *commandDangling;

        if (resetsTrail) {
            return resetsEveryTrail || recorded.trailId == command.trailId;
        }

        return recorded.trailId == command.trailId
            && recorded.parentNodeId == command.parentNodeId
            && (sameChild || sameDangling);
    });

    if (!resetsTrail) {
        const BridgeRecording::RecordedArrow arrow { command, recording.clockMs };

        tryAppend(recording.arrows, arrow);
    }
}

void BridgeWriter::send(const BridgeCommands::CountCommand& command) noexcept [[clang::nonblocking]]
{
    if (delivery == CommandDelivery::Deliver) {
        bridge.counts.push(command);

        return;
    }

    for (std::size_t i = 0; i < recording.counts.count; ++i) {
        if (recording.counts.entries[i].nodeId == command.nodeId) {
            recording.counts.entries[i] = command;

            return;
        }
    }

    tryAppend(recording.counts, command);
}

void BridgeWriter::highlightNode(NodeInfo::Id nodeId, BridgeCommands::HighlightKind kind, std::optional<int> runId, std::optional<int> traversalId) noexcept [[clang::nonblocking]]
{
    send(BridgeCommands::HighlightCommand { kind, nodeId, runId, traversalId });
}

void BridgeWriter::highlightNode(const GraphSnapshot::Node& node, BridgeCommands::HighlightKind kind, std::optional<int> runId,
                                 std::optional<int> traversalId) noexcept [[clang::nonblocking]]
{
    highlightNode(node.nodeID, kind, runId, traversalId);
}

void BridgeWriter::clearAllHighlights() noexcept [[clang::nonblocking]]
{
    send(BridgeCommands::HighlightCommand { BridgeCommands::HighlightKind::ClearEveryNode });
}

void BridgeWriter::pushArrowReset(int trailId) noexcept [[clang::nonblocking]]
{
    send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::TrailReset, .trailId = trailId });
}

void BridgeWriter::pushCount(NodeInfo::Id nodeId, int currentCount, int countLimit) noexcept [[clang::nonblocking]]
{
    send(BridgeCommands::CountCommand { nodeId, currentCount, countLimit });
}
