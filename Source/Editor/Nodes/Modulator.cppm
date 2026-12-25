module SequenceTree.Editor:Modulator;

import "JuceKit/JuceInterface.h";
import SequenceTree.Core;
import std;

import :Node;

/*
    Modulator draws a square node for one step of a pattern that transposes a melody. In pitch
    mode the user edits a signed interval in semitones. Playback adds that interval to the melody
    note, so the same step can raise or lower notes of different pitches.
*/

class Modulator : public Node
{
public:

    explicit Modulator(juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;

    void bindValueEditorForMode() override;

    bool hitTest(int x, int y) override;

    float getBodyExtent(juce::Point<float> approachDirection) const override;

    juce::Rectangle<float> getSquareBounds() const;

    static constexpr float equalAreaSideFactor = 0.8862f;
};
