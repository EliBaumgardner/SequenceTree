#pragma once

#include <ArsNovaUI/Editors/LabeledEditor.h>
#include <ArsNovaUI/Theme/Theme.h>

/*
    One labelled number field laid out as a row of a pop-up menu: the label lines up with the text
    of the menu's other items, past the space their ticks take, and the field sits at the right edge
    at a fixed share of the menu's width. Scrolling over the field steps its value. The bottom bar's
    menus, the paint settings and the allowed-traversals list use it, so every number field in a
    menu looks the same.
*/

class MenuFieldRow : public ArsNovaUI::LabeledEditor
{
public:

    explicit MenuFieldRow(juce::UndoManager& undoManager);

    void resized() override;

    static constexpr int edgeInset     = static_cast<int>(ArsNovaUI::Theme::popupMenuItemInset + ArsNovaUI::Theme::popupMenuTextInset);
    static constexpr int tickGutter    = ArsNovaUI::Theme::popupMenuItemHeight - static_cast<int>(ArsNovaUI::Theme::popupMenuItemGap * 2.0f);
    static constexpr int labelInset    = edgeInset + tickGutter - ArsNovaUI::Theme::popupMenuPadding;

    static constexpr float controlWidthRatio  = 0.36f;
    static constexpr float controlHeightRatio = 0.72f;

    static constexpr int controlWidth  = static_cast<int>(ArsNovaUI::Theme::menuContentWidth * controlWidthRatio);
    static constexpr int controlHeight = static_cast<int>(ArsNovaUI::Theme::popupMenuItemHeight * controlHeightRatio);
};
