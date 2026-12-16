#pragma once

#include "BridgeCommands.h"
#include "CommandFifo.h"
#include "ConsoleTextRing.h"
#include "Core/Model/GraphSnapshot.h"
#include <array>
#include <atomic>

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

enum class CommandDelivery { Deliver, Record };

class AudioUIBridge
{
public:

    bool hasPendingCommands() const
    {
        return highlights.hasPending()
        || arrows.hasPending()
        || counts.hasPending();
    }

    void pushTrace(BridgeCommands::ConsoleCommand command) noexcept [[clang::nonblocking]];

    static constexpr int consoleCapacity = 1024;
    static constexpr int faultCapacity   = 128;

    CommandDelivery delivery = CommandDelivery::Deliver;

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
    friend class AudioCommandDrainer;

    void beginRecording  () noexcept [[clang::nonblocking]];
    void deliverRecording() noexcept [[clang::nonblocking]];

    void send(const BridgeCommands::HighlightCommand& command);
    void send(const BridgeCommands::ArrowCommand&     command) noexcept [[clang::nonblocking]];
    void send(const BridgeCommands::CountCommand&     command);

    void highlightNode(int nodeId, BridgeCommands::HighlightKind kind, int runId = -1, int traversalId = -1) noexcept [[clang::nonblocking]];
    void highlightNode(const GraphSnapshot::Node& node, BridgeCommands::HighlightKind kind, int runId = -1, int traversalId = -1) noexcept [[clang::nonblocking]];
    void clearAllHighlights () noexcept [[clang::nonblocking]];

    void pushArrowReset(int trailId) noexcept [[clang::nonblocking]];
    void pushCount     (int nodeId, int currentCount, int countLimit) noexcept [[clang::nonblocking]];

    struct RecordedArrow
    {
        BridgeCommands::ArrowCommand command;

        double recordedAtMs = 0.0;
    };

    template <typename Entry, int capacity>
    struct Recording
    {
        std::array<Entry, capacity> entries {};

        int count = 0;
    };

    static constexpr int arrowCommandCapacity      = 1024;
    static constexpr int recordedHighlightCapacity = 256;
    static constexpr int recordedArrowCapacity     = 512;
    static constexpr int recordedCountCapacity     = 256;

    double recordClockMs = 0.0;

    CommandFifo<BridgeCommands::HighlightCommand> highlights;
    CommandFifo<BridgeCommands::ArrowCommand, arrowCommandCapacity> arrows;
    CommandFifo<BridgeCommands::CountCommand> counts;

    Recording<BridgeCommands::HighlightCommand, recordedHighlightCapacity> recordedHighlights;
    Recording<RecordedArrow, recordedArrowCapacity>                        recordedArrows;
    Recording<BridgeCommands::CountCommand, recordedCountCapacity>         recordedCounts;
};
