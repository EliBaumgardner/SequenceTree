#include "PluginDocument.h"
#include "Processor/Document/StateJson.h"
#include "Processor/Document/TypedProperties.h"
#include "Core/Model/ArrowInfo.h"

PluginDocument::PluginDocument()
{
    const juce::File applicationSupport = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support");

    recentPatches.listFile = applicationSupport.getChildFile(JucePlugin_Name).getChildFile("Recent Patches.txt");

    startUntitledPatch();

    publishedLibraries.load(userFolder.getChildFile("Ornament Libraries"));
    publishedLibraries.importLegacyLibraries(applicationSupport.getChildFile(JucePlugin_Name).getChildFile("Ornament Libraries"));

    watchForChanges();
}

juce::ValueTree PluginDocument::createState(const juce::ValueTree& parameters) const
{
    juce::ValueTree state(ValueTreeIdentifiers::PluginState);

    state.addChild(graphState.nodeMap.createCopy(),          -1, nullptr);
    state.addChild(graphState.traversals.map.createCopy(),   -1, nullptr);

    state.addChild(traversalRuleState.rules.createCopy(),    -1, nullptr);
    state.addChild(traversalRuleState.folders.createCopy(),  -1, nullptr);

    state.addChild(colourPresets.createCopy(),               -1, nullptr);
    state.addChild(canvasSettings.createCopy(),              -1, nullptr);

    state.addChild(ornamentLibraries.libraries.createCopy(), -1, nullptr);
    state.addChild(parameters,                               -1, nullptr);
    state.addChild(patch.createCopy(),                       -1, nullptr);

    state.setProperty(ValueTreeIdentifiers::SchemaVersion, schemaVersion, nullptr);

    return state;
}

juce::File PluginDocument::claimUntitledPatch() const
{
    static juce::StringArray claimedPatches;

    static juce::CriticalSection claimedPatchesLock;

    const juce::ScopedLock claimLock(claimedPatchesLock);

    const juce::String untitledName = "Untitled";

    juce::File untitledPatch = patchFolder.getChildFile(untitledName).withFileExtension(StateJson::patchExtension);

    int untitledNumber = 1;

    while (untitledPatch.exists() || claimedPatches.contains(untitledPatch.getFullPathName())) {
        ++untitledNumber;

        const juce::String numberedName = untitledName + " (" + juce::String(untitledNumber) + ")";

        untitledPatch = patchFolder.getChildFile(numberedName).withFileExtension(StateJson::patchExtension);
    }

    claimedPatches.add(untitledPatch.getFullPathName());

    return untitledPatch;
}

static void applySettingDefaults(const juce::ValueTree& canvasSettings)
{
    CanvasSettingsProperties settings(canvasSettings);

    if (settings.arrowXBinding.isUsingDefault()) {
        settings.arrowXBinding.setValue(settings.arrowXBinding.getDefault(), nullptr);
    }

    if (settings.arrowYBinding.isUsingDefault()) {
        settings.arrowYBinding.setValue(settings.arrowYBinding.getDefault(), nullptr);
    }

    for (juce::CachedValue<int>* spaceValue : { &settings.arrowXMillisecondsPerSpace, &settings.arrowYMillisecondsPerSpace,
                                                &settings.arrowXSemitonesPerSpace,    &settings.arrowYSemitonesPerSpace }) {
        if (spaceValue->isUsingDefault()) {
            spaceValue->setValue(spaceValue->getDefault(), nullptr);
        }
    }

    if (settings.arrowXTarget.isUsingDefault()) {
        settings.arrowXTarget.setValue(settings.arrowXTarget.getDefault(), nullptr);
    }

    if (settings.arrowYTarget.isUsingDefault()) {
        settings.arrowYTarget.setValue(settings.arrowYTarget.getDefault(), nullptr);
    }
}

static void applyNewPatchSettings(juce::ValueTree canvasSettings)
{
    CanvasSettingsProperties settings(canvasSettings);

    canvasSettings.removeAllProperties(nullptr);

    settings.graphGridMultiplier.setValue(CanvasSettingsProperties::defaultGraphGridMultiplier, nullptr);
    settings.ornamentGridMultiplier.setValue(CanvasSettingsProperties::defaultOrnamentGridMultiplier, nullptr);

    applySettingDefaults(canvasSettings);
}

/*
    Before schema version 2 a grid space was 50 px worth 250 ms and 1 semitone, scaled per axis by a
    multiplier, and the graph grid's 1x was that 50 px. A grid space is now the 100 px cell of the
    graph grid at 1x and holds its own milliseconds and semitones, so every arrow takes the values
    that give the same duration and pitch, and the graph grid multiplier is halved so the grid looks
    as it did. The canvas settings only drop their multipliers: new arrows start from the current
    defaults of 250 ms and 1 semitone per grid square.
*/
static void convertLegacySpaces(juce::ValueTree tree)
{
    constexpr double legacyMillisecondsPerSpace = 250.0;
    constexpr double legacySemitonesPerSpace    = 1.0;
    constexpr double legacySpacesPerSpace       = 2.0;
    constexpr double legacyDefaultMultiplier    = 1.0;
    constexpr double smallestGridMultiplier     = 1.0;

    struct Axis
    {
        const juce::Identifier& binding;
        const juce::Identifier& multiplier;
        const juce::Identifier& milliseconds;
        const juce::Identifier& semitones;
    };

    const Axis axes[] {
        { ValueTreeIdentifiers::ArrowXBinding, ValueTreeIdentifiers::LegacyArrowXMultiplier, ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, ValueTreeIdentifiers::ArrowXSemitonesPerSpace },
        { ValueTreeIdentifiers::ArrowYBinding, ValueTreeIdentifiers::LegacyArrowYMultiplier, ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, ValueTreeIdentifiers::ArrowYSemitonesPerSpace }
    };

    const bool isCanvasSettings = tree.hasType(ValueTreeIdentifiers::CanvasSettings);

    for (const Axis& axis : axes) {
        if (isCanvasSettings) {
            tree.removeProperty(axis.multiplier, nullptr);

            continue;
        }

        if (! tree.hasProperty(axis.binding) && ! tree.hasProperty(axis.multiplier)) {
            continue;
        }

        const double multiplier   = tree.getProperty(axis.multiplier, legacyDefaultMultiplier);
        const int    milliseconds = juce::roundToInt(multiplier * legacyMillisecondsPerSpace * legacySpacesPerSpace);
        const int    semitones    = juce::roundToInt(multiplier * legacySemitonesPerSpace * legacySpacesPerSpace);

        tree.setProperty(axis.milliseconds, juce::jlimit(ArrowInfo::minimumMillisecondsPerSpace, ArrowInfo::maximumMillisecondsPerSpace, milliseconds), nullptr);
        tree.setProperty(axis.semitones,    juce::jlimit(ArrowInfo::minimumSemitonesPerSpace,    ArrowInfo::maximumSemitonesPerSpace,    semitones),    nullptr);
        tree.removeProperty(axis.multiplier, nullptr);
    }

    if (tree.hasProperty(ValueTreeIdentifiers::GraphGridMultiplier)) {
        const double legacyGridMultiplier = tree.getProperty(ValueTreeIdentifiers::GraphGridMultiplier);

        tree.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, juce::jmax(smallestGridMultiplier, legacyGridMultiplier / legacySpacesPerSpace), nullptr);
    }

    for (juce::ValueTree child : tree) {
        convertLegacySpaces(child);
    }
}

void PluginDocument::restore(const juce::ValueTree& savedTree)
{
    const int savedSchemaVersion = savedTree.getProperty(ValueTreeIdentifiers::SchemaVersion, 0);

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
        restoredPresets        = restoredTree.getChildWithName(ArsNovaUI::InterfaceIdentifiers::ColourPresets);
        restoredCanvasSettings = restoredTree.getChildWithName(ValueTreeIdentifiers::CanvasSettings);
        restoredPatch          = restoredTree.getChildWithName(ValueTreeIdentifiers::Patch);
        restoredLibraries      = restoredTree.getChildWithName(ValueTreeIdentifiers::OrnamentLibraries);
    }

    graphState.replaceState(restoredNodeMap, restoredTraversalMap);
    traversalRuleState.replaceState(restoredRules, restoredFolders);
    ornamentLibraries.replaceState(restoredLibraries);

    traversalRuleState.ensureDefaultRule();

    colourPresets.copyPropertiesAndChildrenFrom(restoredPresets, nullptr);

    if (restoredCanvasSettings.isValid()) {
        canvasSettings.copyPropertiesFrom(restoredCanvasSettings, nullptr);

        applySettingDefaults(canvasSettings);
    }
    else {
        applyNewPatchSettings(canvasSettings);
    }

    if (restoredPatch.isValid()) {
        patch.copyPropertiesFrom(restoredPatch, nullptr);
    }

    if (restoredLibraries.isValid()) {
        return;
    }

    publishedLibraries.rescan();

    for (const juce::ValueTree& library : publishedLibraries.libraries) {
        for (const juce::ValueTree& ornament : library) {
            const OrnamentProperties published(ornament);

            const juce::String ornamentUid = published.ornamentUid;

            if (graphState.nodeMap.getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, ornamentUid).isValid()) {
                ornamentLibraries.addPublished(library, ornament, nullptr);
            }
        }
    }
}

void PluginDocument::startUntitledPatch()
{
    const juce::File untitledPatch = claimUntitledPatch();

    const juce::String untitledName = untitledPatch.getFileNameWithoutExtension();
    const juce::String untitledPath = untitledPatch.getFullPathName();

    PatchProperties patchProperties(patch);

    traversalRuleState.ensureDefaultRule();

    patchFolder.createDirectory();

    patchProperties.patchName.setValue(untitledName, nullptr);
    patchProperties.patchFile.setValue(untitledPath, nullptr);

    applyNewPatchSettings(canvasSettings);
}

void PluginDocument::watchForChanges()
{
    for (juce::ValueTree* savedTree : { &graphState.nodeMap, &graphState.traversals.map, &traversalRuleState.rules, &traversalRuleState.folders,
                                        &colourPresets, &canvasSettings, &ornamentLibraries.libraries }) {
        unsavedChanges.watch(*savedTree);

        stateCopy.watch(*savedTree);
    }

    stateCopy.watch(patch);
}
