export module SequenceTree.Processor:LegacySpaces;

import "JuceKit/JuceProcessor.h";

/*
    LegacySpaces converts older patches to the current canvas scale without moving their notes.
    One step on the new grid spans two on the old grid. The loader adjusts the snap spacing and
    doubles the time and pitch change per step on each converted axis.
*/

struct LegacyArrowAxis
{
    const juce::Identifier& binding;
    const juce::Identifier& multiplier;
    const juce::Identifier& milliseconds;
    const juce::Identifier& semitones;
};

void convertLegacySpaces(juce::ValueTree tree);
