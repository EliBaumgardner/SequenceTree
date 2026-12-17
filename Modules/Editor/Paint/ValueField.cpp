module;

#include <juce_graphics/juce_graphics.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

ValueField::ValueField(ArsNovaUI::EditCanvas& nodeCanvas, GraphState& graphState)
    : renderer  (nodeCanvas.nodeManager, graphState),
      nodeCanvas(nodeCanvas),
      graphState(graphState)
{
    mouseTargets = { .nodes = false, .nodeParts = false };
}

ValueField::~ValueField()
{
    stopTimer();
}

bool ValueField::respondToToolMouse(const juce::MouseEvent& event, MouseAction action)
{
    const juce::Point<float> canvasPosition = event.getEventRelativeTo(&nodeCanvas).position;

    const bool brushButtonDown = event.mods.isLeftButtonDown() || event.mods.isRightButtonDown();
    const bool strokeStarts    = action == MouseAction::Down;
    const bool erases          = event.mods.isRightButtonDown();

    if (action == MouseAction::Up) {
        endStroke();

        return true;
    }

    if (brushButtonDown) {
        paintStroke(canvasPosition, strokeStarts, erases);
    }

    return true;
}

void ValueField::switchTool(juce::Component& canvas, ToolSwitch toolSwitch)
{
    paintActive = toolSwitch == ToolSwitch::Selected;

    if (! paintActive) {
        endStroke();

        canvas.setMouseCursor(juce::MouseCursor::NormalCursor);

        return;
    }

    updateBrushCursor();

    refresh();
}

void ValueField::setActivePaintLayer(PaintLayer layer)
{
    activePaintLayer = layer;

    if (paintActive) {
        renderer.rebuild(paintLayerValueId(), brushColour);
    }

    nodeCanvas.repaint();
}

void ValueField::updateBrushCursor()
{
    if (! paintActive) {
        return;
    }

    const int brushDiameter = static_cast<int>(brushRadius * viewZoom * 2.0f);
    const int cursorSize    = juce::jmax(1, brushDiameter);
    const int hotspot       = cursorSize / 2;

    juce::Image cursorImage(juce::Image::ARGB, cursorSize, cursorSize, true);

    juce::Graphics cursorGraphics(cursorImage);

    cursorGraphics.setColour(juce::Colours::black);
    cursorGraphics.drawEllipse(cursorImage.getBounds().toFloat().reduced(1.0f), 1.0f);

    nodeCanvas.setMouseCursor(juce::MouseCursor(cursorImage, hotspot, hotspot));
}

void ValueField::refreshAround(int nodeId)
{
    const ArsNovaUI::CanvasNode* const node = nodeCanvas.nodeManager.find(nodeId);

    if (!paintActive || node == nullptr || !renderer.image.isValid()) {
        return;
    }

    const auto nodeCentre = node->getBounds().getCentre().toFloat();

    const auto graphArea = renderer.redrawAround(nodeCentre, paintLayerValueId());

    if (!graphArea.isEmpty()) {
        const auto dirtyArea = graphArea.transformedBy(nodeCanvas.viewTransform).getSmallestIntegerContainer();

        nodeCanvas.repaint(dirtyArea);
    }
}

void ValueField::refresh()
{
    if (! paintActive) {
        return;
    }

    renderer.rebuild(paintLayerValueId(), brushColour);

    nodeCanvas.repaint();
}

void ValueField::paintStroke(juce::Point<float> canvasPosition, bool isStart, bool erase)
{
    if (isStart) {
        nodeCanvas.document.undoManager.beginNewTransaction();

        stroke.state = BrushStroke::Painting;

        if (erase) {
            stroke.state = BrushStroke::Erasing;
        }

        reseedStroke();

        stroke.previousPoint = canvasPosition;

        startTimerHz(dwellTimerHz);
    }

    stroke.currentPoint = canvasPosition;

    accumulateStroke(stroke.previousPoint, canvasPosition);

    applyPaintToNodes(stroke.previousPoint, canvasPosition);

    stroke.previousPoint = canvasPosition;
}

void ValueField::reseedStroke()
{
    if (stroke.state == BrushStroke::Idle) {
        return;
    }

    ensurePaintBuffers();

    std::ranges::fill(stroke.mask, 0.0f);

    seedStrokeDensityFromNodes();
}

void ValueField::endStroke()
{
    if (stroke.state == BrushStroke::Idle) {
        return;
    }

    stroke.state = BrushStroke::Idle;

    stopTimer();
}

void ValueField::accumulateStroke(juce::Point<float> from, juce::Point<float> to, bool rearm)
{
    const int   canvasWidth     = nodeCanvas.getWidth();
    const int   canvasHeight    = nodeCanvas.getHeight();
    const float viewBrushRadius = brushRadius * viewZoom;

    if (canvasWidth <= 0 || canvasHeight <= 0) {
        return;
    }

    ensurePaintBuffers();

    if (viewBrushRadius <= 0.0f) {
        return;
    }

    const float strokeLeft   = juce::jmin(from.x, to.x) - viewBrushRadius - 1.0f;
    const float strokeRight  = juce::jmax(from.x, to.x) + viewBrushRadius + 1.0f;
    const float strokeTop    = juce::jmin(from.y, to.y) - viewBrushRadius - 1.0f;
    const float strokeBottom = juce::jmax(from.y, to.y) + viewBrushRadius + 1.0f;
    const float strokeX      = to.x - from.x;
    const float strokeY      = to.y - from.y;
    const float strokeSquare = strokeX * strokeX + strokeY * strokeY;

    const int lastCanvasColumn = canvasWidth - 1;
    const int lastCanvasRow    = canvasHeight - 1;
    const int leftCell         = static_cast<int>(std::floor(strokeLeft));
    const int rightCell        = static_cast<int>(std::ceil(strokeRight));
    const int topCell          = static_cast<int>(std::floor(strokeTop));
    const int bottomCell       = static_cast<int>(std::ceil(strokeBottom));
    const int firstColumn      = juce::jmax(0, leftCell);
    const int lastColumn       = juce::jmin(lastCanvasColumn, rightCell);
    const int firstRow         = juce::jmax(0, topCell);
    const int lastRow          = juce::jmin(lastCanvasRow, bottomCell);

    std::vector<float>& density = paintDensity[activePaintLayer];

    if (lastColumn < firstColumn || lastRow < firstRow) {
        return;
    }

    for (int row = firstRow; row <= lastRow; ++row) {
        for (int column = firstColumn; column <= lastColumn; ++column) {
            const float offsetX = static_cast<float>(column) - from.x;
            const float offsetY = static_cast<float>(row) - from.y;
            float       along   = 0.0f;

            if (strokeSquare > 0.0f) {
                along = (offsetX * strokeX + offsetY * strokeY) / strokeSquare;
            }

            along = juce::jlimit(0.0f, 1.0f, along);

            const float  perpendicularX = offsetX - along * strokeX;
            const float  perpendicularY = offsetY - along * strokeY;
            const float  distance       = std::sqrt(perpendicularX * perpendicularX + perpendicularY * perpendicularY);
            const size_t index          = static_cast<size_t>(row) * static_cast<size_t>(canvasWidth) + static_cast<size_t>(column);

            if (distance >= viewBrushRadius) {
                continue;
            }

            const float falloff  = 1.0f - distance / viewBrushRadius;
            const float coverage = falloff * falloff;

            if (rearm) {
                stroke.mask[index] *= (1.0f - dwellRearm);
            }

            if (coverage <= stroke.mask[index]) {
                continue;
            }

            const float delta = brushFlow * (coverage - stroke.mask[index]);

            float painted = density[index] + delta;

            stroke.mask[index] = coverage;

            if (stroke.state == BrushStroke::Erasing) {
                painted = density[index] - delta;
            }

            density[index] = juce::jlimit(0.0f, 1.0f, painted);
        }
    }
}

void ValueField::applyPaintToNodes(juce::Point<float> from, juce::Point<float> to)
{
    const int canvasWidth  = nodeCanvas.getWidth();
    const int canvasHeight = nodeCanvas.getHeight();

    if (canvasWidth <= 0 || canvasHeight <= 0 || nodeCanvas.nodeManager.all().empty()) {
        return;
    }

    const juce::Identifier valueId      = paintLayerValueId();
    const float            strokeX      = to.x - from.x;
    const float            strokeY      = to.y - from.y;
    const float            strokeSquare = strokeX * strokeX + strokeY * strokeY;

    if (paintDensity[activePaintLayer].size() != static_cast<size_t>(canvasWidth) * static_cast<size_t>(canvasHeight)) {
        return;
    }

    for (auto& [nodeId, node] : nodeCanvas.nodeManager.all()) {
        if (node == nullptr) {
            continue;
        }

        const auto  nodeCentre = node->getNodeCentre().toFloat().transformedBy(nodeCanvas.viewTransform);
        const float offsetX    = nodeCentre.x - from.x;
        const float offsetY    = nodeCentre.y - from.y;
        const float reach      = (brushRadius + node->getVisualRadius()) * viewZoom;
        float       along      = 0.0f;

        if (strokeSquare > 0.0f) {
            along = (offsetX * strokeX + offsetY * strokeY) / strokeSquare;
        }

        along = juce::jlimit(0.0f, 1.0f, along);

        const float perpendicularX = offsetX - along * strokeX;
        const float perpendicularY = offsetY - along * strokeY;

        if (perpendicularX * perpendicularX + perpendicularY * perpendicularY > reach * reach) {
            continue;
        }

        const Node& graphNode = static_cast<const Node&>(*node);

        const std::optional<float> sampled = densityUnderNode(graphNode);

        if (!sampled.has_value()) {
            continue;
        }

        const float scaledValue = *sampled * maximumMidiValue;

        const int roundedValue = static_cast<int>(std::round(scaledValue));
        const int paintedValue = juce::jlimit(0, maximumPaintValue, roundedValue);

        juce::ValueTree note = graphState.getMidiNotes(nodeId).getChild(0);

        if (!note.isValid()) {
            continue;
        }

        if (static_cast<int>(note.getProperty(valueId)) != paintedValue) {
            note.setProperty(valueId, paintedValue, &nodeCanvas.document.undoManager);
        }
    }
}

void ValueField::ensurePaintBuffers()
{
    const size_t        pixelCount = static_cast<size_t>(nodeCanvas.getWidth()) * static_cast<size_t>(nodeCanvas.getHeight());
    std::vector<float>& density    = paintDensity[activePaintLayer];

    if (density.size() != pixelCount) {
        density.assign(pixelCount, 0.0f);
    }

    if (stroke.mask.size() != pixelCount) {
        stroke.mask.assign(pixelCount, 0.0f);
    }
}

static void forEachCellInNode(juce::Rectangle<int> canvas, juce::Point<float> centre, float radius, auto&& visit)
{
    const int lastCanvasColumn = canvas.getWidth() - 1;
    const int lastCanvasRow    = canvas.getHeight() - 1;

    const int leftCell   = static_cast<int>(std::floor(centre.x - radius));
    const int rightCell  = static_cast<int>(std::ceil(centre.x + radius));
    const int topCell    = static_cast<int>(std::floor(centre.y - radius));
    const int bottomCell = static_cast<int>(std::ceil(centre.y + radius));

    const int firstColumn = juce::jmax(0, leftCell);
    const int lastColumn  = juce::jmin(lastCanvasColumn, rightCell);
    const int firstRow    = juce::jmax(0, topCell);
    const int lastRow     = juce::jmin(lastCanvasRow, bottomCell);

    const float radiusSquare = radius * radius;

    const size_t width = static_cast<size_t>(canvas.getWidth());

    for (int row = firstRow; row <= lastRow; ++row) {
        const float offsetY = static_cast<float>(row) - centre.y;

        const size_t rowStart = static_cast<size_t>(row) * width;

        for (int column = firstColumn; column <= lastColumn; ++column) {
            const float offsetX = static_cast<float>(column) - centre.x;

            if (offsetX * offsetX + offsetY * offsetY > radiusSquare) {
                continue;
            }

            const size_t index = rowStart + static_cast<size_t>(column);

            visit(index);
        }
    }
}

void ValueField::seedStrokeDensityFromNodes()
{
    const auto canvas = nodeCanvas.getLocalBounds();

    if (canvas.isEmpty()) {
        return;
    }

    const juce::Identifier valueId = paintLayerValueId();

    std::vector<float>& density = paintDensity[activePaintLayer];

    for (auto& [nodeId, node] : nodeCanvas.nodeManager.all()) {
        if (node == nullptr) {
            continue;
        }

        const juce::ValueTree note = graphState.getMidiNotes(nodeId).getChild(0);

        if (!note.isValid()) {
            continue;
        }

        const int noteValue = note.getProperty(valueId);

        const auto nodeCentre = node->getNodeCentre().toFloat().transformedBy(nodeCanvas.viewTransform);

        const float seedDensity = juce::jlimit(0.0f, 1.0f, noteValue / maximumMidiValue);
        const float nodeRadius  = node->getVisualRadius() * viewZoom;

        forEachCellInNode(canvas, nodeCentre, nodeRadius, [&density, seedDensity](size_t index) {
            density[index] = seedDensity;
        });
    }
}

void ValueField::timerCallback()
{
    if (stroke.state == BrushStroke::Idle) {
        stopTimer();
        return;
    }

    accumulateStroke(stroke.currentPoint, stroke.currentPoint, true);

    applyPaintToNodes(stroke.currentPoint, stroke.currentPoint);
}

juce::Identifier ValueField::paintLayerValueId() const
{
    switch (activePaintLayer) {
        case PaintLayer::Velocity: return ValueTreeIdentifiers::MidiVelocity;
        case PaintLayer::Pitch:    return ValueTreeIdentifiers::MidiPitch;
    }

    return ValueTreeIdentifiers::MidiPitch;
}

std::optional<float> ValueField::densityUnderNode(const Node& node) const
{
    const auto canvas     = nodeCanvas.getLocalBounds();
    const auto nodeCentre = node.getNodeCentre().toFloat().transformedBy(nodeCanvas.viewTransform);

    const float nodeRadius = node.getVisualRadius() * viewZoom;

    const std::vector<float>& density = paintDensity[activePaintLayer];

    const bool isErasing = stroke.state == BrushStroke::Erasing;

    float sampled = 0.0f;

    bool foundCoverage = false;

    if (isErasing) {
        sampled = 1.0f;
    }

    forEachCellInNode(canvas, nodeCentre, nodeRadius, [&](size_t index) {
        const float pixelDensity = density[index];

        if (isErasing) {
            sampled = juce::jmin(sampled, pixelDensity);
        }
        else {
            sampled = juce::jmax(sampled, pixelDensity);
        }

        foundCoverage = true;
    });

    if (!foundCoverage) {
        return std::nullopt;
    }

    return sampled;
}
