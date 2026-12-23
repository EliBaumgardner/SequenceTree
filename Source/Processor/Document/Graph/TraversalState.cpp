module SequenceTree.Processor;

TraversalState::TraversalState(GraphState& graphState) : graphState(graphState)
{
    map = juce::ValueTree(ValueTreeIdentifiers::TraversalMap);
}

juce::ValueTree TraversalState::addTraversalData(int traversalId, juce::UndoManager* undoManager)
{
    juce::ValueTree existing = map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, traversalId);

    if (existing.isValid()) {
        return existing;
    }

    juce::ValueTree traversalData {ValueTreeIdentifiers::TraversalData};

    TraversalProperties properties(traversalData);

    const juce::String defaultColour = juce::Colours::white.toString();

    properties.traversalId    .setValue(traversalId,      undoManager);
    properties.tempoMultiplier.setValue(defaultTempoMult, undoManager);
    properties.colour         .setValue(defaultColour,    undoManager);
    properties.channel        .setValue(defaultChannel,   undoManager);
    properties.transpose      .setValue(defaultTranspose, undoManager);
    properties.velocity       .setValue(defaultVelocity,  undoManager);

    map.addChild(traversalData, -1, undoManager);

    return traversalData;
}

TraversalInfo::Settings TraversalState::settingsFor(TraversalInfo::Key key) const
{
    TraversalInfo::Settings settings;

    juce::ValueTree traversalData = map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, key.typeId);

    const TraversalProperties traversal(traversalData);

    settings.key = key;

    if (traversalData.isValid()) {
        const double storedTempoMultiplier = traversal.tempoMultiplier;
        const double storedVelocity        = traversal.velocity;

        if (storedTempoMultiplier > 0.0) {
            settings.tempoMultiplier = juce::jlimit(TraversalInfo::Settings::minimumTempoMultiplier, TraversalInfo::Settings::maximumTempoMultiplier, storedTempoMultiplier);
        }

        if (! traversal.channel.isUsingDefault()) {
            settings.channel = std::clamp<int>(traversal.channel, NodeInfo::minimumMidiChannel, NodeInfo::maximumMidiChannel);
        }

        if (! traversal.transpose.isUsingDefault()) {
            settings.transpose = std::clamp<int>(traversal.transpose, TraversalInfo::Settings::minimumTranspose, TraversalInfo::Settings::maximumTranspose);
        }

        if (! traversal.velocity.isUsingDefault() && std::isfinite(storedVelocity)) {
            settings.velocityMultiplier = std::clamp(storedVelocity, TraversalInfo::Settings::minimumVelocityMultiplier, TraversalInfo::Settings::maximumVelocityMultiplier);
        }
    }

    return settings;
}

void TraversalState::collectKeys(std::vector<TraversalInfo::Key>& keys) const
{
    auto appendKey = [&keys](TraversalInfo::Key key) {
        if (key.typeId <= 0) {
            return;
        }

        if (std::ranges::find(keys, key) == keys.end()) {
            keys.push_back(key);
        }
    };

    for (int i = 0; i < graphState.nodeMap.getNumChildren(); ++i) {
        const juce::ValueTree node = graphState.nodeMap.getChild(i);

        if (node.getType() == ValueTreeIdentifiers::TraversalFlagData) {
            const NodeProperties flag(node);

            int flagValue = flag.traversalFlagValue;

            if (flagValue < 0) {
                flagValue = -flagValue;
            }

            appendKey({ flagValue, flag.traversalInstance });

            continue;
        }

        const juce::ValueTree equipped = node.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

        for (int child = 0; child < equipped.getNumChildren(); ++child) {
            const TraversalReferenceProperties reference(equipped.getChild(child));

            appendKey({ reference.traversalId, reference.traversalInstance });
        }
    }
}

void TraversalState::equipRoot(juce::ValueTree rootNode, const std::vector<TraversalInfo::Key>& keys, juce::UndoManager* undoManager)
{
    juce::ValueTree traversalChildrenIds = rootNode.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

    for (int referenceIndex = traversalChildrenIds.getNumChildren() - 1; referenceIndex >= 0; --referenceIndex) {
        const juce::ValueTree reference = traversalChildrenIds.getChild(referenceIndex);

        const TraversalReferenceProperties referenceProperties(reference);

        const TraversalInfo::Key existingKey { referenceProperties.traversalId, referenceProperties.traversalInstance };

        if (std::ranges::find(keys, existingKey) == keys.end()) {
            traversalChildrenIds.removeChild(referenceIndex, undoManager);
        }
    }

    for (const TraversalInfo::Key& key : keys) {
        juce::ValueTree traversalIdTree { ValueTreeIdentifiers::TraversalId };

        TraversalReferenceProperties reference(traversalIdTree);

        addTraversalData(key.typeId, undoManager);

        if (findReference(traversalChildrenIds, key).isValid()) {
            continue;
        }

        reference.traversalId      .setValue(key.typeId,   undoManager);
        reference.traversalInstance.setValue(key.instance, undoManager);

        traversalChildrenIds.addChild(traversalIdTree, -1, undoManager);
    }
}

int TraversalState::unusedInstance(int traversalTypeId) const
{
    std::vector<TraversalInfo::Key> equippedKeys;
    collectKeys(equippedKeys);

    std::unordered_set<int> usedInstances;

    for (const TraversalInfo::Key& key : equippedKeys) {
        if (key.typeId == traversalTypeId) {
            usedInstances.insert(key.instance);
        }
    }

    int instance = 0;

    while (instance < TraversalInfo::Key::maxInstances - 1 && usedInstances.count(instance) > 0) {
        instance = instance + 1;
    }

    return instance;
}

juce::ValueTree TraversalState::findReference(const juce::ValueTree& references, const TraversalInfo::Key& key)
{
    for (int i = 0; i < references.getNumChildren(); ++i) {
        const juce::ValueTree reference = references.getChild(i);

        const TraversalReferenceProperties referenceProperties(reference);

        const TraversalInfo::Key referencedKey { referenceProperties.traversalId, referenceProperties.traversalInstance };

        if (referencedKey == key) {
            return reference;
        }
    }

    return {};
}
