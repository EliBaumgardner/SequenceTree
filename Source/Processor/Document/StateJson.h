#pragma once

#include <juce_core/juce_core.h>

#include <cstddef>
#include <memory>

/*
    StateJson converts the XML representation of a SequenceTree document to and from the JSON
    stored in patch files. Each object preserves the tree's type, properties and children.

    StateJson::read rejects malformed or excessively nested input. SequenceTreeAudioProcessor can
    also check for the older binary format when the input is not JSON.
*/

class StateJson
{
public:

    static juce::var toVar(const juce::XmlElement& element);

    static std::unique_ptr<juce::XmlElement> read(const void* data, int sizeInBytes);

    static bool legacyXmlWithinLimits(const void* data, int sizeInBytes);

    static constexpr const char* patchExtension = ".sqtree";

    static constexpr int maximumNestingDepth = 256;

private:

    static std::unique_ptr<juce::XmlElement> toElement(const juce::var& value);

    static int nestingDepth(const char* bytes, std::size_t byteCount);

    static constexpr const char* typeKey       = "type";
    static constexpr const char* propertiesKey = "properties";
    static constexpr const char* childrenKey   = "children";
};
