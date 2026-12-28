module SequenceTree.Processor;

TraversalState::TraversalState(GraphState& graphState) : graphState(graphState)
{
    map = juce::ValueTree(ValueTreeIdentifiers::TraversalMap);
}

juce::ValueTree TraversalState::addTraversalData(int traversalId, JuceKit::Edit edit)
{
    juce::ValueTree existing = map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, traversalId);

    if (existing.isValid()) {
        return existing;
    }

    juce::ValueTree traversalData {ValueTreeIdentifiers::TraversalData};

    TraversalProperties properties(traversalData);

    properties.traversalId.setValue(traversalId, edit);

    DocumentSchema::fillMissing(properties.tempoMultiplier, edit);
    DocumentSchema::fillMissing(properties.colour,          edit);
    DocumentSchema::fillMissing(properties.channel,         edit);
    DocumentSchema::fillMissing(properties.transpose,       edit);
    DocumentSchema::fillMissing(properties.velocity,        edit);

    map.addChild(traversalData, -1, edit);

    return traversalData;
}

TraversalInfo::Settings TraversalState::settingsFor(TraversalInfo::Key key) const
{
    TraversalInfo::Settings settings;

    const TraversalProperties traversal(map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, key.typeId));

    settings.key = key;

    if (traversal.tempoMultiplier.get() > 0.0) {
        DocumentSchema::loadNumber(traversal.tempoMultiplier, TraversalInfo::Settings::minimumTempoMultiplier, TraversalInfo::Settings::maximumTempoMultiplier, settings.tempoMultiplier);
    }

    DocumentSchema::loadNumber(traversal.velocity,  TraversalInfo::Settings::minimumVelocityMultiplier, TraversalInfo::Settings::maximumVelocityMultiplier, settings.velocityMultiplier);
    DocumentSchema::loadNumber(traversal.channel,   NodeInfo::minimumMidiChannel,                       NodeInfo::maximumMidiChannel,                       settings.channel);
    DocumentSchema::loadNumber(traversal.transpose, TraversalInfo::Settings::minimumTranspose,          TraversalInfo::Settings::maximumTranspose,          settings.transpose);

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

void TraversalState::equipRoot(juce::ValueTree rootNode, const std::vector<TraversalInfo::Key>& keys, JuceKit::Edit edit)
{
    juce::ValueTree traversalChildrenIds = rootNode.getChildWithName(ValueTreeIdentifiers::TraversalChildrenIds);

    for (int referenceIndex = traversalChildrenIds.getNumChildren() - 1; referenceIndex >= 0; --referenceIndex) {
        const juce::ValueTree reference = traversalChildrenIds.getChild(referenceIndex);

        const TraversalReferenceProperties referenceProperties(reference);

        const TraversalInfo::Key existingKey { referenceProperties.traversalId, referenceProperties.traversalInstance };

        if (std::ranges::find(keys, existingKey) == keys.end()) {
            traversalChildrenIds.removeChild(referenceIndex, edit);
        }
    }

    for (const TraversalInfo::Key& key : keys) {
        juce::ValueTree traversalIdTree { ValueTreeIdentifiers::TraversalId };

        TraversalReferenceProperties reference(traversalIdTree);

        addTraversalData(key.typeId, edit);

        if (findReference(traversalChildrenIds, key).isValid()) {
            continue;
        }

        reference.traversalId      .setValue(key.typeId,   edit);
        reference.traversalInstance.setValue(key.instance, edit);

        traversalChildrenIds.addChild(traversalIdTree, -1, edit);
    }
}

void TraversalState::addMissingData(JuceKit::Edit edit)
{
    std::vector<TraversalInfo::Key> voicesInUse;

    collectKeys(voicesInUse);

    for (const TraversalInfo::Key& voice : voicesInUse) {
        addTraversalData(voice.typeId, edit);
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
