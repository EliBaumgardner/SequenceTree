export module SequenceTree.ProcessorTestSupport:OrnamentFigures;

import "Libraries/JuceProcessor.h";
import SequenceTree.Processor;

/*
    The buildLowerGrace function adds an ornament to OrnamentLibraries for tests. The figure plays
    a softer note one semitone below the decorated note and then plays the decorated note itself.
*/

export juce::ValueTree buildLowerGrace(OrnamentLibraries& libraries, const juce::ValueTree& library);
