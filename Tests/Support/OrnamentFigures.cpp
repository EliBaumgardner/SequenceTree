#include "Support/OrnamentFigures.h"

#include <catch2/catch_test_macros.hpp>

#include "Processor/Document/Ornaments/OrnamentFigure.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>

juce::ValueTree buildLowerGrace(OrnamentLibraries& libraries, const juce::ValueTree& library)
{
    juce::ValueTree ornament = libraries.addOrnament(library, nullptr);
    juce::ValueTree note     = OrnamentFigure::addNode(ornament, -1, { 0, 0 }, nullptr);

    const int noteId = note.getProperty(ArsNovaUI::CanvasIdentifiers::Id);

    note.setProperty(ValueTreeIdentifiers::OrnamentOffset,   -1, nullptr);
    note.setProperty(ValueTreeIdentifiers::OrnamentVelocity, 70, nullptr);

    const juce::ValueTree host = OrnamentFigure::addNode(ornament, noteId, { 100, 0 }, nullptr);

    REQUIRE(host.isValid());

    OrnamentFigure::toggleHost(ornament, host.getProperty(ArsNovaUI::CanvasIdentifiers::Id), nullptr);

    OrnamentFigure::setLastNodeLength(ornament, { 200, 0 }, nullptr);

    return ornament;
}
