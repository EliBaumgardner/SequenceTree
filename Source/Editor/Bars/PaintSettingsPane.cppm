export module SequenceTree.Editor:PaintSettingsPane;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :PaintToolSettings;

/*
    PaintSettingsPane keeps the brush controls visible above the graph while the user paints. It
    displays the same controls as the brush menu so the user can adjust the current brush without
    leaving the tool.
*/

export class PaintSettingsPane : public juce::Component
{
public:

    explicit PaintSettingsPane(PaintToolSettings& settings);

    void paint(juce::Graphics& graphics) override;
    void resized () override;

    void setShown(bool shouldShow);

    static juce::Rectangle<int> boundsAbove(juce::Rectangle<int> anchor, juce::Rectangle<int> limits);

    PaintToolSettings& settings;

    static constexpr int anchorGap  = 4;
    static constexpr int paneWidth  = KitUI::Theme::menuContentWidth + KitUI::Theme::popupMenuBorderSize * 2;
    static constexpr int paneHeight = PaintToolSettings::menuHeight + KitUI::Theme::popupMenuBorderSize * 2;
};
