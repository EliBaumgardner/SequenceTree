export module SequenceTree.Editor:PlaybackWarnings;

import "JuceKit/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    PlaybackWarnings alerts the user when playback exceeds a limit, a restored rule cannot run or
    the host handed over a state the plugin could not read. The editor checks for reports from the
    audio thread so playback never waits for a dialog. It shows only the first overload warning
    each time playback starts, so a repeating chord cannot open a dialog on every pass. A refused
    state is explained once, when the editor is next open, with what saving the project will keep.
*/

class PlaybackWarnings : private juce::Timer
{
public:

    PlaybackWarnings(AudioUIBridge& bridge, ActiveRulePublisher& activeRule, juce::String& refusedStateNotice, const std::atomic<bool>& isPlaying, juce::Component& target);

private:

    void timerCallback        () override;
    void showRestoredRuleError();
    void showRefusedState     ();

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
    juce::String&        refusedStateNotice;
    juce::Component&     target;

    const std::atomic<bool>& isPlaying;

    bool hasWarned  = false;
    bool wasPlaying = false;
};
