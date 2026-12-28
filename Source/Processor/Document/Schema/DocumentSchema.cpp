module SequenceTree.Processor;

constexpr std::array<DocumentSchema::NodeRow, 6> DocumentSchema::nodeRows {{
    { .identifier = ValueTreeIdentifiers::CountLimit,        .initialValue = NodeInfo::defaultCountLimit,       .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::TriggerLimit,      .initialValue = NodeInfo::defaultTriggerLimit },
    { .identifier = ValueTreeIdentifiers::RepeatValue,       .initialValue = NodeInfo::defaultRepeatValue,      .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::SwitchCountLimit,  .initialValue = NodeInfo::initialSwitchCountLimit, .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::SubLoopCountLimit, .initialValue = NodeInfo::initialSubLoopLimit,     .isInheritedByChild = true },
    { .identifier = ValueTreeIdentifiers::Probability,       .initialValue = NodeInfo::defaultProbability,      .isInheritedByChild = true }
}};

constexpr std::array<DocumentSchema::PlaybackRow, 31> DocumentSchema::playbackRows {{
    { ValueTreeIdentifiers::EncapsulatorId,     PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::OrnamentUid,        PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::TraversalFlagValue, PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::TraversalInstance,  PlaybackUpdate::RebuildGraph },

    { ValueTreeIdentifiers::CountLimit,        PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::TriggerLimit,      PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::LoopLimit,         PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::SwitchCountLimit,  PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::SubLoopCountLimit, PlaybackUpdate::RebuildGraph },

    { ValueTreeIdentifiers::RepeatValue, PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::Probability, PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::ModAmount,   PlaybackUpdate::RebuildGraph },

    { ValueTreeIdentifiers::MidiPitch,    PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::MidiVelocity, PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::MidiDuration, PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::MidiChannel,  PlaybackUpdate::RebuildGraph },

    { ValueTreeIdentifiers::ArrowType,                  PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::ArrowSync,                  PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::ArrowXBinding,              PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::ArrowYBinding,              PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::ArrowXSemitonesPerSpace,    PlaybackUpdate::RebuildGraph },
    { ValueTreeIdentifiers::ArrowYSemitonesPerSpace,    PlaybackUpdate::RebuildGraph },

    { ValueTreeIdentifiers::Radius,             PlaybackUpdate::RefreshDurations },
    { ValueTreeIdentifiers::ArrowDuration,      PlaybackUpdate::RefreshDurations },
    { ValueTreeIdentifiers::ArrowDurationRatio, PlaybackUpdate::RefreshDurations },

    { ValueTreeIdentifiers::TempoMultiplier,    PlaybackUpdate::RefreshTraversal },
    { ValueTreeIdentifiers::TraversalChannel,   PlaybackUpdate::RefreshTraversal },
    { ValueTreeIdentifiers::TraversalTranspose, PlaybackUpdate::RefreshTraversal },
    { ValueTreeIdentifiers::TraversalVelocity,  PlaybackUpdate::RefreshTraversal }
}};

static_assert(std::ranges::all_of(DocumentSchema::nodeRows, [](const DocumentSchema::NodeRow& setting) {
    const auto isAbout = [&setting](const DocumentSchema::PlaybackRow& row) { return &row.identifier == &setting.identifier; };

    return std::ranges::any_of(DocumentSchema::playbackRows, isAbout);
}), "every setting in nodeRows has a row in playbackRows, or playback would not hear an edit to it");

static_assert(std::ranges::all_of(DocumentSchema::playbackRows, [](const DocumentSchema::PlaybackRow& setting) {
    const auto isAbout = [&setting](const DocumentSchema::PlaybackRow& row) { return &row.identifier == &setting.identifier; };

    return std::ranges::count_if(DocumentSchema::playbackRows, isAbout) == 1;
}), "playbackRows holds one row for a setting, since playbackUpdateOf answers with the first");

DocumentSchema::PlaybackUpdate DocumentSchema::playbackUpdateOf(const juce::Identifier& identifier)
{
    const auto isAbout = [&identifier](const PlaybackRow& row) { return row.identifier == identifier; };

    const auto row = std::ranges::find_if(playbackRows, isAbout);

    if (row == playbackRows.end()) {
        return PlaybackUpdate::None;
    }

    return row->update;
}

const juce::Identifier& DocumentSchema::treeOf(NodeInfo::Kind kind)
{
    switch (kind) {
        case NodeInfo::Kind::Root:                 return ValueTreeIdentifiers::RootNodeData;
        case NodeInfo::Kind::Node:                 return ValueTreeIdentifiers::NodeData;
        case NodeInfo::Kind::Alternative:          return ValueTreeIdentifiers::AlternativeNodeData;
        case NodeInfo::Kind::TraversalFlag:        return ValueTreeIdentifiers::TraversalFlagData;
        case NodeInfo::Kind::Modulator:            return ValueTreeIdentifiers::ModulatorData;
        case NodeInfo::Kind::ModulatorRoot:        return ValueTreeIdentifiers::ModulatorRootData;
        case NodeInfo::Kind::AlternativeModulator: return ValueTreeIdentifiers::AlternativeModulatorData;
        case NodeInfo::Kind::Encapsulator:         return ValueTreeIdentifiers::EncapsulatorData;
    }

    return ValueTreeIdentifiers::NodeData;
}

void DocumentSchema::setInitialValues(juce::ValueTree node, JuceKit::Edit edit)
{
    for (const NodeRow& row : nodeRows) {
        node.setProperty(row.identifier, row.initialValue, edit);
    }
}

void DocumentSchema::inheritValues(const juce::ValueTree& parent, juce::ValueTree child, JuceKit::Edit edit)
{
    for (const NodeRow& row : nodeRows) {
        if (row.isInheritedByChild && parent.hasProperty(row.identifier)) {
            child.setProperty(row.identifier, parent.getProperty(row.identifier), edit);
        }
    }
}
