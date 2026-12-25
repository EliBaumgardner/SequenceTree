export module SequenceTree.Editor:TraversalFlagFormat;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

/*
    TraversalFlagFormat reads and writes the voice names used by roots and flags. A root lists the
    voices it starts. A flag adds a sign to specify the action, so +3b starts voice 3b and -3b
    stops it. Omitting the sign clears the instruction.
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
