export module SequenceTree.ProcessorTestSupport:OrnamentFigures;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Processor;

/*
    The OrnamentFigures fixture gives document and playback tests the same two-step phrase. A
    softer grace note below the melody takes one third of the time before the original pitch
    returns. The unequal pitches and lengths expose both reversed playback and an incorrect even
    split.
*/

export juce::ValueTree buildLowerGrace(OrnamentLibraries& libraries, const juce::ValueTree& library);
