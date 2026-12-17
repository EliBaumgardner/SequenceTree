module;

#include <map>
#include <memory>

export module SequenceTree.Editor:OrnamentMarks;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

import :Node;
import :OrnamentMarkView;

/*
    OrnamentMarks keeps an OrnamentMarkView aligned with each ornamented node on NodeCanvas.
    OrnamentMarks::refresh looks up the ornament in the patch and shows a missing ornament
    indicator if the ornament is absent or the sequence of notes is incomplete.
*/

class OrnamentMarks : private juce::ValueTree::Listener, private juce::ComponentListener
{
public:

    OrnamentMarks(ArsNovaUI::EditCanvas& nodeCanvas, OrnamentLibraries& ornamentLibraries);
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

    ArsNovaUI::EditCanvas& nodeCanvas;
    OrnamentLibraries&     ornamentLibraries;

    std::map<juce::Component*, std::unique_ptr<OrnamentMarkView>> views;
};
