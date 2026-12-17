export module SequenceTree.Editor:PaintSettingsPane;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Standard;

import :PaintToolSettings;

/*
    PaintSettingsPane keeps the brush controls above the canvas while the paint tool is active.
    BottomBar uses PaintSettingsPane::setShown to move the same PaintToolSettings controls between
    the floating pane and the paint button's menu. Painting leaves the pane open.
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
    static constexpr int paneWidth  = ArsNovaUI::Theme::menuContentWidth + ArsNovaUI::Theme::popupMenuBorderSize * 2;
    static constexpr int paneHeight = PaintToolSettings::menuHeight + ArsNovaUI::Theme::popupMenuBorderSize * 2;
};
