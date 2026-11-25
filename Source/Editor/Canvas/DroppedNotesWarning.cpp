#include "DroppedNotesWarning.h"
#include "Processor/Channels/AudioUIBridge.h"
#include <ArsNovaUI/Menus/Dialog.h>

DroppedNotesWarning::DroppedNotesWarning(AudioUIBridge& bridge, const std::atomic<bool>& isPlaying, juce::Component& target)
    : bridge   (bridge),
      target   (target),
      isPlaying(isPlaying)
{
    startTimer(pollIntervalMs);
}

void DroppedNotesWarning::timerCallback()
{
    const bool notesDropped   = bridge.notesDropped.exchange(false);
    const bool playing        = isPlaying.load();
    const bool startedPlaying = playing && !wasPlaying;

    ArsNovaUI::Dialog dialog;

    wasPlaying = playing;

    if (startedPlaying) {
        hasWarned = false;
    }

    if (!notesDropped || hasWarned) {
        return;
    }

    hasWarned    = true;
    dialog.title = "Too many notes at once";

    dialog.message = "Playback had more notes to send in one moment than the host's MIDI buffer has room for, so the extra notes were "
                     "left out rather than risk a glitch in the audio. Fewer notes sounding together, or chords spread over time, keep every note playing.";

    dialog.addButton("OK", nullptr);
    dialog.show(target);
}
