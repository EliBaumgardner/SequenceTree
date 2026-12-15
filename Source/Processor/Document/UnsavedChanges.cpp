#include "UnsavedChanges.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

UnsavedChanges::~UnsavedChanges()
{
    for (juce::ValueTree& tree : watchedTrees) {
        tree.removeListener(this);
    }
}

void UnsavedChanges::watch(juce::ValueTree& tree)
{
    tree.addListener(this);

    watchedTrees.push_back(tree);
}

void UnsavedChanges::setHasChanges(bool changed)
{
    const bool hadChanges = hasChanges.exchange(changed);

    if (changed || hadChanges) {
        sendChangeMessage();
    }
}

void UnsavedChanges::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property)
{
    if (property == ValueTreeIdentifiers::ActiveOrnamentUid) {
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
