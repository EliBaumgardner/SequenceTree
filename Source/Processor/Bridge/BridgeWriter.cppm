export module SequenceTree.Processor:BridgeWriter;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioUIBridge;
import :BridgeCommands;
import :BridgeRecording;

/*
    BridgeWriter turns playback events into updates for the graph and script console. During
    normal playback it queues updates for the editor as they happen. When playback retraces a
    passage after a jump, it saves the resulting graph display so skipped notes never flash across
    the canvas.
*/

export enum class CommandDelivery { Deliver, Record };

export class BridgeWriter
{
public:

    explicit BridgeWriter(AudioUIBridge& bridge);

    void pushTrace(BridgeCommands::ConsoleCommand command) noexcept [[clang::nonblocking]];

    void beginRecording  () noexcept [[clang::nonblocking]];
    void deliverRecording() noexcept [[clang::nonblocking]];

    void send(const BridgeCommands::HighlightCommand& command) noexcept [[clang::nonblocking]];
    void send(const BridgeCommands::ArrowCommand&     command) noexcept [[clang::nonblocking]];
    void send(const BridgeCommands::CountCommand&     command) noexcept [[clang::nonblocking]];

    void highlightNode(NodeInfo::Id nodeId, BridgeCommands::HighlightKind kind, std::optional<int> runId = std::nullopt,
                       std::optional<int> traversalId = std::nullopt) noexcept [[clang::nonblocking]];
    void highlightNode(const GraphSnapshot::Node& node, BridgeCommands::HighlightKind kind, std::optional<int> runId = std::nullopt,
                       std::optional<int> traversalId = std::nullopt) noexcept [[clang::nonblocking]];
    void clearAllHighlights () noexcept [[clang::nonblocking]];

    void pushArrowReset(int trailId) noexcept [[clang::nonblocking]];
    void pushCount     (NodeInfo::Id nodeId, int currentCount, int countLimit) noexcept [[clang::nonblocking]];

    AudioUIBridge& bridge;

    CommandDelivery delivery = CommandDelivery::Deliver;

    BridgeRecording recording;
};
