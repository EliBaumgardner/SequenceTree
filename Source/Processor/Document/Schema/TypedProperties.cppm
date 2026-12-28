export module SequenceTree.Processor:TypedProperties;

import "JuceKit/JuceProcessor.h";
import std;

/*
    The property types in TypedProperties give the editor and processor a common way to read and
    change the patch. Each setting has a type and a fallback for older patches. Callers can still
    distinguish a missing value from a saved one, even when the user explicitly saved the default.
*/

export struct StateProperties
{
    explicit StateProperties(juce::ValueTree state);

    juce::CachedValue<int>          schemaVersion;
    juce::CachedValue<bool>         editedSinceSave;
    juce::CachedValue<juce::String> patchFile;
};

export struct NodeProperties
{
    explicit NodeProperties(juce::ValueTree node);

    juce::CachedValue<int> rootNodeId;

    juce::CachedValue<int> encapsulatorId;
    juce::CachedValue<int> encapsulatorLabel;

    juce::CachedValue<int> countLimit;
    juce::CachedValue<int> triggerLimit;
    juce::CachedValue<int> loopLimit;
    juce::CachedValue<int> switchCountLimit;
    juce::CachedValue<int> subLoopCountLimit;

    juce::CachedValue<int> repeatValue;
    juce::CachedValue<int> probability;
    juce::CachedValue<int> modAmount;

    juce::CachedValue<int> traversalFlagValue;
    juce::CachedValue<int> traversalInstance;

    juce::CachedValue<int>          radius;
    juce::CachedValue<juce::String> nodeColour;
    juce::CachedValue<juce::String> ornamentUid;
};

export struct NoteProperties
{
    explicit NoteProperties(juce::ValueTree note);

    juce::CachedValue<int> midiPitch;
    juce::CachedValue<int> midiVelocity;
    juce::CachedValue<int> midiDuration;
    juce::CachedValue<int> midiChannel;
};

export struct ArrowProperties
{
    explicit ArrowProperties(juce::ValueTree arrow);

    juce::CachedValue<int> type;

    juce::CachedValue<int> xBinding;
    juce::CachedValue<int> yBinding;

    juce::CachedValue<int> xMillisecondsPerSpace;
    juce::CachedValue<int> yMillisecondsPerSpace;

    juce::CachedValue<int> xSemitonesPerSpace;
    juce::CachedValue<int> ySemitonesPerSpace;

    juce::CachedValue<bool>   isSynced;
    juce::CachedValue<int>    durationOverride;
    juce::CachedValue<double> durationRatio;

    juce::CachedValue<int> pitchOffset;
    juce::CachedValue<int> countLimit;
};

export struct CanvasSettingsProperties
{
    explicit CanvasSettingsProperties(juce::ValueTree canvasSettings);

    juce::CachedValue<double> graphGridMultiplier;
    juce::CachedValue<double> ornamentGridMultiplier;

    juce::CachedValue<int> xBinding;
    juce::CachedValue<int> yBinding;

    juce::CachedValue<int> xMillisecondsPerSpace;
    juce::CachedValue<int> yMillisecondsPerSpace;

    juce::CachedValue<int> xSemitonesPerSpace;
    juce::CachedValue<int> ySemitonesPerSpace;

    juce::CachedValue<int> xTarget;
    juce::CachedValue<int> yTarget;

    static constexpr double minimumGridMultiplier = 1.0;
    static constexpr double defaultGridMultiplier = 1.0;
    static constexpr double maximumGridMultiplier = 4.0;
};

export struct TraversalProperties
{
    explicit TraversalProperties(juce::ValueTree traversal);

    juce::CachedValue<int> traversalId;

    juce::CachedValue<double>       tempoMultiplier;
    juce::CachedValue<juce::String> colour;
    juce::CachedValue<int>          channel;
    juce::CachedValue<int>          transpose;
    juce::CachedValue<double>       velocity;
};

export struct TraversalReferenceProperties
{
    explicit TraversalReferenceProperties(juce::ValueTree reference);

    juce::CachedValue<int> traversalId;
    juce::CachedValue<int> traversalInstance;
};

export struct RuleListProperties
{
    explicit RuleListProperties(juce::ValueTree rules);

    juce::CachedValue<int> activeRuleId;
};

export struct RuleProperties
{
    explicit RuleProperties(juce::ValueTree rule);

    juce::CachedValue<int>          id;
    juce::CachedValue<juce::String> ruleName;
    juce::CachedValue<juce::String> ruleSource;
    juce::CachedValue<int>          folderId;
};

export struct FolderProperties
{
    explicit FolderProperties(juce::ValueTree folder);

    juce::CachedValue<int>          folderId;
    juce::CachedValue<juce::String> folderName;
    juce::CachedValue<int>          parentFolderId;
};

export struct LibraryProperties
{
    explicit LibraryProperties(juce::ValueTree library);

    juce::CachedValue<juce::String> libraryUid;
    juce::CachedValue<juce::String> libraryName;
};

export struct OrnamentProperties
{
    explicit OrnamentProperties(juce::ValueTree ornament);

    juce::CachedValue<juce::String> ornamentUid;
    juce::CachedValue<juce::String> ornamentName;
    juce::CachedValue<juce::String> symbol;
    juce::CachedValue<int>          nextFigureNodeId;
    juce::CachedValue<int>          listIndex;
};

export struct FigureProperties
{
    explicit FigureProperties(juce::ValueTree figure);

    juce::CachedValue<int> hostId;
};

export struct FigureNoteProperties
{
    explicit FigureNoteProperties(juce::ValueTree figureNote);

    juce::CachedValue<int> offset;
    juce::CachedValue<int> velocity;
};
