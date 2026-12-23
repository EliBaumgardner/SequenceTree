export module SequenceTree.Processor:BridgeWriter;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioUIBridge;
import :BridgeCommands;
import :BridgeRecording;

/*
    BridgeWriter sends the highlights, arrow progress, counts and trace lines of one set of walks
    to the editor through AudioUIBridge. Playback and note previews each have a BridgeWriter in
    their EventManager, so a preview is shown at once even while playback is reconstructing the
    sequence at a new host position.

    During that reconstruction BridgeWriter::beginRecording collects the display changes instead of
    sending them. BridgeWriter::deliverRecording sends only the final state, so the canvas skips
    the intermediate steps.

    BridgeWriter runs on the audio thread and uses only fixed storage.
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
