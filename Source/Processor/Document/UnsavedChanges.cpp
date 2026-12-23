module SequenceTree.Processor;

void UnsavedChanges::setHasChanges(bool changed)
{
    const bool hadChanges = hasChanges.exchange(changed);

    if (changed || hadChanges) {
        sendChangeMessage();
    }
}

void UnsavedChanges::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (property == ValueTreeIdentifiers::ActiveOrnamentUid) {
        return;
    }

    if (tree.hasType(ValueTreeIdentifiers::Parameter) && hasChanges.load()) {
        return;
    }

    setHasChanges(true);
}

void UnsavedChanges::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&)
{
    setHasChanges(true);
}

void UnsavedChanges::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int)
{
    setHasChanges(true);
}

void UnsavedChanges::valueTreeChildOrderChanged(juce::ValueTree&, int, int)
{
    setHasChanges(true);
}
