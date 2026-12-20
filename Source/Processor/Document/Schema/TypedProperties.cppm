export module SequenceTree.Processor:TypedProperties;

import "Libraries/JuceProcessor.h";
import std;

/*
    The property types in this header give the document, editor and playback model a common
    interpretation of saved values. Each field has a type and a default. Writing a field changes
    the underlying juce::ValueTree directly.

    NodeProperties describes a node's values. NodePropertyTable identifies which values affect
    playback and which settings a new child inherits from its parent.
*/

export struct NodeProperties
{
    explicit NodeProperties(juce::ValueTree node);

    static constexpr int noEncapsulatorId = -1;

    juce::CachedValue<int>          rootNodeId;
    juce::CachedValue<int>          encapsulatorId;
    juce::CachedValue<int>          encapsulatorLabel;
    juce::CachedValue<int>          countLimit;
    juce::CachedValue<int>          triggerLimit;
    juce::CachedValue<int>          loopLimit;
    juce::CachedValue<int>          switchCountLimit;
    juce::CachedValue<int>          subLoopCountLimit;
    juce::CachedValue<int>          repeatValue;
    juce::CachedValue<int>          probability;
    juce::CachedValue<int>          modAmount;
    juce::CachedValue<int>          radius;
    juce::CachedValue<int>          traversalFlagValue;
    juce::CachedValue<int>          traversalInstance;
    juce::CachedValue<juce::String> nodeColour;
    juce::CachedValue<juce::String> ornamentUid;
};

export class NodePropertyTable
{
public:

    struct Row
    {
        const juce::Identifier& identifier;

        int initialValue = 0;

        bool isSetOnCreation    = false;
        bool isInheritedByChild = false;
    };

    static bool isAudioProperty(const juce::Identifier& identifier);

    static constexpr int defaultSwitchCountLimit  {1};
    static constexpr int defaultNodeCountLimit    {1};
    static constexpr int defaultTriggerLimit      {0};
    static constexpr int defaultSubLoopCountLimit {1};
    static constexpr int defaultRootLoopLimit     {0};

    static constexpr int defaultRepeatValue       {1};
    static constexpr int defaultProbability       {100};
    static constexpr int defaultModAmount         {0};

    static constexpr int defaultMidiChannel       {1};

    static constexpr int rowCount = 12;

    static const Row rows[rowCount];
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

    juce::CachedValue<int>    arrowType;
    juce::CachedValue<int>    xBinding;
    juce::CachedValue<int>    yBinding;
    juce::CachedValue<int>    xMillisecondsPerSpace;
    juce::CachedValue<int>    yMillisecondsPerSpace;
    juce::CachedValue<int>    xSemitonesPerSpace;
    juce::CachedValue<int>    ySemitonesPerSpace;
    juce::CachedValue<bool>   isSynced;
    juce::CachedValue<int>    durationOverride;
    juce::CachedValue<double> durationRatio;
    juce::CachedValue<int>    pitchOffset;
    juce::CachedValue<int>    countLimit;
};

export struct TraversalProperties
{
    explicit TraversalProperties(juce::ValueTree traversal);

    juce::CachedValue<int>          traversalId;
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

export struct RuleProperties
{
    explicit RuleProperties(juce::ValueTree rule);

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

    static constexpr int firstFigureNodeId = 1;
    static constexpr int unlistedIndex     = std::numeric_limits<int>::max();

    juce::CachedValue<juce::String> ornamentUid;
    juce::CachedValue<juce::String> ornamentName;
    juce::CachedValue<juce::String> symbol;
    juce::CachedValue<int>          nextFigureNodeId;
    juce::CachedValue<int>          listIndex;
};

export struct FigureNoteProperties
{
    explicit FigureNoteProperties(juce::ValueTree figureNote);

    juce::CachedValue<int> offset;
    juce::CachedValue<int> velocity;
};

export struct PatchProperties
{
    explicit PatchProperties(juce::ValueTree patch);

    juce::CachedValue<juce::String> patchName;
    juce::CachedValue<juce::String> patchFile;
};

export struct CanvasSettingsProperties
{
    explicit CanvasSettingsProperties(juce::ValueTree canvasSettings);

    juce::CachedValue<double> graphGridMultiplier;
    juce::CachedValue<double> ornamentGridMultiplier;
    juce::CachedValue<int>    arrowXBinding;
    juce::CachedValue<int>    arrowYBinding;
    juce::CachedValue<int>    arrowXMillisecondsPerSpace;
    juce::CachedValue<int>    arrowYMillisecondsPerSpace;
    juce::CachedValue<int>    arrowXSemitonesPerSpace;
    juce::CachedValue<int>    arrowYSemitonesPerSpace;
    juce::CachedValue<int>    arrowXTarget;
    juce::CachedValue<int>    arrowYTarget;

    static constexpr double defaultGraphGridMultiplier    = 1.0;
    static constexpr double defaultOrnamentGridMultiplier = 1.0;
    static constexpr double minimumGridMultiplier         = 1.0;
    static constexpr double maximumGridMultiplier         = 4.0;
};
