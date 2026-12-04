#pragma once

#include <ArsNovaUI/Editors/Formats/ValueFormat.h>
#include "Core/Model/TraversalInfo.h"

/*
    How a traversal is written as text. A traversal flag reads like "+3b": a sign that starts (+) or
    removes (-) the traversal, its number, and a letter for the instance (a for the first, b for the
    second). A list such as "1 2b, 3" names several. The flag, the root's box and the
    allowed-traversals list all read and write through it, so the format is the same everywhere.
*/

class TraversalFlagFormat : public ArsNovaUI::NumberFormat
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
