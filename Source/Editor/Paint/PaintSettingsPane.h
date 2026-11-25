#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/Theme/Theme.h>
#include "PaintToolSettings.h"

/*
    The paint tool's brush settings shown as a pane that floats over the canvas while the paint tool
    is active, so the colour, size and rate can be changed between strokes without reopening a menu.
    It is drawn like the popup menus, but it is not one: painting on the canvas leaves it open, and
    it goes away when the paint tool is turned off.

    BottomBar owns it and places it above the paint button; the editor adds it to the window above
    the bars. The settings inside it are the same ones the paint button's right-click menu shows,
    so they move into this pane each time it is shown.
*/

class PaintSettingsPane : public juce::Component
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
