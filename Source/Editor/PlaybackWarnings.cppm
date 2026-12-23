export module SequenceTree.Editor:PlaybackWarnings;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    PlaybackWarnings tells the user when playback differs from what the graph asks for.

    The audio thread raises a flag in AudioUIBridge when it leaves out or delays notes, cannot
    start a traversal, or runs out of room for loop counts. PlaybackWarnings::timerCallback reads
    the flags on the message thread and shows at most one dialog per playback run. When several
    flags are raised at once, the first one in the warnings table is shown.

    When an opened patch's active traversal rule does not compile, playback uses the built-in walk.
    ActiveRulePublisher keeps the error in restoredRuleError, and
    PlaybackWarnings::showRestoredRuleError shows it once.
*/

class PlaybackWarnings : private juce::Timer
{
public:

    PlaybackWarnings(AudioUIBridge& bridge, ActiveRulePublisher& activeRule, const std::atomic<bool>& isPlaying, juce::Component& target);

private:

    void timerCallback        () override;
    void showRestoredRuleError();

    struct Warning
    {
        std::atomic<bool> AudioUIBridge::* raised = nullptr;

        const char* title   = "";
        const char* message = "";
    };

    static constexpr int pollIntervalMs = 250;

    static const std::array<Warning, 6> warnings;

    AudioUIBridge&       bridge;
    ActiveRulePublisher& activeRule;
    juce::Component&     target;

    const std::atomic<bool>& isPlaying;

    bool hasWarned  = false;
    bool wasPlaying = false;
};
