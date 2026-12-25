export module SequenceTree.Editor:OrnamentCanvas;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

import :NodeArrowCanvas;

/*
    OrnamentCanvas shows the steps of an ornament relative to the note it decorates. The
    horizontal line marks the original pitch. A ring identifies the step that represents the
    original note in the phrase. The user can transpose that step, so the ring can sit above or
    below the line.
*/

export class FigureDocument;

export class OrnamentCanvas : public NodeArrowCanvas
{
public:

    OrnamentCanvas(FigureDocument& document, juce::ValueTree canvasSettings);

    void paint(juce::Graphics& graphics) override;

    void rebuildFromNodeMap(const juce::ValueTree& stateTree) override;
    void nodeCreated       (KitUI::CanvasNode& node) override;
    void prepareArrow      (KitUI::CanvasArrow& arrow) override;

    void refreshHost();

    std::unique_ptr<KitUI::CanvasNode> makeNode(const juce::ValueTree& nodeTree) override;

    static constexpr int initialViewColumns = 4;

    bool rebuildRequested = false;

    juce::VBlankAttachment updateFrames;

    KitUI::GridMultiplier gridMultiplier;
};