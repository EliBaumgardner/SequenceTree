export module SequenceTree.Processor:EventManager;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioUIBridge;
import :BridgeWriter;
import :NoteScheduler;
import :TraversalDispatcher;

/*
    EventManager processes the notes and delayed traversal flags due during one audio block, the
    interval covered by a call to PlaybackEngine::processBlock. EventManager::processEvents works
    in time order so a note can end and the next note can begin at the same sample.

    Playback limits the number of events processed in one block. When the limit leaves events
    pending, EventManager carries them into the next block and reports the delay through
    AudioUIBridge. Its BridgeWriter shows what the notes and walks do on the canvas.

    PlaybackEngine owns one EventManager for playback and one for previews and uses both on the
    audio thread only.
*/

export class EventManager
{
public:

    EventManager(AudioUIBridge& bridge, NoteBudget& budget);

    void scaleRemainingTimes(double ratio)           noexcept [[clang::nonblocking]];
    void followTempo        (double tempoMultiplier) noexcept [[clang::nonblocking]];

    bool processEvents(int numSamples, const DispatchContext& context, double deadlineMs = 0.0) noexcept [[clang::nonblocking]];

    BridgeWriter writer;

    NoteScheduler       scheduler;
    TraversalDispatcher dispatcher { scheduler, writer };

    double lastTempoMultiplier = 0.0;

    static constexpr int maxEventsPerBlock = 4096;

    static constexpr double scriptSafepointsPerSecond = 8'000'000.0;

private:

    void handleOrphanNotes   (const DispatchContext& context);
    void finishExpiredNote   (const NoteScheduler::ActiveNote& expiredNote, double expiryTime, const DispatchContext& context) noexcept [[clang::nonblocking]];
    void reportDeferredEvents(double nextBlock)                                                                                noexcept [[clang::nonblocking]];

    std::optional<std::uint64_t> checkedGraphGeneration;
};
