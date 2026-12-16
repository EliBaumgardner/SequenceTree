#pragma once

#include "Processor/Document/Ornaments/OrnamentLibraries.h"

/*
    The buildLowerGrace function adds an ornament to OrnamentLibraries for tests. The figure plays
    a softer note one semitone below the decorated note and then plays the decorated note itself.
*/

juce::ValueTree buildLowerGrace(OrnamentLibraries& libraries, const juce::ValueTree& library);
