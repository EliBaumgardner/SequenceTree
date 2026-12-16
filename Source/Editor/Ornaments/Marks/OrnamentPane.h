#pragma once

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <juce_data_structures/juce_data_structures.h>

#include <functional>

/*
    OrnamentPane is the ornament button on BottomBar. The button displays the active ornament's
    symbol. A click toggles the tool that applies the ornament to graph nodes. A right-click opens
    OrnamentWindow to choose or edit an ornament.
*/

class OrnamentLibraries;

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
