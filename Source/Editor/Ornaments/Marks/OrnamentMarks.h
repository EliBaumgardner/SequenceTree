#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/Canvas/EditCanvas.h>
#include <map>
#include <memory>

#include "OrnamentMarkView.h"

/*
    The marks on the canvas for the nodes that carry an ornament: one for each such node, on its top
    edge, following it as it moves, resizes, hides or is deleted. A mark shows the ornament's
    symbol, or a missing marker when the patch does not hold the ornament or its figure is not
    complete, so that it plays nothing. The marks are refreshed whenever the patch's ornaments
    change.

    NodeCanvas owns it.
*/

class Node;
class OrnamentLibraries;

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
