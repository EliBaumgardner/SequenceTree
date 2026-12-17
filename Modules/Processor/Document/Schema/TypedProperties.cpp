module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;
import SequenceTree.Standard;

const NodePropertyTable::Row NodePropertyTable::rows[rowCount] = {
    { .identifier = ValueTreeIdentifiers::CountLimit,        .initialValue = NodePropertyTable::defaultNodeCountLimit,    .isSetOnCreation = true, .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::TriggerLimit,      .initialValue = NodePropertyTable::defaultTriggerLimit,      .isSetOnCreation = true },
    { .identifier = ValueTreeIdentifiers::LoopLimit },
    { .identifier = ValueTreeIdentifiers::SwitchCountLimit,  .initialValue = NodePropertyTable::defaultSwitchCountLimit,  .isSetOnCreation = true, .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::SubLoopCountLimit, .initialValue = NodePropertyTable::defaultSubLoopCountLimit, .isSetOnCreation = true, .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::RepeatValue,       .initialValue = NodePropertyTable::defaultRepeatValue,       .isSetOnCreation = true, .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::Probability,       .initialValue = NodePropertyTable::defaultProbability,       .isSetOnCreation = true, .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::ModAmount },
    { .identifier = ValueTreeIdentifiers::TraversalFlagValue },
    { .identifier = ValueTreeIdentifiers::EncapsulatorId },
    { .identifier = ValueTreeIdentifiers::OrnamentUid },
    { .identifier = ValueTreeIdentifiers::MidiChannel }
};

NodeProperties::NodeProperties(juce::ValueTree node)
{
    rootNodeId        .referTo(node, ValueTreeIdentifiers::RootNodeId,        nullptr);
    encapsulatorId    .referTo(node, ValueTreeIdentifiers::EncapsulatorId,    nullptr, noEncapsulatorId);
    encapsulatorLabel .referTo(node, ValueTreeIdentifiers::EncapsulatorLabel, nullptr);
    countLimit        .referTo(node, ValueTreeIdentifiers::CountLimit,        nullptr);
    triggerLimit      .referTo(node, ValueTreeIdentifiers::TriggerLimit,      nullptr, NodePropertyTable::defaultTriggerLimit );
    loopLimit         .referTo(node, ValueTreeIdentifiers::LoopLimit,         nullptr, NodePropertyTable::defaultRootLoopLimit);
    switchCountLimit  .referTo(node, ValueTreeIdentifiers::SwitchCountLimit,  nullptr);
    subLoopCountLimit .referTo(node, ValueTreeIdentifiers::SubLoopCountLimit, nullptr);
    repeatValue       .referTo(node, ValueTreeIdentifiers::RepeatValue,       nullptr, NodePropertyTable::defaultRepeatValue);
    probability       .referTo(node, ValueTreeIdentifiers::Probability,       nullptr, NodePropertyTable::defaultProbability);
    modAmount         .referTo(node, ValueTreeIdentifiers::ModAmount,         nullptr, NodePropertyTable::defaultModAmount  );
    radius            .referTo(node, ValueTreeIdentifiers::Radius,            nullptr);
    traversalFlagValue.referTo(node, ValueTreeIdentifiers::TraversalFlagValue, nullptr);
    traversalInstance .referTo(node, ValueTreeIdentifiers::TraversalInstance, nullptr);
    nodeColour        .referTo(node, ValueTreeIdentifiers::NodeColour,        nullptr);
    ornamentUid       .referTo(node, ValueTreeIdentifiers::OrnamentUid,       nullptr);
}

bool NodePropertyTable::isAudioProperty(const juce::Identifier& identifier)
{
    for (const Row& row : rows) {
        if (row.identifier == identifier) {
            return true;
        }
    }

    return false;
}

NoteProperties::NoteProperties(juce::ValueTree note)
{
    midiPitch   .referTo(note, ValueTreeIdentifiers::MidiPitch,    nullptr);
    midiVelocity.referTo(note, ValueTreeIdentifiers::MidiVelocity, nullptr, GraphSnapshot::Note::fallbackValue);
    midiDuration.referTo(note, ValueTreeIdentifiers::MidiDuration, nullptr);
    midiChannel .referTo(note, ValueTreeIdentifiers::MidiChannel,  nullptr, NodePropertyTable::defaultMidiChannel);
}

ArrowProperties::ArrowProperties(juce::ValueTree arrow)
{
    const ArrowInfo::Settings defaults;

    const int defaultType     = static_cast<int>(defaults.type);
    const int defaultXBinding = static_cast<int>(defaults.xBinding);
    const int defaultYBinding = static_cast<int>(defaults.yBinding);

    arrowType.referTo(arrow, ValueTreeIdentifiers::ArrowType,    nullptr, defaultType);
    xBinding .referTo(arrow, ValueTreeIdentifiers::ArrowXBinding,nullptr, defaultXBinding);
    yBinding .referTo(arrow, ValueTreeIdentifiers::ArrowYBinding,nullptr, defaultYBinding);

    xMillisecondsPerSpace.referTo(arrow, ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, nullptr, defaults.xMillisecondsPerSpace);
    yMillisecondsPerSpace.referTo(arrow, ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, nullptr, defaults.yMillisecondsPerSpace);
    xSemitonesPerSpace   .referTo(arrow, ValueTreeIdentifiers::ArrowXSemitonesPerSpace,    nullptr, defaults.xSemitonesPerSpace);
    ySemitonesPerSpace   .referTo(arrow, ValueTreeIdentifiers::ArrowYSemitonesPerSpace,    nullptr, defaults.ySemitonesPerSpace);
    isSynced             .referTo(arrow, ValueTreeIdentifiers::ArrowSync,                  nullptr, defaults.isSynced);
    durationOverride     .referTo(arrow, ValueTreeIdentifiers::ArrowDuration,              nullptr, defaults.durationOverride);
    durationRatio        .referTo(arrow, ValueTreeIdentifiers::ArrowDurationRatio,         nullptr, defaults.durationRatio);
    pitchOffset          .referTo(arrow, ValueTreeIdentifiers::ArrowPitchOffset,           nullptr);
    countLimit           .referTo(arrow, ValueTreeIdentifiers::CountLimit,                 nullptr, NodePropertyTable::defaultNodeCountLimit);
}

TraversalProperties::TraversalProperties(juce::ValueTree traversal)
{
    traversalId    .referTo(traversal, ValueTreeIdentifiers::TraversalId,        nullptr);
    tempoMultiplier.referTo(traversal, ValueTreeIdentifiers::TempoMultiplier,    nullptr);
    colour         .referTo(traversal, ValueTreeIdentifiers::TraversalColour,    nullptr);
    channel        .referTo(traversal, ValueTreeIdentifiers::TraversalChannel,   nullptr);
    transpose      .referTo(traversal, ValueTreeIdentifiers::TraversalTranspose, nullptr);
    velocity       .referTo(traversal, ValueTreeIdentifiers::TraversalVelocity,  nullptr);
}

TraversalReferenceProperties::TraversalReferenceProperties(juce::ValueTree reference)
{
    traversalId      .referTo(reference, ValueTreeIdentifiers::TraversalId,       nullptr);
    traversalInstance.referTo(reference, ValueTreeIdentifiers::TraversalInstance, nullptr);
}

RuleProperties::RuleProperties(juce::ValueTree rule)
{
    ruleName  .referTo(rule, ValueTreeIdentifiers::RuleName,     nullptr);
    ruleSource.referTo(rule, ValueTreeIdentifiers::RuleSource,   nullptr);
    folderId  .referTo(rule, ValueTreeIdentifiers::RuleFolderId, nullptr);
}

FolderProperties::FolderProperties(juce::ValueTree folder)
{
    folderId      .referTo(folder, ValueTreeIdentifiers::FolderId,       nullptr);
    folderName    .referTo(folder, ValueTreeIdentifiers::FolderName,     nullptr);
    parentFolderId.referTo(folder, ValueTreeIdentifiers::FolderParentId, nullptr);
}

LibraryProperties::LibraryProperties(juce::ValueTree library)
{
    libraryUid .referTo(library, ValueTreeIdentifiers::LibraryUid,  nullptr);
    libraryName.referTo(library, ValueTreeIdentifiers::LibraryName, nullptr);
}

OrnamentProperties::OrnamentProperties(juce::ValueTree ornament)
{
    ornamentUid     .referTo(ornament, ValueTreeIdentifiers::OrnamentUid,      nullptr);
    ornamentName    .referTo(ornament, ValueTreeIdentifiers::OrnamentName,     nullptr);
    symbol          .referTo(ornament, ValueTreeIdentifiers::OrnamentSymbol,   nullptr);
    nextFigureNodeId.referTo(ornament, ValueTreeIdentifiers::NextFigureNodeId, nullptr, firstFigureNodeId);
    listIndex       .referTo(ornament, ValueTreeIdentifiers::OrnamentIndex,    nullptr, unlistedIndex);
}

FigureNoteProperties::FigureNoteProperties(juce::ValueTree figureNote)
{
    offset  .referTo(figureNote, ValueTreeIdentifiers::OrnamentOffset,   nullptr);
    velocity.referTo(figureNote, ValueTreeIdentifiers::OrnamentVelocity, nullptr);
}

PatchProperties::PatchProperties(juce::ValueTree patch)
{
    patchName.referTo(patch, ValueTreeIdentifiers::PatchName, nullptr);
    patchFile.referTo(patch, ValueTreeIdentifiers::PatchFile, nullptr);
}

CanvasSettingsProperties::CanvasSettingsProperties(juce::ValueTree canvasSettings)
{
    const ArrowInfo::Settings defaults;

    const int defaultXBinding = static_cast<int>(defaults.xBinding);
    const int defaultYBinding = static_cast<int>(defaults.yBinding);

    graphGridMultiplier   .referTo(canvasSettings, ValueTreeIdentifiers::GraphGridMultiplier,    nullptr);
    ornamentGridMultiplier.referTo(canvasSettings, ValueTreeIdentifiers::OrnamentGridMultiplier, nullptr);
    arrowXBinding         .referTo(canvasSettings, ValueTreeIdentifiers::ArrowXBinding,          nullptr, defaultXBinding);
    arrowYBinding         .referTo(canvasSettings, ValueTreeIdentifiers::ArrowYBinding,          nullptr, defaultYBinding);
    arrowXMillisecondsPerSpace.referTo(canvasSettings, ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, nullptr, defaults.xMillisecondsPerSpace);
    arrowYMillisecondsPerSpace.referTo(canvasSettings, ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, nullptr, defaults.yMillisecondsPerSpace);
    arrowXSemitonesPerSpace   .referTo(canvasSettings, ValueTreeIdentifiers::ArrowXSemitonesPerSpace,    nullptr, defaults.xSemitonesPerSpace);
    arrowYSemitonesPerSpace   .referTo(canvasSettings, ValueTreeIdentifiers::ArrowYSemitonesPerSpace,    nullptr, defaults.ySemitonesPerSpace);
    arrowXTarget          .referTo(canvasSettings, ValueTreeIdentifiers::ArrowXTarget,           nullptr, defaultXBinding);
    arrowYTarget          .referTo(canvasSettings, ValueTreeIdentifiers::ArrowYTarget,           nullptr, defaultYBinding);
}
