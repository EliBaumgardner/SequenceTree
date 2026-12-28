module SequenceTree.Processor;

StateProperties::StateProperties(juce::ValueTree state)
{
    juce::ValueTree patch = state.getChildWithName(JuceKit::PatchIdentifiers::Patch);

    schemaVersion  .referTo(state, ValueTreeIdentifiers::SchemaVersion,        nullptr);
    editedSinceSave.referTo(patch, JuceKit::PatchIdentifiers::EditedSinceSave, nullptr);
    patchFile      .referTo(patch, JuceKit::PatchIdentifiers::PatchFile,       nullptr);
}

NodeProperties::NodeProperties(juce::ValueTree node)
{
    rootNodeId        .referTo(node, ValueTreeIdentifiers::RootNodeId,         nullptr);
    encapsulatorId    .referTo(node, ValueTreeIdentifiers::EncapsulatorId,     nullptr, NodeInfo::noEncapsulatorId);
    encapsulatorLabel .referTo(node, ValueTreeIdentifiers::EncapsulatorLabel,  nullptr);
    countLimit        .referTo(node, ValueTreeIdentifiers::CountLimit,         nullptr, NodeInfo::defaultCountLimit);
    triggerLimit      .referTo(node, ValueTreeIdentifiers::TriggerLimit,       nullptr, NodeInfo::defaultTriggerLimit);
    loopLimit         .referTo(node, ValueTreeIdentifiers::LoopLimit,          nullptr, NodeInfo::defaultSubLoopLimit);
    switchCountLimit  .referTo(node, ValueTreeIdentifiers::SwitchCountLimit,   nullptr, NodeInfo::defaultSwitchCountLimit);
    subLoopCountLimit .referTo(node, ValueTreeIdentifiers::SubLoopCountLimit,  nullptr, NodeInfo::defaultSubLoopLimit);
    repeatValue       .referTo(node, ValueTreeIdentifiers::RepeatValue,        nullptr, NodeInfo::defaultRepeatValue);
    probability       .referTo(node, ValueTreeIdentifiers::Probability,        nullptr, NodeInfo::defaultProbability);
    modAmount         .referTo(node, ValueTreeIdentifiers::ModAmount,          nullptr);
    traversalFlagValue.referTo(node, ValueTreeIdentifiers::TraversalFlagValue, nullptr);
    traversalInstance .referTo(node, ValueTreeIdentifiers::TraversalInstance,  nullptr);
    radius            .referTo(node, ValueTreeIdentifiers::Radius,             nullptr);
    nodeColour        .referTo(node, ValueTreeIdentifiers::NodeColour,         nullptr);
    ornamentUid       .referTo(node, ValueTreeIdentifiers::OrnamentUid,        nullptr);
}

NoteProperties::NoteProperties(juce::ValueTree note)
{
    midiPitch   .referTo(note, ValueTreeIdentifiers::MidiPitch,    nullptr);
    midiVelocity.referTo(note, ValueTreeIdentifiers::MidiVelocity, nullptr, GraphSnapshot::Note::fallbackValue);
    midiDuration.referTo(note, ValueTreeIdentifiers::MidiDuration, nullptr);
    midiChannel .referTo(note, ValueTreeIdentifiers::MidiChannel,  nullptr, NodeInfo::minimumMidiChannel);
}

ArrowProperties::ArrowProperties(juce::ValueTree arrow)
{
    const ArrowInfo::Settings defaults;

    const int defaultType     = std::to_underlying(defaults.type);
    const int defaultXBinding = std::to_underlying(defaults.xBinding);
    const int defaultYBinding = std::to_underlying(defaults.yBinding);

    type                 .referTo(arrow, ValueTreeIdentifiers::ArrowType,                  nullptr, defaultType);
    xBinding             .referTo(arrow, ValueTreeIdentifiers::ArrowXBinding,              nullptr, defaultXBinding);
    yBinding             .referTo(arrow, ValueTreeIdentifiers::ArrowYBinding,              nullptr, defaultYBinding);
    xMillisecondsPerSpace.referTo(arrow, ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, nullptr, defaults.xMillisecondsPerSpace);
    yMillisecondsPerSpace.referTo(arrow, ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, nullptr, defaults.yMillisecondsPerSpace);
    xSemitonesPerSpace   .referTo(arrow, ValueTreeIdentifiers::ArrowXSemitonesPerSpace,    nullptr, defaults.xSemitonesPerSpace);
    ySemitonesPerSpace   .referTo(arrow, ValueTreeIdentifiers::ArrowYSemitonesPerSpace,    nullptr, defaults.ySemitonesPerSpace);
    isSynced             .referTo(arrow, ValueTreeIdentifiers::ArrowSync,                  nullptr, defaults.isSynced);
    durationOverride     .referTo(arrow, ValueTreeIdentifiers::ArrowDuration,              nullptr, ArrowInfo::noDurationOverride);
    durationRatio        .referTo(arrow, ValueTreeIdentifiers::ArrowDurationRatio,         nullptr, defaults.durationRatio);
    pitchOffset          .referTo(arrow, ValueTreeIdentifiers::ArrowPitchOffset,           nullptr);
    countLimit           .referTo(arrow, ValueTreeIdentifiers::CountLimit,                 nullptr, NodeInfo::defaultCountLimit);
}

CanvasSettingsProperties::CanvasSettingsProperties(juce::ValueTree canvasSettings)
{
    const ArrowInfo::Settings defaults;

    const int defaultXBinding = std::to_underlying(defaults.xBinding);
    const int defaultYBinding = std::to_underlying(defaults.yBinding);

    graphGridMultiplier   .referTo(canvasSettings, ValueTreeIdentifiers::GraphGridMultiplier,        nullptr, defaultGridMultiplier);
    ornamentGridMultiplier.referTo(canvasSettings, ValueTreeIdentifiers::OrnamentGridMultiplier,     nullptr, defaultGridMultiplier);
    xBinding              .referTo(canvasSettings, ValueTreeIdentifiers::ArrowXBinding,              nullptr, defaultXBinding);
    yBinding              .referTo(canvasSettings, ValueTreeIdentifiers::ArrowYBinding,              nullptr, defaultYBinding);
    xMillisecondsPerSpace .referTo(canvasSettings, ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, nullptr, defaults.xMillisecondsPerSpace);
    yMillisecondsPerSpace .referTo(canvasSettings, ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, nullptr, defaults.yMillisecondsPerSpace);
    xSemitonesPerSpace    .referTo(canvasSettings, ValueTreeIdentifiers::ArrowXSemitonesPerSpace,    nullptr, defaults.xSemitonesPerSpace);
    ySemitonesPerSpace    .referTo(canvasSettings, ValueTreeIdentifiers::ArrowYSemitonesPerSpace,    nullptr, defaults.ySemitonesPerSpace);
    xTarget               .referTo(canvasSettings, ValueTreeIdentifiers::ArrowXTarget,               nullptr, defaultXBinding);
    yTarget               .referTo(canvasSettings, ValueTreeIdentifiers::ArrowYTarget,               nullptr, defaultYBinding);
}

TraversalProperties::TraversalProperties(juce::ValueTree traversal)
{
    const TraversalInfo::Settings defaults;

    traversalId    .referTo(traversal, ValueTreeIdentifiers::TraversalId,        nullptr);
    tempoMultiplier.referTo(traversal, ValueTreeIdentifiers::TempoMultiplier,    nullptr, defaults.tempoMultiplier);
    colour         .referTo(traversal, ValueTreeIdentifiers::TraversalColour,    nullptr, TraversalInfo::defaultColour);
    channel        .referTo(traversal, ValueTreeIdentifiers::TraversalChannel,   nullptr, defaults.channel);
    transpose      .referTo(traversal, ValueTreeIdentifiers::TraversalTranspose, nullptr, defaults.transpose);
    velocity       .referTo(traversal, ValueTreeIdentifiers::TraversalVelocity,  nullptr, defaults.velocityMultiplier);
}

TraversalReferenceProperties::TraversalReferenceProperties(juce::ValueTree reference)
{
    traversalId      .referTo(reference, ValueTreeIdentifiers::TraversalId,       nullptr);
    traversalInstance.referTo(reference, ValueTreeIdentifiers::TraversalInstance, nullptr);
}

RuleListProperties::RuleListProperties(juce::ValueTree rules)
{
    activeRuleId.referTo(rules, ValueTreeIdentifiers::ActiveRuleId, nullptr, TraversalInfo::noActiveRuleId);
}

RuleProperties::RuleProperties(juce::ValueTree rule)
{
    id        .referTo(rule, JuceKit::CanvasIdentifiers::Id,     nullptr);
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
    nextFigureNodeId.referTo(ornament, ValueTreeIdentifiers::NextFigureNodeId, nullptr, OrnamentInfo::firstFigureNodeId);
    listIndex       .referTo(ornament, ValueTreeIdentifiers::OrnamentIndex,    nullptr, OrnamentInfo::unlistedIndex);
}

FigureProperties::FigureProperties(juce::ValueTree figure)
{
    hostId.referTo(figure, ValueTreeIdentifiers::OrnamentHostId, nullptr, OrnamentInfo::noHostId);
}

FigureNoteProperties::FigureNoteProperties(juce::ValueTree figureNote)
{
    offset  .referTo(figureNote, ValueTreeIdentifiers::OrnamentOffset,   nullptr);
    velocity.referTo(figureNote, ValueTreeIdentifiers::OrnamentVelocity, nullptr);
}
