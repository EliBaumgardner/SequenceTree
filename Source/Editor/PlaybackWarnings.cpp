module SequenceTree.Editor;

const std::array<PlaybackWarnings::Warning, 6> PlaybackWarnings::warnings {{
    { &AudioUIBridge::notesDropped, "Too many notes at once",
      "Playback had more notes to send in one moment than the host's MIDI buffer has room for, so the extra notes were "
      "left out rather than risk a glitch in the audio. Fewer notes sounding together, or chords spread over time, keep every note playing." },

    { &AudioUIBridge::traversalsDropped, "Too many traversals",
      "Some traversals could not start. Reduce the number of simultaneous walks or stagger their starts." },

    { &AudioUIBridge::eventsDeferred, "Playback fell behind",
      "Playback had more notes due in one moment than it can work through in one audio block, so the rest started a moment late "
      "rather than risk a glitch in the audio. Fewer traversals playing at once, or longer notes, keep every note on time." },

    { &AudioUIBridge::flagStartsRushed, "Too many delayed traversal starts",
      "More traversal flags were waiting out their arrow's length than playback keeps room for, so the newest one started its "
      "traversal at once instead of after its delay. Fewer delayed flags firing close together keep every start on time." },

    { &AudioUIBridge::visitCountsLost, "Too many loop counts",
      "Playback ran out of room to count visits to nodes, so branches that wait for a count or a limit on the latest nodes may "
      "not play. Fewer traversals playing at once, or fewer nodes in their trees, keep every count." },

    { &AudioUIBridge::previewCountsLost, "Too many loop counts in the preview",
      "The note preview ran out of room to count visits to nodes, so it may take a different branch than playback takes. "
      "Previewing a smaller tree keeps every count." }
}};

PlaybackWarnings::PlaybackWarnings(AudioUIBridge& bridge, ActiveRulePublisher& activeRule, juce::String& refusedStateNotice, const std::atomic<bool>& isPlaying, juce::Component& target)
    : bridge            (bridge),
      activeRule        (activeRule),
      refusedStateNotice(refusedStateNotice),
      target            (target),
      isPlaying         (isPlaying)
{
    startTimer(pollIntervalMs);
}

void PlaybackWarnings::timerCallback()
{
    const bool playing        = isPlaying.load();
    const bool startedPlaying = playing && ! wasPlaying;

    const Warning* firstRaised = nullptr;

    wasPlaying = playing;

    if (startedPlaying) {
        hasWarned = false;
    }

    for (const Warning& warning : warnings) {
        const bool raised = (bridge.*warning.raised).exchange(false);

        if (raised && firstRaised == nullptr) {
            firstRaised = &warning;
        }
    }

    showRestoredRuleError();
    showRefusedState();

    if (firstRaised == nullptr || hasWarned) {
        return;
    }

    hasWarned = true;

    KitUI::Dialog::showNotice(target, firstRaised->title, firstRaised->message);
}

void PlaybackWarnings::showRestoredRuleError()
{
    const juce::String error = std::exchange(activeRule.restoredRuleError, {});

    const juce::String message = "Playback uses the built-in walk until the rule is fixed in the Traversal Rules window.\n\n" + error;

    if (error.isEmpty()) {
        return;
    }

    KitUI::Dialog::showNotice(target, "This patch's traversal rule does not compile", message);
}

void PlaybackWarnings::showRefusedState()
{
    const juce::String notice = std::exchange(refusedStateNotice, {});

    if (notice.isEmpty()) {
        return;
    }

    KitUI::Dialog::showNotice(target, "The project's patch could not be opened", notice);
}
