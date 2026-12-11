#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>

/*
    The warning the editor shows when playback could not play every note as written: some were
    left out because a block's MIDI had no room for them, some started late because more were due
    at once than a block may work through, or a traversal flag started its traversal at once
    because too many delayed starts were already waiting. It checks the flags playback raises on
    the bridge a few times a second and shows one dialog per run of playback, so a dense passage
    does not stack them.

    The editor owns it, and it shows its dialog over the component it is given.
*/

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
