module SequenceTree.Processor;

static void applySettingDefaults(const juce::ValueTree& canvasSettings)
{
    CanvasSettingsProperties settings(canvasSettings);

    DocumentSchema::fillMissing(settings.graphGridMultiplier,    JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.ornamentGridMultiplier, JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.xBinding,               JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.yBinding,               JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.xMillisecondsPerSpace,  JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.yMillisecondsPerSpace,  JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.xSemitonesPerSpace,     JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.ySemitonesPerSpace,     JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.xTarget,                JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(settings.yTarget,                JuceKit::Edit::untracked);
}

PluginDocument::PluginDocument()
{
    patchFiles.unsavedChanges.ignoredProperties = { ValueTreeIdentifiers::ActiveOrnamentUid };

    traversalRuleState.ensureDefaultRule();

    applySettingDefaults(canvasSettings);

    publishedLibraries.load(patchFiles.userFolder.getChildFile("Ornament Libraries"));
    publishedLibraries.importLegacyLibraries(patchFiles.settingsFolder.getChildFile("Ornament Libraries"));

    for (juce::ValueTree& tree : savedTrees) {
        changeWatchers.emplace_back(patchFiles.unsavedChanges, tree);
        changeWatchers.emplace_back(stateCopy, tree);
    }

    changeWatchers.emplace_back(stateCopy, patchFiles.patch);
}

juce::ValueTree PluginDocument::createState(const juce::ValueTree& parameters) const
{
    juce::ValueTree state(ValueTreeIdentifiers::PluginState);

    state.addChild(graphState.nodeMap         .createCopy(),  1, JuceKit::Edit::untracked);
    state.addChild(graphState.traversals.map  .createCopy(), -1, JuceKit::Edit::untracked);

    state.addChild(traversalRuleState.rules   .createCopy(), -1, JuceKit::Edit::untracked);
    state.addChild(traversalRuleState.folders .createCopy(), -1, JuceKit::Edit::untracked);

    state.addChild(colourPresets              .createCopy(), -1, JuceKit::Edit::untracked);
    state.addChild(canvasSettings             .createCopy(), -1, JuceKit::Edit::untracked);

    state.addChild(ornamentLibraries.libraries.createCopy(), -1, JuceKit::Edit::untracked);
    state.addChild(parameters,                               -1, JuceKit::Edit::untracked);
    state.addChild(patchFiles.patch           .createCopy(), -1, JuceKit::Edit::untracked);

    StateProperties(state).schemaVersion.setValue(schemaVersion, JuceKit::Edit::untracked);

    return state;
}

static void clampGridMultipliers(const juce::ValueTree& canvasSettings)
{
    CanvasSettingsProperties settings(canvasSettings);

    for (juce::CachedValue<double>* multiplier : { &settings.graphGridMultiplier, &settings.ornamentGridMultiplier }) {
        double clamped = CanvasSettingsProperties::minimumGridMultiplier;

        DocumentSchema::loadNumber(*multiplier, CanvasSettingsProperties::minimumGridMultiplier, CanvasSettingsProperties::maximumGridMultiplier, clamped);

        multiplier->setValue(clamped, JuceKit::Edit::untracked);
    }
}

void PluginDocument::restore(const juce::ValueTree& savedTree)
{
    const StateProperties savedState(savedTree);

    const int savedSchemaVersion = savedState.schemaVersion;

    juce::ValueTree restoredTree = savedTree;

    if (savedSchemaVersion < firstSchemaWithSpaceValues) {
        restoredTree = savedTree.createCopy();

        convertLegacySpaces(restoredTree);
    }

    juce::ValueTree restoredNodeMap = restoredTree;
    juce::ValueTree restoredTraversalMap;
    juce::ValueTree restoredRules;
    juce::ValueTree restoredFolders;
    juce::ValueTree restoredPresets;
    juce::ValueTree restoredCanvasSettings;
    juce::ValueTree restoredPatch;
    juce::ValueTree restoredLibraries;

    if (restoredTree.getType() == ValueTreeIdentifiers::PluginState) {
        restoredNodeMap        = restoredTree.getChildWithName(ValueTreeIdentifiers::NodeMap);
        restoredTraversalMap   = restoredTree.getChildWithName(ValueTreeIdentifiers::TraversalMap);
        restoredRules          = restoredTree.getChildWithName(ValueTreeIdentifiers::TraversalRules);
        restoredFolders        = restoredTree.getChildWithName(ValueTreeIdentifiers::TraversalRuleFolders);
        restoredPresets        = restoredTree.getChildWithName(JuceKit::InterfaceIdentifiers::ColourPresets);
        restoredCanvasSettings = restoredTree.getChildWithName(ValueTreeIdentifiers::CanvasSettings);
        restoredPatch          = restoredTree.getChildWithName(JuceKit::PatchIdentifiers::Patch);
        restoredLibraries      = restoredTree.getChildWithName(ValueTreeIdentifiers::OrnamentLibraries);
    }

    workspaceSync.beginDocumentReplace();

    graphState.replaceState(restoredNodeMap, restoredTraversalMap);
    traversalRuleState.replaceState(restoredRules, restoredFolders);
    ornamentLibraries.replaceState(restoredLibraries);

    traversalRuleState.ensureDefaultRule();

    colourPresets.copyPropertiesAndChildrenFrom(restoredPresets, JuceKit::Edit::untracked);

    canvasSettings.copyPropertiesFrom(restoredCanvasSettings, JuceKit::Edit::untracked);

    applySettingDefaults(canvasSettings);
    clampGridMultipliers(canvasSettings);

    patchFiles.restore(restoredPatch);

    workspaceSync.endDocumentReplace();

    undoManager        .clearUndoHistory();
    ruleUndoManager    .clearUndoHistory();
    ornamentUndoManager.clearUndoHistory();

    if (restoredLibraries.isValid()) {
        return;
    }

    publishedLibraries.rescan();

    for (const juce::ValueTree& library : publishedLibraries.libraries) {
        for (const juce::ValueTree& ornament : library) {
            const OrnamentProperties published(ornament);

            const juce::String ornamentUid = published.ornamentUid;

            if (graphState.nodeMap.getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, ornamentUid).isValid()) {
                ornamentLibraries.addPublished(library, ornament, JuceKit::Edit::untracked);
            }
        }
    }
}

