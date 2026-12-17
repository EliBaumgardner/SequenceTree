module SequenceTree.Editor:Modulator;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Standard;

import :Node;

/*
    Modulator draws and edits a modulation node on NodeCanvas. In pitch mode the field shows a
    signed change to a note's pitch. The square outline distinguishes a modulator from a note and
    determines where connecting arrows end.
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

    static constexpr int minimumPitchOffset = -48;
    static constexpr int maximumPitchOffset =  48;

    static constexpr float equalAreaSideFactor = 0.8862f;
};
