module;

#include <atomic>
#include <cstddef>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

DroppedNotesWarning::DroppedNotesWarning(AudioUIBridge& bridge, const std::atomic<bool>& isPlaying, juce::Component& target)
    : bridge   (bridge),
      target   (target),
      isPlaying(isPlaying)
{
    startTimer(pollIntervalMs);
}

void DroppedNotesWarning::timerCallback()
{
    const bool traversalsDropped = bridge.traversalsDropped.exchange(false);
    const bool notesDropped     = bridge.notesDropped    .exchange(false);
    const bool eventsDeferred   = bridge.eventsDeferred  .exchange(false);
    const bool flagStartsRushed = bridge.flagStartsRushed.exchange(false);

    const bool playing        = isPlaying.load();
    const bool startedPlaying = playing && !wasPlaying;
    const bool warningRaised  = notesDropped || eventsDeferred || flagStartsRushed || traversalsDropped;

    ArsNovaUI::Dialog dialog;

    wasPlaying = playing;

    if (startedPlaying) {
        hasWarned = false;
    }

    if (!warningRaised || hasWarned) {
        return;
    }

    hasWarned = true;

    if (notesDropped) {
        dialog.title = "Too many notes at once";

        dialog.message = "Playback had more notes to send in one moment than the host's MIDI buffer has room for, so the extra notes were "
                         "left out rather than risk a glitch in the audio. Fewer notes sounding together, or chords spread over time, keep every note playing.";
    }
    else if (traversalsDropped) {
        dialog.title   = "Too many traversals";
        dialog.message = "Some traversals could not start. Reduce the number of simultaneous walks or stagger their starts.";
    }
    else if (eventsDeferred) {
        dialog.title = "Playback fell behind";

        dialog.message = "Playback had more notes due in one moment than it can work through in one audio block, so the rest started a moment late "
                         "rather than risk a glitch in the audio. Fewer traversals playing at once, or longer notes, keep every note on time.";
    }
    else {
        dialog.title = "Too many delayed traversal starts";

        dialog.message = "More traversal flags were waiting out their arrow's length than playback keeps room for, so the newest one started its "
                         "traversal at once instead of after its delay. Fewer delayed flags firing close together keep every start on time.";
    }

    dialog.addButton("OK", nullptr);
    dialog.show(target);
}
