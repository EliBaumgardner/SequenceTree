module SequenceTree.ProcessorTestSupport;

import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;

juce::ValueTree buildLowerGrace(OrnamentLibraries& libraries, const juce::ValueTree& library)
{
    juce::ValueTree ornament = libraries.addOrnament(library, JuceKit::Edit::untracked);
    juce::ValueTree note     = OrnamentFigure::addNode(ornament, std::nullopt, { 0, 0 }, JuceKit::Edit::untracked);

    const int noteId = note.getProperty(JuceKit::CanvasIdentifiers::Id);

    note.setProperty(ValueTreeIdentifiers::OrnamentOffset,   -1, nullptr);
    note.setProperty(ValueTreeIdentifiers::OrnamentVelocity, 70, nullptr);

    const juce::ValueTree host = OrnamentFigure::addNode(ornament, noteId, { 100, 0 }, JuceKit::Edit::untracked);

    REQUIRE(host.isValid());

    OrnamentFigure::toggleHost(ornament, host.getProperty(JuceKit::CanvasIdentifiers::Id), JuceKit::Edit::untracked);

    OrnamentFigure::setLastNodeLength(ornament, { 200, 0 }, JuceKit::Edit::untracked);

    return ornament;
}
