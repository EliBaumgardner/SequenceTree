#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>

class AudioUIBridge;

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
