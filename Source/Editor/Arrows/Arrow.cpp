#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include "Arrow.h"

#include "Editor/Nodes/Node.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

Arrow::Arrow(ArsNovaUI::CanvasNode* startNode, ArsNovaUI::CanvasNode* endNode, juce::UndoManager& undoManager)
    : ArsNovaUI::CanvasArrow(startNode, endNode, undoManager)
{
    watchDurationEdit();
}

Arrow::Arrow(ArsNovaUI::CanvasNode* startNode, juce::Point<int> tipOffset, juce::UndoManager& undoManager)
    : ArsNovaUI::CanvasArrow(startNode, tipOffset, undoManager)
{
    valueEditor = std::make_unique<ArsNovaUI::ValueEditor>(undoManager);

    valueEditor->setInterceptsMouseClicks(true, false);
    valueEditor->setTooltip("Count Limit");
    valueEditor->setFormat(std::make_unique<ArsNovaUI::NumberFormat>(NodeInfo::minimumCountLimit, NodeInfo::maximumCountLimit));

    addAndMakeVisible(*valueEditor);

    labelEditor->toFront(false);

    watchDurationEdit();
}

void Arrow::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const juce::Point<float> origin = getPosition().toFloat();

    lookAndFeel.drawArrow(graphics, getArrowVisual());

    if (! isNoteArrow()) {
        return;
    }

    const double durationRatio = ArrowBindingOps::getArrowInfo(arrowTree).durationRatio;

    if (durationRatio == ArrowInfo::defaultDurationRatio) {
        return;
    }

    const juce::Path durationMark = buildDurationPath(durationRatio, origin);

    const juce::Colour markColour = lookAndFeel.accentColour.withAlpha(durationMarkAlpha);

    graphics.setColour(markColour);
    graphics.strokePath(durationMark, juce::PathStrokeType(ArsNovaUI::Theme::arrowShaftThickness));
}

void Arrow::resized()
{
    ArsNovaUI::CanvasArrow::resized();

    if (valueEditor == nullptr) {
        return;
    }

    const juce::Point<int> localTip = getTip() - getPosition();

    valueEditor->setBounds(juce::Rectangle<int>(valueEditorWidth, valueEditorHeight).withCentre(localTip));
}

void Arrow::beginLabelEdit()
{
    if (startNode == nullptr || ! arrowTree.isValid() || ! hasLabel()) {
        return;
    }

    const NodeInfo::Kind startKind = static_cast<const Node*>(startNode)->nodeType;

    const bool percentDuration = NodeInfo::kindTraits[static_cast<int>(startKind)].isModulator;

    auto durationFormat = std::make_unique<ArsNovaUI::NumberFormat>(0.0, NodeInfo::maximumDurationMs);

    if (percentDuration) {
        const double maximumPercentDuration = maximumDurationPercent * millisecondsPerDurationPercent;

        durationFormat = std::make_unique<ArsNovaUI::NumberFormat>(0.0, maximumPercentDuration);
        durationFormat->displayDivisor = millisecondsPerDurationPercent;
        durationFormat->suffix         = "%";
    }

    labelEditor->setFormat(std::move(durationFormat));

    ArrowProperties arrow(arrowTree);

    const int durationOverride = arrow.durationOverride;

    if (durationOverride == ArrowInfo::noDurationOverride) {
        const int drawnDuration = juce::roundToInt(getDuration());

        arrow.durationOverride.setValue(drawnDuration, nullptr);

        seededDuration = drawnDuration;
    }

    labelEditor->bindEditor(arrowTree, ValueTreeIdentifiers::ArrowDuration);

    editingDuration = true;

    labelEditor->setVisible(true);
    labelEditor->beginEditing();

    repaint();
}

void Arrow::watchDurationEdit()
{
    const std::function<void()> finishEdit = labelEditor->onEditFinished;

    labelEditor->onEditFinished = [this, finishEdit] {
        const int seed = seededDuration;

        seededDuration = ArrowInfo::noDurationOverride;

        if (seed != ArrowInfo::noDurationOverride && arrowTree.isValid()) {
            ArrowProperties arrow(arrowTree);

            const int durationOverride = arrow.durationOverride;

            if (durationOverride == seed) {
                arrow.durationOverride.setValue(ArrowInfo::noDurationOverride, nullptr);
            }
        }

        finishEdit();
    };
}

void Arrow::startProgress(int trailId, int durationMs, int elapsedMs, juce::Colour colour, bool oneShot, BridgeCommands::TrailSource source)
{
    Trail& trail = trails[trailId];

    const int shownDurationMs = juce::jmax(1, durationMs);

    const double elapsedShare = elapsedMs / static_cast<double>(shownDurationMs);

    double originMs = juce::Time::getMillisecondCounterHiRes();

    if (trailsPaused && source == BridgeCommands::TrailSource::Live) {
        originMs = pausedAtMs;
    }

    trail.durationMs = shownDurationMs;
    trail.startMs    = originMs - elapsedMs;
    trail.progress   = static_cast<float>(juce::jlimit(0.0, 1.0, elapsedShare));
    trail.colour     = colour;
    trail.active     = durationMs > 0;
    trail.oneShot    = oneShot;
    trail.source     = source;

    animationFrames.start(frameClock, [this](double frameSec) { advanceAnimation(frameSec); });

    repaint();
}

void Arrow::resetProgress(int trailId)
{
    if (trails.erase(trailId) > 0) {
        repaint();
    }
}

void Arrow::resetProgress()
{
    if (trails.empty()) {
        return;
    }

    trails.clear();

    repaint();
}

void Arrow::resumeProgress()
{
    if (trailsPaused) {
        const double pausedForMs = juce::Time::getMillisecondCounterHiRes() - pausedAtMs;

        for (auto& [trailId, trail] : trails) {
            if (trail.source == BridgeCommands::TrailSource::Live) {
                trail.startMs += pausedForMs;
            }
        }

        trailsPaused = false;
    }

    if (! trails.empty()) {
        animationFrames.start(frameClock, [this](double frameSec) { advanceAnimation(frameSec); });
    }
}

void Arrow::hideLiveTrails(bool hidden)
{
    if (liveTrailsHidden == hidden) {
        return;
    }

    liveTrailsHidden = hidden;

    repaint();
}

bool Arrow::advanceExtraAnimation()
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();

    bool anyActive = false;

    for (auto entry = trails.begin(); entry != trails.end(); ) {
        Trail& trail = entry->second;

        if (! trail.active || (trailsPaused && trail.source == BridgeCommands::TrailSource::Live)) {
            ++entry;

            continue;
        }

        const double normalised = (nowMs - trail.startMs) / static_cast<double>(trail.durationMs);

        if (normalised >= 1.0) {
            if (trail.oneShot) {
                entry = trails.erase(entry);

                continue;
            }

            trail.progress = 1.0f;
            trail.active   = false;
        }
        else {
            trail.progress = static_cast<float>(juce::jlimit(0.0, 1.0, normalised));
            anyActive      = true;
        }

        ++entry;
    }

    return anyActive;
}

bool Arrow::hasLabel() const
{
    const ArrowInfo::Settings arrowInfo = ArrowBindingOps::getArrowInfo(arrowTree);

    if (ArrowInfo::Settings::bindsTo(arrowInfo, ArrowInfo::Binding::DurationBind)) {
        return true;
    }

    return ! ArrowInfo::Settings::bindsTo(arrowInfo, ArrowInfo::Binding::PitchBind);
}

bool Arrow::isTraversalArrow() const
{
    if (isDangling() || ! arrowTree.isValid()) {
        return false;
    }

    return ArrowBindingOps::getArrowInfo(arrowTree).type == ArrowInfo::Type::Traversal;
}

bool Arrow::isSyncArrow() const
{
    return ArrowBindingOps::getArrowInfo(arrowTree).isSynced;
}

bool Arrow::isNoteArrow() const
{
    const Node* const start = static_cast<const Node*>(startNode);
    const Node* const end   = static_cast<const Node*>(endNode);

    const bool startPlaysNotes = start != nullptr && NodeInfo::kindTraits[static_cast<int>(start->nodeType)].playsNotes;
    const bool endsAtFlag      = end != nullptr && end->nodeType == NodeInfo::Kind::TraversalFlag;
    const bool timesNote       = arrowTree.isValid() && ArrowBindingOps::getArrowInfo(arrowTree).type == ArrowInfo::Type::Node;

    return startPlaysNotes && timesNote && ! endsAtFlag && ! isGhost;
}

double Arrow::getDuration() const
{
    if (startNode == nullptr) {
        return 0;
    }

    const juce::Point<int> delta = getTip() - startNode->getNodeCentre();

    return ArrowInfo::Settings::durationFromDelta(ArrowBindingOps::getArrowInfo(arrowTree), delta.x, delta.y);
}

juce::String Arrow::getLabelText() const
{
    if (startNode == nullptr) {
        return "0";
    }

    if (! hasLabel()) {
        const Node* pitchedNode = static_cast<const Node*>(endNode);

        if (isDangling() || startNode->arrowPointsToParent) {
            pitchedNode = static_cast<const Node*>(startNode);
        }

        if (pitchedNode != nullptr) {
            const NoteProperties note(pitchedNode->midiNoteData);

            int pitch = note.midiPitch;

            if (note.midiPitch.isUsingDefault()) {
                pitch = NodeInfo::defaultMidiPitch;
            }

            return juce::String(pitch);
        }
    }

    const double duration = getDuration();

    const NodeInfo::Kind startKind = static_cast<const Node*>(startNode)->nodeType;

    if (NodeInfo::kindTraits[static_cast<int>(startKind)].isModulator) {
        const double durationPercent = duration / millisecondsPerDurationPercent;

        return juce::String(durationPercent) + "%";
    }

    return juce::String(duration);
}

juce::Path Arrow::buildDurationPath(double durationRatio, juce::Point<float> origin) const
{
    const ArsNovaUI::ArrowGeometry geometry = getGeometry(1.0f);

    const juce::Path fullShaft = buildShaftPath(geometry, 0.0f, origin);

    const juce::Point<float> start = geometry.start - origin;
    const juce::Point<float> tip   = geometry.tip   - origin;

    const float ratio          = static_cast<float>(durationRatio);
    const float shaftLength    = fullShaft.getLength();
    const float durationLength = shaftLength * ratio;
    const float overshoot      = (ratio - 1.0f) * tip.getDistanceFrom(start);
    const float alongShaft     = juce::jmin(durationLength, shaftLength);

    const juce::Point<float> durationEnd = tip + geometry.direction * overshoot;

    float hiddenLength = 0.0f;

    juce::Path durationPath;

    if (! geometry.valid) {
        return durationPath;
    }

    if (! isDangling()) {
        hiddenLength = juce::jmin(startNode->getBodyExtent(geometry.direction), alongShaft);
    }

    durationPath.startNewSubPath(fullShaft.getPointAlongPath(hiddenLength));

    for (float along = hiddenLength + durationPathStep; along < alongShaft; along += durationPathStep) {
        durationPath.lineTo(fullShaft.getPointAlongPath(along));
    }

    durationPath.lineTo(fullShaft.getPointAlongPath(alongShaft));

    if (ratio > 1.0f) {
        durationPath.lineTo(durationEnd);
    }

    return durationPath;
}

ArsNovaUI::ArrowVisual Arrow::getArrowVisual() const
{
    ArsNovaUI::ArrowVisual visual;

    visual.geometry = getGeometry(animation.snapProgress);

    if (! visual.geometry.valid) {
        return visual;
    }

    visual.origin       = { static_cast<float>(getX()), static_cast<float>(getY()) };
    visual.labelText    = getLabelText();
    visual.shaftStyle   = shaftStyle();
    visual.headLength   = arrowHeadLength;
    visual.rulerOpacity = animation.rulerFade;
    visual.rulerSpacing = ArrowInfo::pixelsPerGridSpace;
    visual.emphasised   = hovered || selected;
    visual.ghost        = isGhost;
    visual.showsLabel   = visual.labelText.isNotEmpty() && ! editingDuration && animation.snapProgress > labelVisibleThreshold;

    if (visual.emphasised) {
        visual.headLength = arrowHeadLengthHover;
    }

    if (visual.shaftStyle == ArsNovaUI::ArrowVisual::ShaftStyle::Ruler) {
        visual.rulerOpacity = 1.0f;
    }

    if (isTraversalArrow()) {
        visual.head = ArsNovaUI::ArrowVisual::HeadStyle::Outlined;
    }

    visual.shaft = buildShaftPath(visual.geometry, visual.headLength, visual.origin);

    if (visual.showsLabel) {
        visual.label = getLabel(visual.geometry, visual.headLength);
    }

    addVisibleTrails(visual);

    return visual;
}

ArsNovaUI::ArrowVisual::ShaftStyle Arrow::shaftStyle() const
{
    if (dragging) {
        const juce::Point<int> span = getTip() - startNode->getNodeCentre();

        if (span != dragStartSpan) {
            return ArsNovaUI::ArrowVisual::ShaftStyle::Ruler;
        }
    }

    if (isGhost) {
        return ArsNovaUI::ArrowVisual::ShaftStyle::Dashed;
    }

    if (startNode == nullptr) {
        return ArsNovaUI::ArrowVisual::ShaftStyle::Solid;
    }

    if (static_cast<const Node*>(startNode)->nodeType == NodeInfo::Kind::TraversalFlag) {
        return ArsNovaUI::ArrowVisual::ShaftStyle::Dashed;
    }

    if (endNode == nullptr || static_cast<const Node*>(endNode)->nodeType != NodeInfo::Kind::Root || startNode->arrowPointsToParent) {
        return ArsNovaUI::ArrowVisual::ShaftStyle::Solid;
    }

    const ArrowInfo::Type arrowType = ArrowBindingOps::getArrowInfo(arrowTree).type;

    if (arrowType == ArrowInfo::Type::Traversal || arrowType == ArrowInfo::Type::StepIntoTree) {
        return ArsNovaUI::ArrowVisual::ShaftStyle::Solid;
    }

    return ArsNovaUI::ArrowVisual::ShaftStyle::Dashed;
}

void Arrow::addVisibleTrails(ArsNovaUI::ArrowVisual& visual) const
{
    for (const auto& entry : trails) {
        const Trail& trail = entry.second;

        if (liveTrailsHidden && trail.source == BridgeCommands::TrailSource::Live) {
            continue;
        }

        ArsNovaUI::ArrowTrail drawnTrail { trail.colour, trail.progress };

        if (trail.source == BridgeCommands::TrailSource::Preview) {
            drawnTrail.stroke = ArsNovaUI::ArrowTrail::Stroke::Dashed;
        }

        visual.trails.push_back(drawnTrail);
    }
}
