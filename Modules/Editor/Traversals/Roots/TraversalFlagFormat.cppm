export module SequenceTree.Editor:TraversalFlagFormat;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Standard;

/*
    TraversalFlagFormat converts between traversal identifiers and the text used by RootNode,
    TraversalFlagNode and ArrowTraversalGate. In a flag such as "+3b", the number names traversal
    3 and the letter selects its second instance. A plus sign starts that instance and a minus
    sign removes it.
*/

export class TraversalFlagFormat : public ArsNovaUI::NumberFormat
{
public:

    TraversalFlagFormat();

    [[nodiscard]] ArsNovaUI::InputRestrictions restrictions () const override;

    [[nodiscard]] juce::String text (const ArsNovaUI::ValueBinding& binding, ArsNovaUI::TextPurpose purpose) const override;

    [[nodiscard]] ArsNovaUI::ParsedValue parse(const ArsNovaUI::ValueBinding& binding, const juce::String& enteredText) const override;

    static std::vector<TraversalInfo::Key> parseKeys(const juce::String& text);
    static juce::String              describe (const TraversalInfo::Key& key);

    static const juce::String instanceLetters;
};
