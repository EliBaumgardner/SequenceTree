export module SequenceTree.Editor:DroppedNotesWarning;

import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

/*
    DroppedNotesWarning tells the user when playback has omitted or delayed notes, or started a
    traversal earlier than requested. The audio thread records these conditions in AudioUIBridge.
    DroppedNotesWarning::timerCallback reads the flags on the message thread and shows at most one
    dialog per playback run.
*/

class DroppedNotesWarning : private juce::Timer
{
public:

    DroppedNotesWarning(AudioUIBridge& bridge, const std::atomic<bool>& isPlaying, juce::Component& target);

private:

    void timerCallback() override;

    static constexpr int pollIntervalMs = 250;

    AudioUIBridge&   bridge;
    juce::Component& target;

    const std::atomic<bool>& isPlaying;

    bool hasWarned  = false;
    bool wasPlaying = false;
};
