module SequenceTree.Processor;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

juce::File PluginDocument::musicFolder        = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
juce::File PluginDocument::applicationSupport = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support");

juce::CriticalSection PluginDocument::claimLock;

std::map<const PluginDocument*, juce::File> PluginDocument::destinations;

PluginDocument::PluginDocument()
{
    patch.addListener(this);

    recentPatches.listFile = applicationSupport.getChildFile(JucePlugin_Name).getChildFile("Recent Patches.txt");

    startUntitledPatch();

    publishedLibraries.load(userFolder.getChildFile("Ornament Libraries"));
    publishedLibraries.importLegacyLibraries(applicationSupport.getChildFile(JucePlugin_Name).getChildFile("Ornament Libraries"));

    watchForChanges();
}

PluginDocument::~PluginDocument()
{
    patch.removeListener(this);
    patch.removeListener(&stateCopy);

    for (juce::ValueTree& tree : savedTrees) {
        tree.removeListener(&stateCopy);
        tree.removeListener(&unsavedChanges);
    }

    const juce::ScopedLock lock(claimLock);

    destinations.erase(this);
}

juce::ValueTree PluginDocument::createState(const juce::ValueTree& parameters) const
{
    juce::ValueTree state(ValueTreeIdentifiers::PluginState);

    state.addChild(graphState.nodeMap         .createCopy(),  1, nullptr);
    state.addChild(graphState.traversals.map  .createCopy(), -1, nullptr);

    state.addChild(traversalRuleState.rules   .createCopy(), -1, nullptr);
    state.addChild(traversalRuleState.folders .createCopy(), -1, nullptr);

    state.addChild(colourPresets              .createCopy(), -1, nullptr);
    state.addChild(canvasSettings             .createCopy(), -1, nullptr);

    state.addChild(ornamentLibraries.libraries.createCopy(), -1, nullptr);
    state.addChild(parameters,                               -1, nullptr);
    state.addChild(patch                      .createCopy(), -1, nullptr);

    state.setProperty(ValueTreeIdentifiers::SchemaVersion, schemaVersion, nullptr);

    return state;
}

juce::File PluginDocument::claimUntitledPatch() const
{
    const juce::String untitledName = "Untitled";
    int untitledNumber = 1;

    juce::File untitledPatch = patchFolder.getChildFile(untitledName).withFileExtension(StateJson::patchExtension);

    const juce::ScopedLock lock(claimLock);

    const auto taken = [this, &untitledPatch](const auto& destination) {
        return destination.first != this && destination.second == untitledPatch;
    };

    while (untitledPatch.exists() || std::ranges::any_of(destinations, taken)) {
        ++untitledNumber;

        const juce::String numberedName = untitledName + " (" + juce::String(untitledNumber) + ")";
        untitledPatch = patchFolder.getChildFile(numberedName).withFileExtension(StateJson::patchExtension);
    }

    destinations[this] = untitledPatch;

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

static void clampGridMultipliers(const juce::ValueTree& canvasSettings)
{
    CanvasSettingsProperties settings(canvasSettings);

    for (juce::CachedValue<double>* multiplier : { &settings.graphGridMultiplier, &settings.ornamentGridMultiplier }) {
        const double stored  = multiplier->get();
        double       clamped = CanvasSettingsProperties::minimumGridMultiplier;

        if (std::isfinite(stored)) {
            clamped = std::clamp(stored, CanvasSettingsProperties::minimumGridMultiplier, CanvasSettingsProperties::maximumGridMultiplier);
        }

        if (clamped != stored) {
            multiplier->setValue(clamped, nullptr);
        }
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

constexpr double legacySpacesPerSpace   = 2.0;
constexpr double smallestGridMultiplier = 1.0;

static void convertLegacyArrowAxes(juce::ValueTree& tree)
{
    constexpr double legacyMillisecondsPerSpace = 250.0;
    constexpr double legacySemitonesPerSpace    = 1.0;
    constexpr double legacyDefaultMultiplier    = 1.0;

    const LegacyArrowAxis axes[] {
        { ValueTreeIdentifiers::ArrowXBinding, ValueTreeIdentifiers::LegacyArrowXMultiplier, ValueTreeIdentifiers::ArrowXMillisecondsPerSpace, ValueTreeIdentifiers::ArrowXSemitonesPerSpace },
        { ValueTreeIdentifiers::ArrowYBinding, ValueTreeIdentifiers::LegacyArrowYMultiplier, ValueTreeIdentifiers::ArrowYMillisecondsPerSpace, ValueTreeIdentifiers::ArrowYSemitonesPerSpace }
    };

    const bool isCanvasSettings = tree.hasType(ValueTreeIdentifiers::CanvasSettings);

    for (const LegacyArrowAxis& axis : axes) {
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

        const int keptMilliseconds = juce::jlimit(ArrowInfo::minimumMillisecondsPerSpace, ArrowInfo::maximumMillisecondsPerSpace, milliseconds);
        const int keptSemitones    = juce::jlimit(ArrowInfo::minimumSemitonesPerSpace,    ArrowInfo::maximumSemitonesPerSpace,    semitones);

        tree.setProperty(axis.milliseconds, keptMilliseconds, nullptr);
        tree.setProperty(axis.semitones,    keptSemitones,    nullptr);
        tree.removeProperty(axis.multiplier, nullptr);
    }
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
    convertLegacyArrowAxes(tree);

    if (tree.hasProperty(ValueTreeIdentifiers::GraphGridMultiplier)) {
        const double legacyGridMultiplier = tree.getProperty(ValueTreeIdentifiers::GraphGridMultiplier);
        const double spacedGridMultiplier = legacyGridMultiplier / legacySpacesPerSpace;
        const double gridMultiplier       = juce::jmax(smallestGridMultiplier, spacedGridMultiplier);

        tree.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, gridMultiplier, nullptr);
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

    workspaceSync.beginDocumentReplace();

    graphState.replaceState(restoredNodeMap, restoredTraversalMap);
    traversalRuleState.replaceState(restoredRules, restoredFolders);
    ornamentLibraries.replaceState(restoredLibraries);

    traversalRuleState.ensureDefaultRule();

    colourPresets.copyPropertiesAndChildrenFrom(restoredPresets, nullptr);

    if (restoredCanvasSettings.isValid()) {
        canvasSettings.copyPropertiesFrom(restoredCanvasSettings, nullptr);

        applySettingDefaults(canvasSettings);
        clampGridMultipliers(canvasSettings);
    }
    else {
        applyNewPatchSettings(canvasSettings);
    }

    restorePatchFile(restoredPatch);

    workspaceSync.endDocumentReplace();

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

void PluginDocument::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (property != ValueTreeIdentifiers::PatchFile) {
        return;
    }

    const juce::String path = tree.getProperty(property).toString();

    const juce::ScopedLock lock(claimLock);

    destinations[this] = juce::File(path);
}

void PluginDocument::restorePatchFile(const juce::ValueTree& restoredPatch)
{
    const juce::String path = restoredPatch.getProperty(ValueTreeIdentifiers::PatchFile).toString();

    juce::File destination;

    if (juce::File::isAbsolutePath(path)) {
        destination = juce::File(path);
    }

    const juce::ScopedLock lock(claimLock);

    const auto taken = [this, &destination](const auto& entry) {
        return entry.first != this && entry.second == destination;
    };

    if (destination.getParentDirectory() != patchFolder || !destination.hasFileExtension(StateJson::patchExtension)
        || destination.isSymbolicLink() || patchFolder.isSymbolicLink() || std::ranges::any_of(destinations, taken)) {
        destination = claimUntitledPatch();
    }

    const auto name = destination.getFileNameWithoutExtension();
    const auto file = destination.getFullPathName();

    PatchProperties properties(patch);

    properties.patchFile.setValue(file, nullptr);
    properties.patchName.setValue(name, nullptr);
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
    for (juce::ValueTree& tree : savedTrees) {
        tree.addListener(&unsavedChanges);
        tree.addListener(&stateCopy);
    }

    patch.addListener(&stateCopy);
}
