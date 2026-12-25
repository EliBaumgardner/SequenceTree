module SequenceTree.Editor;

BottomBar::BottomBar(NodeCanvas& nodeCanvas, GraphDocument& graphDocument, juce::ValueTree colourPresets, OrnamentLibraries& ornamentLibraries)
    : KitUI::Bar   (nodeCanvas, Orientation::Horizontal, 0.0f),
      ornamentPane (ornamentLibraries),
      paintSettings(paintPanel),
      nodeCanvas   (nodeCanvas),
      paintPanel   (nodeCanvas.valueField, colourPresets, graphDocument.undoManager),
      bindPane     (graphDocument.canvasSettings, graphDocument.undoManager)
{
    configureComponents();

    ornamentPane.onToolRequested = [this]() {
        this->nodeCanvas.tools.toggle(CanvasTool::Ornament);
    };

    addAndMakeVisible(paintPane);
    addAndMakeVisible(toolPane);

    addAndMakeVisible(bindPane);
    addAndMakeVisible(ornamentPane);
}

void BottomBar::configureComponents() {
    paintTool = &paintPane.addButton(KitUI::IconLibrary::get().brush, "Brush", [this]()
            {
                 if (this->nodeCanvas.tools.active == CanvasTool::Paint) {
                     this->nodeCanvas.tools.select(CanvasTool::None);

                     return;
                 }

                 this->nodeCanvas.tools.select(CanvasTool::Paint);

                 paintPanel.setPaintMode(paintPanel.paintLayer);
            });

    spanTool = &toolPane.addButton(KitUI::IconLibrary::get().dashedBox, "Node Span", [this]()
            {
               if (this->nodeCanvas.tools.active == CanvasTool::Span) {
                   this->nodeCanvas.tools.select(CanvasTool::None);

                   return;
               }

               this->nodeCanvas.tools.select(CanvasTool::Span);
            });

    paintTool->state.look = KitUI::ButtonState::Look::Raised;
    spanTool->state.look  = KitUI::ButtonState::Look::Raised;

    paintTool->onRightClick = [this]() {
        showPaintMenu();
    };

    paintPane.look    = KitUI::ButtonPane::Look::Flat;
    toolPane.look     = KitUI::ButtonPane::Look::Flat;
    bindPane.look     = KitUI::ButtonPane::Look::Flat;
    ornamentPane.look = KitUI::ButtonPane::Look::Flat;
}

void BottomBar::resized()
{
    const KitUI::Bar::Layout layout = makeLayout();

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

        case Node::DisplayMode::CountLimit:
        case Node::DisplayMode::Channel:
        case Node::DisplayMode::RepeatValue:
        case Node::DisplayMode::Probability:
            break;
    }
}

void BottomBar::applyActiveTool(CanvasTool tool)
{
    paintTool->setSelected(tool == CanvasTool::Paint);
    spanTool->setSelected(tool == CanvasTool::Span);
    ornamentPane.button->setSelected(tool == CanvasTool::Ornament);

    paintSettings.setShown(tool == CanvasTool::Paint);

    placePaintSettings();
}

int BottomBar::narrowestWidth()
{
    const KitUI::Bar::Layout layout = makeLayout();

    return layoutLength(layout);
}

KitUI::Bar::Layout BottomBar::makeLayout()
{
    const int height        = getContentBounds().getHeight();
    const int paintWidth    = paintPane.idealWidth(height);

    const int ornamentWidth = ornamentPane.idealWidth(height);
    const int toolWidth     = toolPane.idealWidth(height);
    const int bindWidth     = bindPane.idealWidth(height);

    const KitUI::Bar::Group paintGroup { { &paintPane, paintWidth } };
    const KitUI::Bar::Group toolGroup      { { &ornamentPane, ornamentWidth, unrelatedItemSpace }, { &toolPane, toolWidth } };
    const KitUI::Bar::Group bindGroup      { { &bindPane, bindWidth } };

    return { { paintGroup }, { toolGroup, bindGroup } };
}

void BottomBar::showPaintMenu()
{
    KitUI::ContextMenu menu;

    if (nodeCanvas.tools.active == CanvasTool::Paint) {
        return;
    }

    menu.addComponent(paintPanel, KitUI::Theme::menuContentWidth, PaintToolSettings::menuHeight);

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
