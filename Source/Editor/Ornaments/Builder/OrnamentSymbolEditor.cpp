module SequenceTree.Editor;

static juce::MouseCursor makeToolCursor(const juce::Path& glyph, juce::Point<int> hotSpot)
{
    const KitUI::Theme baseTheme;

    const int cursorPixels = static_cast<int>(KitUI::Theme::glyphGridSize * OrnamentSymbolEditor::cursorScale);

    const float inkWidth = KitUI::Theme::glyphGridSize * KitUI::Theme::glyphStrokeRatio;

    const juce::PathStrokeType ink (inkWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    const juce::PathStrokeType halo(OrnamentSymbolEditor::cursorHaloWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Image image(juce::Image::ARGB, cursorPixels, cursorPixels, true, juce::SoftwareImageType());

    juce::Graphics graphics(image);

    graphics.addTransform(juce::AffineTransform::scale(OrnamentSymbolEditor::cursorScale));
    graphics.setColour(baseTheme.windowColour);
    graphics.strokePath(glyph, halo);
    graphics.setColour(baseTheme.textColour);
    graphics.strokePath(glyph, ink);

    return juce::MouseCursor(image, hotSpot.x, hotSpot.y, OrnamentSymbolEditor::cursorScale);
}

OrnamentSymbolEditor::OrnamentSymbolEditor(OrnamentLibraries& ornamentLibraries, juce::UndoManager& undoManager)
    : sizeField        (undoManager),
      ornamentLibraries(ornamentLibraries),
      undoManager      (undoManager)
{
    const juce::Path& pencilGlyph = KitUI::IconLibrary::get().pencil.layers.front().path;
    const juce::Path& eraserGlyph = KitUI::IconLibrary::get().eraser.layers.front().path;

    configureToolButtons();

    configureSizeField();

    pencilCursor = makeToolCursor(pencilGlyph, pencilHotSpot);
    eraserCursor = makeToolCursor(eraserGlyph, eraserHotSpot);

    addAndMakeVisible(toolPane);
    addAndMakeVisible(clearButton);
    addAndMakeVisible(sizeField);
}

void OrnamentSymbolEditor::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const float strokeWidth = drawingArea.getWidth() * brushWidth;
    const float dashes[]    = { dashLength, dashLength };

    juce::Path toolOutline;

    graphics.setColour(lookAndFeel.canvasColour);
    graphics.fillRect(getLocalBounds());

    graphics.setColour(lookAndFeel.borderStrongColour);
    graphics.drawRoundedRectangle(drawingArea, KitUI::Theme::paneCornerRadius, KitUI::Theme::borderThickness);

    graphics.setColour(lookAndFeel.textColour);

    const OrnamentProperties properties(ornament);

    const juce::String storedSymbol = properties.symbol;

    const std::vector<JuceKit::SymbolStroke> symbolStrokes = OrnamentSymbol::read(storedSymbol);

    lookAndFeel.drawStrokeSymbol(graphics, drawingArea, symbolStrokes);

    graphics.strokePath(stroke, juce::PathStrokeType(strokeWidth, juce::PathStrokeType::curved, juce::PathStrokeType::butt));

    if (! cursorPosition.has_value()) {
        return;
    }

    toolOutline.addEllipse(juce::Rectangle<float>(strokeWidth, strokeWidth).withCentre(*cursorPosition));

    juce::PathStrokeType(KitUI::Theme::borderThickness).createDashedStroke(toolOutline, toolOutline, dashes, 2);

    graphics.setColour(lookAndFeel.textColour);
    graphics.fillPath(toolOutline);
}

void OrnamentSymbolEditor::resized()
{
    const auto bounds = getLocalBounds().toFloat();

    const float side = juce::jmin(bounds.getWidth(), bounds.getHeight()) * (1.0f - drawingInsetRatio * 2.0f);

    auto topRow = getLocalBounds().reduced(toolPaneInset).removeFromTop(toolPaneHeight);

    const int toolPaneWidth  = toolPane.idealWidth(toolPaneHeight);
    const int sizeFieldWidth = sizeLabelWidth + sizeFieldGap + sizeEditorWidth;

    drawingArea = bounds.withSizeKeepingCentre(side, side);

    toolPane.setBounds(topRow.removeFromLeft(toolPaneWidth));
    topRow.removeFromLeft(sizeFieldGap);

    sizeField.setBounds(topRow.removeFromLeft(sizeFieldWidth));
    clearButton.setBounds(getLocalBounds().reduced(clearButtonInset).removeFromTop(clearButtonSize).removeFromRight(clearButtonSize));
}

void OrnamentSymbolEditor::mouseDown(const juce::MouseEvent& event)
{
    lastPoint      = event.position;
    cursorPosition = event.position;

    if (tool == SymbolTool::Eraser) {
        undoManager.beginNewTransaction();

        eraseAlong(event.position);

        return;
    }

    stroke.clear();
    stroke.startNewSubPath(lastPoint);

    repaint();
}

void OrnamentSymbolEditor::mouseDrag(const juce::MouseEvent& event)
{
    cursorPosition = event.position;

    if (tool == SymbolTool::Eraser) {
        eraseAlong(event.position);

        return;
    }

    if (event.position.getDistanceFrom(lastPoint) < pointSpacing) {
        return;
    }

    lastPoint = event.position;

    stroke.lineTo(lastPoint);

    repaint();
}

void OrnamentSymbolEditor::mouseUp(const juce::MouseEvent& event)
{
    juce::Path normalised = stroke;

    stroke.clear();

    repaint();

    if (! ornament.isValid() || normalised.getLength() <= 0.0f || drawingArea.isEmpty()) {
        return;
    }

    const float unitScale = 1.0f / drawingArea.getWidth();

    normalised.applyTransform(juce::AffineTransform::translation(-drawingArea.getX(), -drawingArea.getY()).scaled(unitScale));

    const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

    OrnamentSymbol::addStroke(ornament, normalised, brushWidth, edit);
}

void OrnamentSymbolEditor::mouseMove(const juce::MouseEvent& event)
{
    cursorPosition = event.position;

    repaint();
}

void OrnamentSymbolEditor::mouseExit(const juce::MouseEvent& event)
{
    cursorPosition.reset();

    repaint();
}

juce::MouseCursor OrnamentSymbolEditor::getMouseCursor()
{
    if (tool == SymbolTool::Eraser) {
        return eraserCursor;
    }

    return pencilCursor;
}

void OrnamentSymbolEditor::configureToolButtons()
{
    KitUI::IconButton& pencilButton = toolPane.addButton(KitUI::IconLibrary::get().pencil, "Pencil: draw the symbol", [this]() { tool = SymbolTool::Pencil; });

    toolPane.addButton(KitUI::IconLibrary::get().eraser, "Eraser: rub out what it touches", [this]() { tool = SymbolTool::Eraser; });

    toolPane.selection = KitUI::ButtonPane::Selection::Exclusive;
    toolPane.setSelectedButton(&pencilButton);

    clearButton.icon = &KitUI::IconLibrary::get().remove;
    clearButton.setTooltip("Clear symbol");

    clearButton.onClick = [this]() {
        OrnamentProperties properties(ornament);

        const JuceKit::Edit edit = JuceKit::Edit::begin(this->undoManager);

        properties.symbol.setValue({}, edit);
    };
}

void OrnamentSymbolEditor::configureSizeField()
{
    sizeField.labelWidth = sizeLabelWidth;
    sizeField.gap        = sizeFieldGap;

    sizeField.label.setJustificationType(juce::Justification::centredRight);
    sizeField.label.setText("Size", juce::dontSendNotification);

    sizeField.editor.wheelResponse = KitUI::ValueEditor::WheelResponse::StepValue;
    sizeField.editor.backdrop      = KitUI::ValueEditor::Backdrop::Gauge;
    sizeField.editor.setJustification(juce::Justification::centredLeft);
    sizeField.editor.setFormat(std::make_unique<KitUI::NumberFormat>(minBrushPercent, maxBrushPercent, brushDecimalPlaces));
    sizeField.editor.boundValue = brushWidth * percent;

    sizeField.editor.onValueChange = [this]() {
        brushWidth = static_cast<float>(sizeField.editor.boundValue.getValue()) / percent;

        repaint();
    };
}

void OrnamentSymbolEditor::eraseAlong(juce::Point<float> target)
{
    const float distance    = lastPoint.getDistanceFrom(target);
    const float radius      = drawingArea.getWidth() * brushWidth * 0.5f;
    const float stepLength  = juce::jmax(radius * eraserStepRatio, pointSpacing);
    const float scale       = 1.0f / drawingArea.getWidth();
    const float eraseRadius = brushWidth * 0.5f;

    const int stepsNeeded = static_cast<int>(std::ceil(distance / stepLength));
    const int steps       = juce::jmax(1, stepsNeeded);

    repaint();

    if (! ornament.isValid() || drawingArea.isEmpty()) {
        return;
    }

    for (int step = 1; step <= steps; ++step) {
        const auto centre = (lastPoint + (target - lastPoint) * (static_cast<float>(step) / steps) - drawingArea.getPosition()) * scale;

        OrnamentSymbol::erase(ornament, centre, eraseRadius, JuceKit::Edit::join(undoManager));
    }

    lastPoint = target;
}
