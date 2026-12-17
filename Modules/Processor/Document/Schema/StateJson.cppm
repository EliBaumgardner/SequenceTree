module;

#include <cstddef>
#include <memory>
#include <string_view>

export module SequenceTree.Processor:StateJson;

import SequenceTree.Libraries;

/*
    StateJson converts the XML representation of a SequenceTree document to and from the JSON
    stored in patch files. Each object preserves the tree's type, properties and children.

    StateJson::read rejects malformed or excessively nested input. SequenceTreeAudioProcessor can
    also check for the older binary format when the input is not JSON. StateJson::readXmlFile
    applies the same nesting limit to an XML file before juce::XmlDocument parses it, so a
    deeply nested ornament library file read by PublishedLibraries is skipped instead of
    overflowing the stack.
*/

export class StateJson
{
public:

    static juce::var toVar(const juce::XmlElement& element);

    static std::unique_ptr<juce::XmlElement> read       (const void* data, int sizeInBytes);
    static std::unique_ptr<juce::XmlElement> readXmlFile(const juce::File& file);

    static bool legacyXmlWithinLimits(const void* data, int sizeInBytes);
    static bool xmlWithinLimits      (std::string_view xml);

    static constexpr const char* patchExtension = ".sqtree";

    static constexpr int maximumNestingDepth = 256;

private:

    static std::unique_ptr<juce::XmlElement> toElement(const juce::var& value);

    static bool copyAttributes(const juce::var& propertiesValue, juce::XmlElement& element);

    static int nestingDepth(const char* bytes, std::size_t byteCount);

    static std::size_t tagEnd(std::string_view xml, std::size_t start);

    static constexpr const char* typeKey       = "type";
    static constexpr const char* propertiesKey = "properties";
    static constexpr const char* childrenKey   = "children";
};
