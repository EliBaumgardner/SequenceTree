#pragma once

#include "BridgeCommands.h"
#include "CommandFifo.h"
#include "Core/Model/GraphSnapshot.h"
#include <array>
#include <atomic>

enum class CommandDelivery { Deliver, Record };

/*
    The one-way channel from the audio thread to the canvas, which is how playback is shown on
    screen. The audio thread may not change a component, lock or allocate, so it puts plain commands
    - light a node, move along an arrow, show a count - into fixed-size queues that the canvas
    empties on the message thread once per display frame.

    Commands are normally sent as they happen. While playback catches up silently to a new host
    position they are recorded instead: each command replaces the earlier one for the same node or
    arrow, and when the catch-up ends the canvas is cleared and sent only the final picture. With no
    editor open the queues fill and overflow, and the canvas starts again from a clean state when it
    next reads them.

    When a block has to leave notes out because its MIDI would not fit, or has more notes due than
    it may work through and plays the rest late, playback raises a flag here that the editor turns
    into a warning.

    It is the only way the audio thread reaches the UI, and only the classes that send and read
    commands can use it.
*/

class AudioUIBridge
{
public:

    constexpr bool hasPendingCommands() const
    {
        return highlights.hasPending()
        || arrows.hasPending()
        || counts.hasPending();
    }

    CommandDelivery delivery = CommandDelivery::Deliver;

    std::atomic<bool> notesDropped   { false };
    std::atomic<bool> eventsDeferred { false };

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

    void highlightNode(int nodeId,         BridgeCommands::HighlightKind kind, int runId = -1, int traversalId = -1) noexcept [[clang::nonblocking]];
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
