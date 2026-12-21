export module SequenceTree.Editor:TraversalFlagFormat;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import std;

/*
    TraversalFlagFormat converts between traversal identifiers and the text used by RootNode,
    TraversalFlagNode and ArrowTraversalGate. In a flag such as "+3b", the number names traversal
    3 and the letter selects its second instance. A plus sign starts that instance and a minus
    sign removes it.
*/

export class TraversalFlagFormat : public KitUI::NumberFormat
{
public:

    TraversalFlagFormat();

    [[nodiscard]] KitUI::InputRestrictions restrictions () const override;

    [[nodiscard]] juce::String text (const KitUI::ValueBinding& binding, KitUI::TextPurpose purpose) const override;

    [[nodiscard]] KitUI::ParsedValue parse(const KitUI::ValueBinding& binding, const juce::String& enteredText) const override;

    static std::vector<TraversalInfo::Key> parseKeys(const juce::String& text);
    static juce::String              describe (const TraversalInfo::Key& key);

    static const juce::String instanceLetters;
};
