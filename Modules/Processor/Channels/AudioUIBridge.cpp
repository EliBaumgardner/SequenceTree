module;

#include <array>
#include <atomic>
#include <cstddef>

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;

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

void AudioUIBridge::pushTrace(BridgeCommands::ConsoleCommand command) noexcept [[clang::nonblocking]]
{
    const bool following = runtimeTraceEnabled.load(std::memory_order_relaxed);

    if (! following || delivery == CommandDelivery::Record) {
        return;
    }

    command.sequence = audioSequence++;

    console.push(command);
}

void AudioUIBridge::beginRecording() noexcept [[clang::nonblocking]]
{
    delivery                   = CommandDelivery::Record;
    recording.clockMs          = 0.0;
    recording.highlights.count = 0;
    recording.arrows.count     = 0;
    recording.counts.count     = 0;
}

void AudioUIBridge::deliverRecording() noexcept [[clang::nonblocking]]
{
    delivery = CommandDelivery::Deliver;

    clearAllHighlights();

    pushArrowReset(BridgeCommands::allTrails);

    for (std::size_t i = 0; i < recording.highlights.count; ++i) {
        highlights.push(recording.highlights.entries[i]);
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

        arrows.push(command);
    }

    for (std::size_t i = 0; i < recording.counts.count; ++i) {
        counts.push(recording.counts.entries[i]);
    }
}

void AudioUIBridge::send(const BridgeCommands::HighlightCommand& command) noexcept [[clang::nonblocking]]
{
    const bool hidesEveryRun = command.kind == BridgeCommands::HighlightKind::Hide && command.runId == -1;

    if (delivery == CommandDelivery::Deliver) {
        highlights.push(command);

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

void AudioUIBridge::send(const BridgeCommands::ArrowCommand& command) noexcept [[clang::nonblocking]]
{
    const bool resetsTrail = command.kind == BridgeCommands::ArrowKind::TrailReset;

    if (delivery == CommandDelivery::Deliver) {
        arrows.push(command);

        return;
    }

    swapEraseIf(recording.arrows, [&command, resetsTrail](const BridgeRecording::RecordedArrow& entry) noexcept {
        const BridgeCommands::ArrowCommand& recorded = entry.command;

        if (resetsTrail) {
            return command.trailId == BridgeCommands::allTrails || recorded.trailId == command.trailId;
        }

        return recorded.trailId == command.trailId
            && recorded.parentNodeId == command.parentNodeId
            && recorded.childNodeId == command.childNodeId;
    });

    if (!resetsTrail) {
        const BridgeRecording::RecordedArrow arrow { command, recording.clockMs };

        tryAppend(recording.arrows, arrow);
    }
}

void AudioUIBridge::send(const BridgeCommands::CountCommand& command) noexcept [[clang::nonblocking]]
{
    if (delivery == CommandDelivery::Deliver) {
        counts.push(command);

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

void AudioUIBridge::highlightNode(int nodeId, BridgeCommands::HighlightKind kind, int runId, int traversalId) noexcept [[clang::nonblocking]]
{
    send(BridgeCommands::HighlightCommand { kind, nodeId, runId, traversalId });
}

void AudioUIBridge::highlightNode(const GraphSnapshot::Node& node, BridgeCommands::HighlightKind kind, int runId, int traversalId) noexcept [[clang::nonblocking]]
{
    highlightNode(node.nodeID, kind, runId, traversalId);
}

void AudioUIBridge::clearAllHighlights() noexcept [[clang::nonblocking]]
{
    send(BridgeCommands::HighlightCommand { BridgeCommands::HighlightKind::ClearEveryNode });
}

void AudioUIBridge::pushArrowReset(int trailId) noexcept [[clang::nonblocking]]
{
    send(BridgeCommands::ArrowCommand { BridgeCommands::ArrowKind::TrailReset, 0, 0, 0, trailId, -1 });
}

void AudioUIBridge::pushCount(int nodeId, int currentCount, int countLimit) noexcept [[clang::nonblocking]]
{
    send(BridgeCommands::CountCommand { nodeId, currentCount, countLimit });
}
