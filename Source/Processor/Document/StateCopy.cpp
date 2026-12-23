module SequenceTree.Processor;

StateCopy::StateCopy()
{
    startTimer(settleMs);
}

StateCopy::~StateCopy()
{
    stopTimer();

    cancelPendingUpdate();
}

void StateCopy::handleAsyncUpdate()
{
    const std::uint64_t changesCopied = changes.load();

    juce::ValueTree built;

    if (buildState == nullptr) {
        return;
    }

    built = buildState();

    {
        const juce::ScopedLock scopedLock(lock);
        latest = built;
    }

    copiedChanges.store(changesCopied);
    refreshed.signal();
}

juce::ValueTree StateCopy::copyForOtherThread()
{
    if (changes.load() != copiedChanges.load()) {
        refreshed.reset();

        triggerAsyncUpdate();

        refreshed.wait(refreshWaitMs);
    }

    const juce::ScopedLock scopedLock(lock);

    return latest.createCopy();
}

void StateCopy::timerCallback()
{
    const std::uint64_t changesNow = changes.load();

    const bool settled = changesNow == changesAtLastTick;
    const bool behind  = changesNow != copiedChanges.load();

    changesAtLastTick = changesNow;

    if (settled && behind) {
        handleAsyncUpdate();
    }
}

void StateCopy::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&)
{
    ++changes;
}

void StateCopy::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&)
{
    ++changes;
}

void StateCopy::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int)
{
    ++changes;
}

void StateCopy::valueTreeChildOrderChanged(juce::ValueTree&, int, int)
{
    ++changes;
}
