#include "RootNode.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include "TraversalFlagFormat.h"

#include <algorithm>
#include <cmath>
#include <limits>

RootNode::RootNode(juce::UndoManager& undoManager, GraphState& graphState)
    : Node         (undoManager),
      rootRectangle(undoManager),
      graphState   (graphState)
{
    interiorLeftInset = loopLimitRectangleWidth;

    isRoot            = true;
    takesArrows       = true;

    setPaintingIsUnclipped(true);

    setTooltip("Root node");
    subLoopLimitEditor.setTooltip("Loop Limit");

    rootRectangle.traversalEditor.onValueChange = [this]() { equipTraversals(); };

    addAndMakeVisible(rootRectangle);
}

RootNode::~RootNode()
{
    equippedTraversals.removeListener(this);
}

void RootNode::paint(juce::Graphics& graphics)
{
    const float rectangleWidth = static_cast<float>(loopLimitRectangleWidth);

    const auto circleBounds = getLocalBounds().toFloat().withTrimmedLeft(rectangleWidth);

    const ArsNovaUI::NodeVisual visual = getNodeVisual(circleBounds);

    ArsNovaUI::CustomLookAndFeel::get(*this).drawCircleNode(graphics, visual);
}

void RootNode::resized()
{
    const int rectangleHeight = getHeight() / 2;
    const int rectangleY      = (getHeight() - rectangleHeight) / 2;
    const int rectangleWidth  = loopLimitRectangleWidth + rectangleOverlap;

    rootRectangle.setBounds(0, rectangleY, rectangleWidth, rectangleHeight);

    Node::resized();
}

void RootNode::bindToTree()
{
    Node::bindToTree();

    equippedTraversals.removeListener(this);

    if (! nodeValueTree.isValid()) {
        return;
    }

    equippedTraversals = nodeValueTree.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

    equippedTraversals.addListener(this);

    handleAsyncUpdate();
}

juce::Point<int> RootNode::getNodeCentre() const
{
    return { getBounds().getX() + loopLimitRectangleWidth + getHeight() / 2, getBounds().getCentreY() };
}

juce::Rectangle<int> RootNode::getBoundsAt(juce::Point<int> position) const
{
    const int radius = ArsNovaUI::Theme::nodeRadius;

    return { position.x - radius - loopLimitRectangleWidth, position.y - radius, radius * 2 + loopLimitRectangleWidth, radius * 2 };
}

float RootNode::getBodyExtent(juce::Point<float> approachDirection) const
{
    static constexpr float rayAxisEpsilon = 1.0e-4f;

    const float rectangleWidth = static_cast<float>(loopLimitRectangleWidth);

    const juce::Rectangle<float> circleArea = getLocalBounds().toFloat().withTrimmedLeft(rectangleWidth);
    const juce::Rectangle<float> circle     = ArsNovaUI::CustomLookAndFeel::getNodeCircleBounds(circleArea);

    const juce::Point<float> centre   = (getNodeCentre() - getPosition()).toFloat();
    const juce::Point<float> toCircle = circle.getCentre() - centre;

    const float radius    = std::max(0.0f, circle.getWidth() * 0.5f);
    const float along     = approachDirection.getDotProduct(toCircle);
    const float clearance = along * along - toCircle.getDistanceSquaredFromOrigin() + radius * radius;

    const juce::Rectangle<float> rectangle = rootRectangle.getBounds().toFloat();

    const juce::Point<float> ray = -approachDirection;

    float circleExtent = radius;
    float entry        = 0.0f;
    float exit         = std::numeric_limits<float>::max();

    if (clearance > 0.0f) {
        circleExtent = std::max(0.0f, std::sqrt(clearance) - along);
    }

    if (std::abs(ray.x) < rayAxisEpsilon) {
        if (centre.x < rectangle.getX() || centre.x > rectangle.getRight()) {
            return circleExtent;
        }
    }
    else {
        const float toLeft  = (rectangle.getX()     - centre.x) / ray.x;
        const float toRight = (rectangle.getRight() - centre.x) / ray.x;

        const float nearerSide  = std::min(toLeft, toRight);
        const float fartherSide = std::max(toLeft, toRight);

        entry = std::max(entry, nearerSide);
        exit  = std::min(exit,  fartherSide);
    }

    if (std::abs(ray.y) < rayAxisEpsilon) {
        if (centre.y < rectangle.getY() || centre.y > rectangle.getBottom()) {
            return circleExtent;
        }
    }
    else {
        const float toTop    = (rectangle.getY()      - centre.y) / ray.y;
        const float toBottom = (rectangle.getBottom() - centre.y) / ray.y;

        const float nearerSide  = std::min(toTop, toBottom);
        const float fartherSide = std::max(toTop, toBottom);

        entry = std::max(entry, nearerSide);
        exit  = std::min(exit,  fartherSide);
    }

    if (exit < entry) {
        return circleExtent;
    }

    return std::max(circleExtent, exit);
}

void RootNode::equipTraversals()
{
    const std::vector<TraversalInfo::Key> keys = TraversalFlagFormat::parseKeys(rootRectangle.traversalEditor.boundValue.getValue().toString());

    if (! nodeValueTree.isValid()) {
        return;
    }

    undoManager.beginNewTransaction();

    graphState.traversals.equipRoot(nodeValueTree, keys, &undoManager);
}

void RootNode::handleAsyncUpdate()
{
    juce::StringArray equippedReferences;

    for (int referenceIndex = 0; referenceIndex < equippedTraversals.getNumChildren(); ++referenceIndex) {
        const TraversalReferenceProperties reference(equippedTraversals.getChild(referenceIndex));

        const TraversalInfo::Key key { reference.traversalId, reference.traversalInstance };

        equippedReferences.add(TraversalFlagFormat::describe(key));
    }

    rootRectangle.traversalEditor.commitText(equippedReferences.joinIntoString(" "));
}

void RootNode::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree&)
{
    if (parent == equippedTraversals) {
        triggerAsyncUpdate();
    }
}

void RootNode::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree&, int)
{
    if (parent == equippedTraversals) {
        triggerAsyncUpdate();
    }
}
