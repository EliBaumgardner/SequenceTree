#pragma once

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <juce_data_structures/juce_data_structures.h>

#include <functional>

/*
    The ornament tool's button on the bottom bar. Clicking it turns the ornament tool on or off,
    right-clicking asks for the ornament window, and the button draws the active ornament's symbol
    over a small grid (or a wave icon when there is no symbol), with the ornament's name in its
    tooltip. It redraws whenever the active ornament, its name or its symbol changes.

    BottomBar owns it.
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
