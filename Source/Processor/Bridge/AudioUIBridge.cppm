export module SequenceTree.Processor:AudioUIBridge;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeCommands;
import :BridgeRecording;
import :CommandFifo;
import :ConsoleTextRing;

/*
    AudioUIBridge carries playback information from the audio thread to the editor. The audio
    thread writes commands to fixed-size queues so playback can continue without waiting for the
    message thread to redraw the graph.

    AudioCommandDrainer reads node highlights, arrow progress and visit counts for NodeCanvas.
    RulesBottomPanel reads script output and faults for the rules window. DroppedNotesWarning
    checks the flags that report playback problems.

    When playback reconstructs the sequence at a new host position, AudioUIBridge::beginRecording
    collects the resulting display changes. AudioUIBridge::deliverRecording sends the final state
    so the canvas can skip the intermediate steps.
*/

export enum class CommandDelivery { Deliver, Record };

export class EventManager;
export class FlagScheduler;
export class TraversalSession;

export class AudioUIBridge
{
public:

    bool hasPendingCommands() const
    {
        return highlights.hasPending()
        || arrows.hasPending()
        || counts.hasPending();
    }

    void pushTrace(BridgeCommands::ConsoleCommand command) noexcept [[clang::nonblocking]];

    static constexpr int consoleCapacity      = 1024;
    static constexpr int faultCapacity        = 128;
    static constexpr int arrowCommandCapacity = 1024;

    CommandDelivery delivery = CommandDelivery::Deliver;

    CommandFifo<BridgeCommands::HighlightCommand>                   highlights;
    CommandFifo<BridgeCommands::ArrowCommand, arrowCommandCapacity> arrows;
    CommandFifo<BridgeCommands::CountCommand>                       counts;

    CommandFifo<BridgeCommands::ConsoleCommand, consoleCapacity>    console;
    CommandFifo<BridgeCommands::RuntimeFaultCommand, faultCapacity> faults;

    ConsoleTextRing consoleText;

    std::atomic<bool> traversalsDropped { false };
    std::atomic<bool> notesDropped     { false };
    std::atomic<bool> eventsDeferred   { false };
    std::atomic<bool> flagStartsRushed { false };

    std::atomic<bool> consoleNotesDropped     { false };
    std::atomic<bool> consoleEventsDeferred   { false };
    std::atomic<bool> consoleFlagStartsRushed { false };

    std::atomic<bool> runtimeTraceEnabled { false };

    std::uint64_t audioSequence = 0;

private:

    friend class ChordScheduler;
    friend class CrossRootScheduler;
    friend class EventManager;
    friend class FlagScheduler;
    friend class TraversalDispatcher;
    friend class TraversalDisplay;
    friend class TraversalSession;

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

    BridgeRecording recording;
};
