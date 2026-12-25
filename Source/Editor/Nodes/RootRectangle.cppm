export module SequenceTree.Editor:RootRectangle;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;

/*
    RootRectangle displays the voice assignments beside a tree's starting node. Its text field
    accepts several voice names so a single root can start independent paths through the same
    notes.
*/

class RootRectangle : public juce::Component
{
public:

    explicit RootRectangle(juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    KitUI::ValueEditor traversalEditor;
};
