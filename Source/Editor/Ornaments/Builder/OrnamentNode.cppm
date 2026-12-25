module SequenceTree.Editor:OrnamentNode;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :Node;

/*
    OrnamentNode lets the user set the pitch and strength of one step in an ornament. It displays
    a semitone offset and a percentage of the original note's velocity, so a grace note can stay
    lower and softer as the melody changes.
*/

class OrnamentNode : public Node
{
public:

    explicit OrnamentNode(juce::UndoManager& undoManager);

    void resized() override;

    void bindToTree            () override;
    void bindValueEditorForMode() override;
    void respondToClick        (juce::Point<int> localPoint) override;

    KitUI::ValueEditor velocityEditor;
};
