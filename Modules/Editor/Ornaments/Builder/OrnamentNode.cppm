module SequenceTree.Editor:OrnamentNode;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Standard;

import :Node;

/*
    OrnamentNode represents one note on OrnamentCanvas. Its editable pitch is an offset from the
    decorated note's pitch. The velocity badge shows how loud the step plays as a percentage of
    the decorated note's MIDI velocity.
*/

class OrnamentNode : public Node
{
public:

    explicit OrnamentNode(juce::UndoManager& undoManager);

    void resized() override;

    void bindToTree            () override;
    void bindValueEditorForMode() override;
    void respondToClick        (juce::Point<int> localPoint) override;

    ArsNovaUI::ValueEditor velocityEditor;
};
