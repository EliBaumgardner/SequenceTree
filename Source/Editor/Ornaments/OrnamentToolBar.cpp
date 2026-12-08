#include "OrnamentToolBar.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Theme/IconLibrary.h>
#include <ArsNovaUI/Theme/Theme.h>

OrnamentToolBar::OrnamentToolBar()
    : ArsNovaUI::Bar(Orientation::Vertical, insetRatio)
{
    configurePanes();

    addAndMakeVisible(libraryPane);
    addAndMakeVisible(undoRedoPane);

    addChildComponent(nodePane);
    addChildComponent(symbolPane);
    addChildComponent(publishPane);
}

void OrnamentToolBar::resized()
{
    const auto bounds = getContentBounds();

    const ArsNovaUI::ButtonPane::Grid grid = gridForWidth(bounds.getWidth());

    const PaneStack topStack    = shownPanes({ &libraryPane, &undoRedoPane });
    const PaneStack bottomStack = shownPanes({ &nodePane, &symbolPane, &publishPane });

    const int bottomHeight = stackHeight(ConstPaneStack(bottomStack.begin(), bottomStack.end()), grid);
    const int bottomTop    = bounds.getBottom() - bottomHeight;

    dividerPositions.clear();

    placeStack(topStack, bounds, grid);
    placeStack(bottomStack, bounds.withTop(bottomTop), grid);

    repaint();
}

int OrnamentToolBar::narrowestHeight() const
{
    const int barInset  = juce::roundToInt(barWidth * insetRatio);
    const int paneWidth = barWidth - barInset * 2;

    const ArsNovaUI::ButtonPane::Grid grid = gridForWidth(paneWidth);

    const ConstPaneStack topStack    { &libraryPane, &undoRedoPane };
    const ConstPaneStack bottomStack { &nodePane, &symbolPane, &publishPane };

    return barInset * 2 + stackHeight(topStack, grid) + unrelatedItemSpace + stackHeight(bottomStack, grid);
}

void OrnamentToolBar::paintOverBar(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const float dividerLength = getWidth() * dividerWidthRatio;
    const float dividerLeft   = (getWidth() - dividerLength) * 0.5f;
    const float dividerSpan   = static_cast<float>(dividerWidth);

    graphics.setColour(lookAndFeel.borderStrongColour);

    for (const int dividerY : dividerPositions) {
        const juce::Rectangle<float> divider(dividerLeft, static_cast<float>(dividerY), dividerLength, dividerSpan);

        graphics.fillRect(divider);
    }
}

void OrnamentToolBar::configurePanes()
{
    nodePane.selection     = ArsNovaUI::ButtonPane::Selection::ExclusiveOrNone;
    addButton              = &libraryPane.addButton(ArsNovaUI::IconLibrary::get().add, "Add a library or ornament");
    hostButton             = &nodePane.addButton(ArsNovaUI::IconLibrary::get().hostNode, "Host node");
    nodeButton             = &nodePane.addButton(ArsNovaUI::IconLibrary::get().circle, "Node (deselect for arrows)");
    symbolButton           = &symbolPane.addButton(ArsNovaUI::IconLibrary::get().pencil, "Draw symbol");
    publishButton          = &publishPane.addButton(ArsNovaUI::IconLibrary::get().upload, "Publish");
    hostButton->state.look = ArsNovaUI::ButtonState::Look::Raised;
    nodeButton->state.look = ArsNovaUI::ButtonState::Look::Raised;

    for (ArsNovaUI::ButtonPane* pane : { &libraryPane, &undoRedoPane, &nodePane, &symbolPane, &publishPane }) {
        pane->look = ArsNovaUI::ButtonPane::Look::Flat;
    }
}

void OrnamentToolBar::placeStack(const PaneStack& stack, juce::Rectangle<int> area, const ArsNovaUI::ButtonPane::Grid& grid)
{
    constexpr int spaceBelowDivider = dividerWidth + unrelatedItemSpace;

    for (ArsNovaUI::ButtonPane* pane : stack) {
        const int height = paneHeight(*pane, grid);

        pane->gridLayout = grid;
        pane->setBounds(area.removeFromTop(height));

        if (pane == stack.back()) {
            continue;
        }

        area.removeFromTop(unrelatedItemSpace);

        dividerPositions.push_back(area.getY());

        area.removeFromTop(spaceBelowDivider);
    }
}

OrnamentToolBar::PaneStack OrnamentToolBar::shownPanes(const PaneStack& stack)
{
    PaneStack shown;

    for (ArsNovaUI::ButtonPane* pane : stack) {
        if (pane->isVisible()) {
            shown.push_back(pane);
        }
    }

    return shown;
}

ArsNovaUI::ButtonPane::Grid OrnamentToolBar::gridForWidth(int paneWidth)
{
    constexpr int edgeInset = 0;

    const int cellHeight = juce::roundToInt(paneWidth * ArsNovaUI::Theme::buttonAspectRatio);

    return { paneWidth, cellHeight, ArsNovaUI::Theme::buttonGap, edgeInset };
}

int OrnamentToolBar::paneHeight(const ArsNovaUI::ButtonPane& pane, const ArsNovaUI::ButtonPane::Grid& grid)
{
    const int buttonCount  = pane.getNumChildComponents();
    const int trailingGaps = buttonCount - 1;
    const int gapCount     = juce::jmax(0, trailingGaps);

    return grid.edgeInset * 2 + buttonCount * grid.cellHeight + gapCount * grid.gap;
}

int OrnamentToolBar::stackHeight(const ConstPaneStack& stack, const ArsNovaUI::ButtonPane::Grid& grid)
{
    int height = 0;

    for (const ArsNovaUI::ButtonPane* pane : stack) {
        height += paneHeight(*pane, grid) + dividerSeparation;
    }

    return juce::jmax(0, height - dividerSeparation);
}
