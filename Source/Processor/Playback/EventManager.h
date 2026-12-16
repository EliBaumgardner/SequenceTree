#pragma once

#include "Processor/Channels/AudioUIBridge.h"
#include "Processor/Playback/Dispatch/NoteScheduler.h"
#include "Processor/Playback/Dispatch/TraversalDispatcher.h"

#include <cstdint>
#include <optional>

/*
    EventManager processes the notes and delayed traversal starts due during one audio block, the
    interval covered by a call to PlaybackEngine::processBlock. EventManager::processEvents works
    in time order so a note can end and the next note can begin at the same sample.

    Playback limits the number of events processed in one block. When the limit leaves events
    pending, EventManager carries them into the next block and reports the delay through
    AudioUIBridge.
*/

class EventManager
{
public:

    EventManager(AudioUIBridge& bridgeRef, NoteBudget& budget);

    void followTempo(double tempoMultiplier) noexcept [[clang::nonblocking]];

    bool processEvents(int numSamples, const DispatchContext& context, double deadlineMs = 0.0) noexcept [[clang::nonblocking]];

    AudioUIBridge& bridge;

    NoteScheduler       scheduler;
    TraversalDispatcher dispatcher { scheduler, bridge };

    double lastTempoMultiplier = 0.0;

    static constexpr int maxEventsPerBlock = 4096;

    static constexpr double scriptSafepointsPerSecond = 8'000'000.0;

private:

    void handleOrphanNotes(const DispatchContext& context);
    void finishExpiredNote(const NoteScheduler::ActiveNote& expiredNote, double expiryTime, const DispatchContext& context) noexcept [[clang::nonblocking]];

    std::optional<std::uint64_t> checkedGraphGeneration;
};
