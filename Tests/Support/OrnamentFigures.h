#pragma once

#include "Processor/Document/Ornaments/OrnamentLibraries.h"

/*
    The ornament figure the ornament tests share: a lower grace note, one step below and softer,
    played just before the note that carries it. It is added to a patch's ornaments in a given
    library, or with no library, as a draft the editor would make.
*/

juce::ValueTree buildLowerGrace(OrnamentLibraries& libraries, const juce::ValueTree& library);
