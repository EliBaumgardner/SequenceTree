module SequenceTree.Processor;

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
            tree.removeProperty(axis.multiplier, JuceKit::Edit::untracked);

            continue;
        }

        if (! tree.hasProperty(axis.binding) && ! tree.hasProperty(axis.multiplier)) {
            continue;
        }

        const double multiplier = tree.getProperty(axis.multiplier, legacyDefaultMultiplier);

        const int milliseconds = juce::roundToInt(multiplier * legacyMillisecondsPerSpace * legacySpacesPerSpace);
        const int semitones    = juce::roundToInt(multiplier * legacySemitonesPerSpace * legacySpacesPerSpace);

        const int keptMilliseconds = juce::jlimit(ArrowInfo::minimumMillisecondsPerSpace, ArrowInfo::maximumMillisecondsPerSpace, milliseconds);
        const int keptSemitones    = juce::jlimit(ArrowInfo::minimumSemitonesPerSpace,    ArrowInfo::maximumSemitonesPerSpace,    semitones);

        tree.setProperty(axis.milliseconds, keptMilliseconds, JuceKit::Edit::untracked);
        tree.setProperty(axis.semitones,    keptSemitones,    JuceKit::Edit::untracked);
        tree.removeProperty(axis.multiplier, JuceKit::Edit::untracked);
    }
}

void convertLegacySpaces(juce::ValueTree tree)
{
    convertLegacyArrowAxes(tree);

    if (tree.hasProperty(ValueTreeIdentifiers::GraphGridMultiplier)) {
        const double legacyGridMultiplier = tree.getProperty(ValueTreeIdentifiers::GraphGridMultiplier);
        const double spacedGridMultiplier = legacyGridMultiplier / legacySpacesPerSpace;
        const double gridMultiplier       = juce::jmax(smallestGridMultiplier, spacedGridMultiplier);

        tree.setProperty(ValueTreeIdentifiers::GraphGridMultiplier, gridMultiplier, JuceKit::Edit::untracked);
    }

    for (const juce::ValueTree& child : tree) {
        convertLegacySpaces(child);
    }
}
