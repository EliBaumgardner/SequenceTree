module SequenceTree.Processor;

static void swapEraseIf(auto& entries, auto&& matches) noexcept [[clang::nonblocking]]
{
    for (std::size_t remaining = entries.size(); remaining > 0; --remaining) {
        const std::size_t index = remaining - 1;

        if (matches(entries[index])) {
            entries.removeUnordered(index);
        }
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
    delivery          = CommandDelivery::Record;
    recording.clockMs = 0.0;

    recording.highlights.clear();
    recording.arrows.clear();
    recording.counts.clear();
}

void BridgeWriter::deliverRecording() noexcept [[clang::nonblocking]]
{
    delivery = CommandDelivery::Deliver;

    clearAllHighlights();

    send(BridgeCommands::ArrowCommand { .kind = BridgeCommands::ArrowKind::EveryTrailReset });

    for (const BridgeCommands::HighlightCommand& recorded : recording.highlights) {
        bridge.highlights.push(recorded);
    }

    for (const BridgeRecording::RecordedArrow& recorded : recording.arrows) {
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

    for (const BridgeCommands::CountCommand& recorded : recording.counts) {
        bridge.counts.push(recorded);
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
        recording.highlights.clear();

        return;
    }

    swapEraseIf(recording.highlights, [&command, hidesEveryRun](const BridgeCommands::HighlightCommand& recorded) noexcept {
        const bool sameRun = hidesEveryRun || recorded.runId == command.runId;

        return recorded.nodeId == command.nodeId && sameRun;
    });

    if (command.kind == BridgeCommands::HighlightKind::Show) {
        recording.highlights.push(command);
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
        recording.arrows.push({ command, recording.clockMs });
    }
}

void BridgeWriter::send(const BridgeCommands::CountCommand& command) noexcept [[clang::nonblocking]]
{
    if (delivery == CommandDelivery::Deliver) {
        bridge.counts.push(command);

        return;
    }

    for (BridgeCommands::CountCommand& recorded : recording.counts) {
        if (recorded.nodeId == command.nodeId) {
            recorded = command;

            return;
        }
    }

    recording.counts.push(command);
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
