#include "BottomBar.h"
#include <ArsNovaUI/Theme/IconLibrary.h>
#include "Processor/Document/Schema/TypedProperties.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Editor/Canvas/NodeCanvas.h"

#include "Core/Model/NodeInfo.h"
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Editor/Canvas/GraphDocument.h"

#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

BottomBar::BottomBar(NodeCanvas& nodeCanvas, GraphDocument& graphDocument, juce::ValueTree colourPresets, OrnamentLibraries& ornamentLibraries)
    : ArsNovaUI::Bar(nodeCanvas, Orientation::Horizontal, 0.0f),
      ornamentPane  (ornamentLibraries),
      paintSettings (paintPanel),
      nodeCanvas    (nodeCanvas),
      paintPanel    (nodeCanvas.valueField, colourPresets, graphDocument.undoManager),
      bindPane      (graphDocument.canvasSettings, graphDocument.undoManager)
{
    configureComponents();

    ornamentPane.onToolRequested = [this]() {
        this->nodeCanvas.toggleTool(NodeCanvas::CanvasTool::Ornament);
    };

    addAndMakeVisible(paintPane);
    addAndMakeVisible(toolPane);

    addAndMakeVisible(bindPane);
    addAndMakeVisible(ornamentPane);
}

void BottomBar::configureComponents() {
    paintTool = &paintPane.addButton(ArsNovaUI::IconLibrary::get().brush, "Brush", [this]()
            {
                 if (this->nodeCanvas.activeTool == NodeCanvas::CanvasTool::Paint) {
                     this->nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::None);

                     return;
                 }

                 this->nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::Paint);

                 paintPanel.setPaintMode(paintPanel.paintLayer);
            });


    spanTool = &toolPane.addButton(ArsNovaUI::IconLibrary::get().dashedBox, "Node Span", [this]()
            {
               if (this->nodeCanvas.activeTool == NodeCanvas::CanvasTool::Span) {
                   this->nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::None);

                   return;
               }

               this->nodeCanvas.setActiveTool(NodeCanvas::CanvasTool::Span);
            });


    paintTool->state.look = ArsNovaUI::ButtonState::Look::Raised;
    spanTool->state.look  = ArsNovaUI::ButtonState::Look::Raised;

    paintTool->onRightClick = [this]() {
        showPaintMenu();
    };

    paintPane.look    = ArsNovaUI::ButtonPane::Look::Flat;
    toolPane.look     = ArsNovaUI::ButtonPane::Look::Flat;
    bindPane.look     = ArsNovaUI::ButtonPane::Look::Flat;
    ornamentPane.look = ArsNovaUI::ButtonPane::Look::Flat;
}

void BottomBar::resized()
{
    const ArsNovaUI::Bar::Layout layout = makeLayout();

    placeLayout(layout);

    placePaintSettings();
}

void BottomBar::parentHierarchyChanged()
{
    juce::Component* const parent = getParentComponent();

    if (parent != nullptr && paintSettings.getParentComponent() != parent) {
        parent->addChildComponent(paintSettings);
    }
}

void BottomBar::applyDisplayMode(Node::DisplayMode mode)
{
    switch (mode) {
        case Node::DisplayMode::Pitch:    paintPanel.setPaintMode(ValueField::PaintLayer::Pitch);    break;
        case Node::DisplayMode::Velocity: paintPanel.setPaintMode(ValueField::PaintLayer::Velocity); break;

        case Node::DisplayMode::Duration:
        case Node::DisplayMode::CountLimit:
        case Node::DisplayMode::Channel:
        case Node::DisplayMode::RepeatValue:
        case Node::DisplayMode::Probability:
            break;
    }
}

void BottomBar::applyActiveTool(NodeCanvas::CanvasTool tool)
{
    paintTool->setSelected(tool == NodeCanvas::CanvasTool::Paint);
    spanTool->setSelected(tool == NodeCanvas::CanvasTool::Span);
    ornamentPane.button->setSelected(tool == NodeCanvas::CanvasTool::Ornament);

    paintSettings.setShown(tool == NodeCanvas::CanvasTool::Paint);

    placePaintSettings();
}

int BottomBar::narrowestWidth()
{
    const ArsNovaUI::Bar::Layout layout = makeLayout();

    return layoutWidth(layout);
}

ArsNovaUI::Bar::Layout BottomBar::makeLayout()
{
    const int height        = getContentBounds().getHeight();
    const int paintWidth    = paintPane.idealWidth(height);

    const int ornamentWidth = ornamentPane.idealWidth(height);
    const int toolWidth     = toolPane.idealWidth(height);
    const int bindWidth     = bindPane.idealWidth(height);

    const ArsNovaUI::Bar::Group paintGroup { { &paintPane, paintWidth } };
    const ArsNovaUI::Bar::Group toolGroup  { { &ornamentPane, ornamentWidth, unrelatedItemSpace }, { &toolPane, toolWidth } };
    const ArsNovaUI::Bar::Group bindGroup  { { &bindPane, bindWidth } };

    return { { paintGroup }, { toolGroup, bindGroup } };
}

void BottomBar::showPaintMenu()
{
    ArsNovaUI::ContextMenu menu;

    if (nodeCanvas.activeTool == NodeCanvas::CanvasTool::Paint) {
        return;
    }

    menu.addComponent(paintPanel, ArsNovaUI::Theme::menuContentWidth, PaintToolSettings::menuHeight);

    menu.show(*paintTool);
}

void BottomBar::placePaintSettings()
{
    juce::Component* const host = paintSettings.getParentComponent();

    if (host != nullptr) {
        const juce::Rectangle<int> buttonBounds    = paintTool->getLocalBounds();
        const juce::Rectangle<int> paintButtonArea = host->getLocalArea(paintTool, buttonBounds);
        const juce::Rectangle<int> hostBounds      = host->getLocalBounds();
        const juce::Rectangle<int> paneBounds      = PaintSettingsPane::boundsAbove(paintButtonArea, hostBounds);

        paintSettings.setBounds(paneBounds);
    }
}
