module SequenceTree.Processor;

void ArrowBindingOps::syncPitchBindings(int nodeId, JuceKit::Edit edit)
{
    const juce::ValueTree node = graphState.nodeIndex.find(nodeId);

    const juce::Point<int> position = JuceKit::CanvasTree::positionOf(node);

    if (! node.isValid()) {
        return;
    }

    for (const int parentId : graphState.nodeIndex.parentsOf(nodeId)) {
        const juce::ValueTree parent      = graphState.nodeIndex.find(parentId);
        const juce::ValueTree parentArrow = JuceKit::CanvasTree::arrowTo(parent, nodeId);

        const juce::Point<int> offset = position - JuceKit::CanvasTree::positionOf(parent);

        if (parent.isValid()) {
            applyArrowPitchOffset(parentArrow, nodeId, offset, edit);
        }
    }

    for (const juce::ValueTree& arrow : JuceKit::CanvasTree::arrowsOf(node)) {
        const int childId = JuceKit::CanvasTree::idOf(arrow);

        const juce::ValueTree child = graphState.nodeIndex.find(childId);

        const juce::Point<int> offset = JuceKit::CanvasTree::positionOf(child) - position;

        if (child.isValid()) {
            applyArrowPitchOffset(arrow, childId, offset, edit);
        }
    }
}

void ArrowBindingOps::clearArrowDurations(int nodeId, const std::unordered_set<int>& movedIds, JuceKit::Edit edit)
{
    for (const int parentId : graphState.nodeIndex.parentsOf(nodeId)) {
        if (! movedIds.contains(parentId)) {
            clearDurationOverride(graphState.getConnection(parentId, nodeId), edit);
        }
    }

    for (const juce::ValueTree& arrow : JuceKit::CanvasTree::arrowsOf(graphState.nodeIndex.find(nodeId))) {
        if (! movedIds.contains(JuceKit::CanvasTree::idOf(arrow))) {
            clearDurationOverride(arrow, edit);
        }
    }
}

void ArrowBindingOps::clearDurationOverride(juce::ValueTree arrowTree, JuceKit::Edit edit)
{
    ArrowProperties properties(arrowTree);

    if (properties.durationOverride != ArrowInfo::noDurationOverride) {
        properties.durationOverride.setValue(ArrowInfo::noDurationOverride, edit);
    }
}

void ArrowBindingOps::setArrowInfo(juce::ValueTree arrowTree, const ArrowInfo::Settings& arrowInfo, JuceKit::Edit edit)
{
    const int storedType     = std::to_underlying(arrowInfo.type);
    const int storedXBinding = std::to_underlying(arrowInfo.xBinding);
    const int storedYBinding = std::to_underlying(arrowInfo.yBinding);

    const int storedDurationOverride = arrowInfo.durationOverride.value_or(ArrowInfo::noDurationOverride);

    ArrowProperties properties(arrowTree);

    if (! arrowTree.isValid()) {
        return;
    }

    properties.type                 .setValue(storedType,                      edit);
    properties.xBinding             .setValue(storedXBinding,                  edit);
    properties.yBinding             .setValue(storedYBinding,                  edit);
    properties.xMillisecondsPerSpace.setValue(arrowInfo.xMillisecondsPerSpace, edit);
    properties.yMillisecondsPerSpace.setValue(arrowInfo.yMillisecondsPerSpace, edit);
    properties.xSemitonesPerSpace   .setValue(arrowInfo.xSemitonesPerSpace,    edit);
    properties.ySemitonesPerSpace   .setValue(arrowInfo.ySemitonesPerSpace,    edit);
    properties.isSynced             .setValue(arrowInfo.isSynced,              edit);
    properties.durationOverride     .setValue(storedDurationOverride,          edit);
    properties.durationRatio        .setValue(arrowInfo.durationRatio,         edit);
}

ArrowInfo::Settings ArrowBindingOps::getArrowInfo(const juce::ValueTree& arrowTree)
{
    ArrowInfo::Settings arrowInfo;

    const ArrowProperties properties(arrowTree);

    constexpr double maximumDurationRatio = std::numeric_limits<double>::max();

    if (properties.type != ArrowInfo::retiredType) {
        DocumentSchema::loadChoice(properties.type, ArrowInfo::Type::StepIntoTree, arrowInfo.type);
    }

    DocumentSchema::loadChoice(properties.xBinding, ArrowInfo::Binding::DurationBind, arrowInfo.xBinding);
    DocumentSchema::loadChoice(properties.yBinding, ArrowInfo::Binding::DurationBind, arrowInfo.yBinding);

    DocumentSchema::loadNumber(properties.xMillisecondsPerSpace, ArrowInfo::minimumMillisecondsPerSpace, ArrowInfo::maximumMillisecondsPerSpace, arrowInfo.xMillisecondsPerSpace);
    DocumentSchema::loadNumber(properties.yMillisecondsPerSpace, ArrowInfo::minimumMillisecondsPerSpace, ArrowInfo::maximumMillisecondsPerSpace, arrowInfo.yMillisecondsPerSpace);
    DocumentSchema::loadNumber(properties.xSemitonesPerSpace,    ArrowInfo::minimumSemitonesPerSpace,    ArrowInfo::maximumSemitonesPerSpace,    arrowInfo.xSemitonesPerSpace);
    DocumentSchema::loadNumber(properties.ySemitonesPerSpace,    ArrowInfo::minimumSemitonesPerSpace,    ArrowInfo::maximumSemitonesPerSpace,    arrowInfo.ySemitonesPerSpace);
    DocumentSchema::loadNumber(properties.durationRatio,         ArrowInfo::minimumDurationRatio,        maximumDurationRatio,                   arrowInfo.durationRatio);

    arrowInfo.isSynced = properties.isSynced;

    if (properties.durationOverride != ArrowInfo::noDurationOverride) {
        arrowInfo.durationOverride = properties.durationOverride;
    }

    return arrowInfo;
}

void ArrowBindingOps::applyArrowPitchOffset(juce::ValueTree arrowTree, int targetNodeId, juce::Point<int> length, JuceKit::Edit edit)
{
    const ArrowInfo::Settings arrowInfo = getArrowInfo(arrowTree);

    if (! ArrowInfo::Settings::bindsTo(arrowInfo, ArrowInfo::Binding::PitchBind)) {
        return;
    }

    const int offset = ArrowInfo::Settings::pitchOffsetFromDelta(arrowInfo, length.x, length.y);

    ArrowProperties properties(arrowTree);

    if (properties.pitchOffset.isUsingDefault()) {
        properties.pitchOffset.setValue(offset, edit);

        return;
    }

    const int appliedPitchOffset = properties.pitchOffset;

    if (offset == appliedPitchOffset) {
        return;
    }

    juce::ValueTree note = graphState.getMidiNotes(targetNodeId)
                                     .getChildWithName(ValueTreeIdentifiers::MidiNoteData);

    if (! note.isValid()) {
        return;
    }

    NoteProperties noteProperties(note);

    int currentPitch = noteProperties.midiPitch;

    if (noteProperties.midiPitch.isUsingDefault()) {
        currentPitch = NodeInfo::defaultMidiPitch;
    }

    const int wantedPitch = currentPitch + offset - appliedPitchOffset;
    const int newPitch    = std::clamp(wantedPitch, NodeInfo::minimumMidiPitch, NodeInfo::maximumMidiPitch);
    const int keptOffset  = offset - (wantedPitch - newPitch);

    properties.pitchOffset  .setValue(keptOffset, edit);
    noteProperties.midiPitch.setValue(newPitch,   edit);
}
