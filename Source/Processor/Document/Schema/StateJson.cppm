export module SequenceTree.Processor:StateJson;

import "Libraries/JuceProcessor.h";
import std;

/*
    StateJson converts the XML representation of a SequenceTree document to and from the JSON
    stored in patch files. Each object preserves the tree's type, properties and children.

    StateJson::read returns nothing for text that is not JSON or does not have that shape, and
    SequenceTreeAudioProcessor then tries the older binary format. A file nested deeply enough to
    overflow the stack is refused by JUCE itself: juce::JSON and juce::XmlDocument stop at 256
    levels.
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
