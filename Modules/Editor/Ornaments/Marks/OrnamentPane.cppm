module;

#include <functional>

export module SequenceTree.Editor:OrnamentPane;

import SequenceTree.Interface;
import SequenceTree.Processor;

/*
    OrnamentPane is the ornament button on BottomBar. The button displays the active ornament's
    symbol. A click toggles the tool that applies the ornament to graph nodes. A right-click opens
    OrnamentWindow to choose or edit an ornament.
*/

class OrnamentPane : public ArsNovaUI::ButtonPane, private juce::ValueTree::Listener
{
public:

    explicit OrnamentPane(OrnamentLibraries& ornamentLibraries);

    ~OrnamentPane() override;

    std::function<void()> onToolRequested;
    std::function<void()> onWindowRequested;

    ArsNovaUI::IconButton* button = nullptr;

private:

    void paintGlyph(juce::Graphics& graphics, juce::Rectangle<float> bounds, const ArsNovaUI::ButtonState& state);
    void showActiveOrnamentName ();

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    static constexpr float gridCellsPerHeight = 5.0f;

    OrnamentLibraries& ornamentLibraries;
};
