#pragma once

#include <juce_core/juce_core.h>

#include <cstddef>
#include <memory>

/*
    The conversion between the plugin's saved state and JSON text. The state is written through its
    XML form, so every value keeps exactly the text it had, as nested objects each with a type,
    properties and children. Reading refuses text that is not JSON (which includes the binary form
    older versions saved, so the caller falls back to reading that), text nested too deeply to parse
    safely, and malformed objects.

    The processor uses it to save and load its state and patch files.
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
