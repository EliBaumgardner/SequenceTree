export module SequenceTree.Processor:StateJson;

import "JuceKit/JuceProcessor.h";
import std;

/*
    StateJson converts the patch's tree of saved settings to and from the JSON used in a .sqtree
    file. Storing children in an ordered array preserves the sequence of nodes even when many
    children have the same type.
*/

export class StateJson
{
public:

    static juce::var toVar(const juce::XmlElement& element);

    static std::unique_ptr<juce::XmlElement> read(const void* data, int sizeInBytes);

    static constexpr const char* patchExtension = ".sqtree";

private:

    static std::unique_ptr<juce::XmlElement> toElement(const juce::var& value);

    static bool copyAttributes(const juce::var& propertiesValue, juce::XmlElement& element);

    static constexpr const char* typeKey       = "type";
    static constexpr const char* propertiesKey = "properties";
    static constexpr const char* childrenKey   = "children";
};
