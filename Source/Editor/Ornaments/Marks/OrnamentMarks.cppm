export module SequenceTree.Editor:OrnamentMarks;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Node;
import :OrnamentMarkView;

/*
    OrnamentMarks keeps the symbols above graph nodes aligned with both the drawing and the
    patch's library. Moving one node moves its mark. Redrawing a shared symbol updates every note
    that uses it.
*/

class OrnamentMarks : private juce::ValueTree::Listener, private juce::ComponentListener
{
public:

    OrnamentMarks(KitUI::EditCanvas& nodeCanvas, OrnamentLibraries& ornamentLibraries);
    ~OrnamentMarks() override;

    void refresh(Node& node);

    static constexpr float markHeightRatio = 0.6f;

private:

    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    void componentMovedOrResized   (juce::Component& component, bool wasMoved, bool wasResized) override;
    void componentVisibilityChanged(juce::Component& component) override;
    void componentBeingDeleted     (juce::Component& component) override;

    void place     (Node& node);
    void refreshAll();

    KitUI::EditCanvas& nodeCanvas;
    OrnamentLibraries& ornamentLibraries;

    std::map<juce::Component*, std::unique_ptr<OrnamentMarkView>> views;

    JuceKit::TreeWatcher librariesWatcher { *this, ornamentLibraries.libraries };
};
