module;

#include <juce_graphics/juce_graphics.h>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;
import SequenceTree.Standard;

ValueFieldRenderer::ValueFieldRenderer(const ArsNovaUI::NodeManager& nodeManager, const GraphState& graph)
    : nodes     (nodeManager),
      graphState(graph)
{
    for (std::size_t step = 0; step < falloffTable.size(); ++step) {
        const float stepRatio = static_cast<float>(step) / static_cast<float>(falloffSteps);
        const float distance  = 1.0f - stepRatio;

        falloffTable[step] = std::pow(distance, falloffExponent);
    }
}

void ValueFieldRenderer::rebuild(const juce::Identifier& valueId, juce::Colour brushColour)
{
    juce::Rectangle<float> graphArea;

    for (auto& [nodeId, node] : nodes.all()) {
        if (node == nullptr) {
            continue;
        }

        const juce::Point<float> nodeCentre = node->getBounds().getCentre().toFloat();

        const auto glow = juce::Rectangle<float>(nodeCentre, nodeCentre).expanded(glowRadius);

        graphArea = graphArea.getUnion(glow);
    }

    if (graphArea.isEmpty()) {
        image = juce::Image();

        return;
    }

    prepareImage(graphArea);

    for (std::size_t step = 0; step < colourTable.size(); ++step) {
        const float colourRatio = static_cast<float>(step) / static_cast<float>(colourSteps);
        const float boosted     = colourRatio * colourBoost;
        const float overflow    = boosted - 1.0f;

        const float brightness = juce::jlimit(0.0f, 1.0f, boosted);
        const float whiteMix   = juce::jlimit(0.0f, maximumWhiteMix, overflow);

        colourTable[step] = brushColour.withMultipliedBrightness(brightness).interpolatedWith(juce::Colours::white, whiteMix);
    }

    drawRegion(image.getBounds(), valueId);
}

juce::Rectangle<float> ValueFieldRenderer::redrawAround(juce::Point<float> nodeCentre, const juce::Identifier& valueId)
{
    const auto graphArea = juce::Rectangle<float>(nodeCentre, nodeCentre).expanded(glowRadius);

    const auto pixelBounds = graphArea.transformedBy(graphToImage).getSmallestIntegerContainer();
    const auto area        = pixelBounds.expanded(1).getIntersection(image.getBounds());

    if (area.isEmpty()) {
        return {};
    }

    drawRegion(area, valueId);

    return graphArea;
}

void ValueFieldRenderer::prepareImage(juce::Rectangle<float> graphArea)
{
    const float longestSide  = juce::jmax(graphArea.getWidth(), graphArea.getHeight());
    const float sideCellSize = longestSide / static_cast<float>(maximumFieldSide);

    fieldCellSize = juce::jmax(fieldUnitsPerPixel, sideCellSize);

    const int widthCells  = static_cast<int>(std::ceil(graphArea.getWidth()  / fieldCellSize));
    const int heightCells = static_cast<int>(std::ceil(graphArea.getHeight() / fieldCellSize));

    const int fieldWidth  = juce::jmax(1, widthCells);
    const int fieldHeight = juce::jmax(1, heightCells);

    const std::size_t cellCount = static_cast<std::size_t>(fieldWidth) * static_cast<std::size_t>(fieldHeight);

    imageToGraph = juce::AffineTransform::scale(fieldCellSize).translated(graphArea.getPosition());
    graphToImage = imageToGraph.inverted();

    if (image.getWidth() != fieldWidth || image.getHeight() != fieldHeight) {
        image = juce::Image(juce::Image::ARGB, fieldWidth, fieldHeight, false);
    }

    fieldWeightedSum .resize(cellCount);
    fieldTotalWeight .resize(cellCount);
    fieldCoverageProd.resize(cellCount);
}

void ValueFieldRenderer::drawRegion(juce::Rectangle<int> area, const juce::Identifier& valueId)
{
    clearWeights(area);

    blendNodes(area, valueId);

    juce::Image::BitmapData pixels(image, area.getX(), area.getY(), area.getWidth(), area.getHeight(), juce::Image::BitmapData::writeOnly);

    const std::size_t fieldWidth = static_cast<std::size_t>(image.getWidth());

    for (int row = area.getY(); row < area.getBottom(); ++row) {
        const std::size_t rowStart = static_cast<std::size_t>(row) * fieldWidth;

        const int bitmapRow = row - area.getY();

        const float* weightedSum  = fieldWeightedSum.data()  + rowStart;
        const float* totalWeight  = fieldTotalWeight.data()  + rowStart;
        const float* coverageProd = fieldCoverageProd.data() + rowStart;

        juce::uint8* line = pixels.getLinePointer(bitmapRow);

        for (int column = area.getX(); column < area.getRight(); ++column) {
            juce::Colour pixelColour = juce::Colours::transparentBlack;

            const int bitmapColumn = column - area.getX();

            juce::uint8* const pixelBytes = line + bitmapColumn * pixels.pixelStride;

            auto* const pixel = reinterpret_cast<juce::PixelARGB*>(pixelBytes);

            if (totalWeight[column] > 0.0f) {
                const float fieldFactor = juce::jlimit(0.0f, 1.0f, weightedSum[column] / totalWeight[column]);
                const float coverage    = juce::jlimit(0.0f, 1.0f, 1.0f - coverageProd[column]);

                const float colourPosition = fieldFactor * static_cast<float>(colourSteps);

                const std::size_t colourStep = static_cast<std::size_t>(std::round(colourPosition));

                pixelColour = colourTable[colourStep].withMultipliedAlpha(coverage);
            }

            pixel->set(pixelColour.getPixelARGB());
        }
    }
}

void ValueFieldRenderer::clearWeights(juce::Rectangle<int> area)
{
    const std::size_t fieldWidth = static_cast<std::size_t>(image.getWidth());
    const std::size_t areaWidth  = static_cast<std::size_t>(area.getWidth());

    for (int row = area.getY(); row < area.getBottom(); ++row) {
        const std::size_t areaStart = static_cast<std::size_t>(row) * fieldWidth + static_cast<std::size_t>(area.getX());

        float* const weightedSumStart  = fieldWeightedSum.data()  + areaStart;
        float* const totalWeightStart  = fieldTotalWeight.data()  + areaStart;
        float* const coverageProdStart = fieldCoverageProd.data() + areaStart;

        std::fill_n(weightedSumStart,  areaWidth, 0.0f);
        std::fill_n(totalWeightStart,  areaWidth, 0.0f);
        std::fill_n(coverageProdStart, areaWidth, 1.0f);
    }
}

void ValueFieldRenderer::blendNodes(juce::Rectangle<int> area, const juce::Identifier& valueId)
{
    const float fieldRadius      = glowRadius / fieldCellSize;
    const float maximumMidiValue = static_cast<float>(maximumPaintValue);

    const juce::Point<float> cellCentre(0.5f, 0.5f);

    for (const auto& [nodeId, node] : nodes.all()) {
        if (node == nullptr) {
            continue;
        }

        const auto nodeCentre = node->getBounds().getCentre().toFloat().transformedBy(graphToImage) - cellCentre;

        const int leftCell   = static_cast<int>(std::floor(nodeCentre.x - fieldRadius));
        const int rightCell  = static_cast<int>(std::ceil(nodeCentre.x + fieldRadius));
        const int topCell    = static_cast<int>(std::floor(nodeCentre.y - fieldRadius));
        const int bottomCell = static_cast<int>(std::ceil(nodeCentre.y + fieldRadius));

        const int width  = rightCell - leftCell + 1;
        const int height = bottomCell - topCell + 1;

        const juce::Rectangle<int> glow(leftCell, topCell, width, height);
        const juce::Rectangle<int> cells = area.getIntersection(glow);

        if (cells.isEmpty()) {
            continue;
        }

        const juce::ValueTree note = graphState.getMidiNotes(nodeId).getChild(0);

        if (!note.isValid()) {
            continue;
        }

        const int noteValue = note.getProperty(valueId);

        const float valueFactor = juce::jlimit(0.0f, 1.0f, noteValue / maximumMidiValue);

        blendGlow(cells, nodeCentre, valueFactor);
    }
}

void ValueFieldRenderer::blendGlow(juce::Rectangle<int> cells, juce::Point<float> nodeCentre, float valueFactor)
{
    const float falloffStepCount = static_cast<float>(falloffSteps);
    const float fieldRadius      = glowRadius / fieldCellSize;
    const float falloffScale     = falloffStepCount / fieldRadius;

    const std::size_t fieldWidth = static_cast<std::size_t>(image.getWidth());

    for (int row = cells.getY(); row < cells.getBottom(); ++row) {
        const float offsetY = static_cast<float>(row) - nodeCentre.y;

        const std::size_t rowStart = static_cast<std::size_t>(row) * fieldWidth;

        float* weightedSum  = fieldWeightedSum.data()  + rowStart;
        float* totalWeight  = fieldTotalWeight.data()  + rowStart;
        float* coverageProd = fieldCoverageProd.data() + rowStart;

        for (int column = cells.getX(); column < cells.getRight(); ++column) {
            const float offsetX         = static_cast<float>(column) - nodeCentre.x;
            const float distanceSquare  = offsetX * offsetX + offsetY * offsetY;
            const float falloffPosition = juce::jmin(falloffStepCount, std::sqrt(distanceSquare) * falloffScale);
            const float weight          = falloffTable[static_cast<std::size_t>(falloffPosition)];

            weightedSum[column]  += weight * valueFactor;
            totalWeight[column]  += weight;
            coverageProd[column] *= (1.0f - weight);
        }
    }
}
