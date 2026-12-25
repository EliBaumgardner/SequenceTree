export module SequenceTree.Processor:EventManager;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :AudioUIBridge;
import :BridgeWriter;
import :NoteScheduler;
import :TraversalDispatcher;

/*
    EventManager processes note endings and delayed instructions in time order within an audio
    block. A stop due before a voice's next step must take effect first or an extra note could
    sound. If a playing note disappears from the graph, the manager ends it and checks whether its
    voice can restart at the root.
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
