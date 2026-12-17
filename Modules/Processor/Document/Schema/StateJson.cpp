module;

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string_view>

module SequenceTree.Processor;

import SequenceTree.Libraries;

juce::var StateJson::toVar(const juce::XmlElement& element)
{
    auto object     = std::make_unique<juce::DynamicObject>();
    auto properties = std::make_unique<juce::DynamicObject>();

    juce::Array<juce::var> children;

    for (int index = 0; index < element.getNumAttributes(); ++index) {
        properties->setProperty(element.getAttributeName(index), element.getAttributeValue(index));
    }

    for (const juce::XmlElement* child : element.getChildIterator()) {
        children.add(toVar(*child));
    }

    object->setProperty(typeKey, element.getTagName());
    object->setProperty(propertiesKey, juce::var(properties.release()));
    object->setProperty(childrenKey, children);

    return juce::var(object.release());
}

std::unique_ptr<juce::XmlElement> StateJson::read(const void* data, int sizeInBytes)
{
    const juce::String text = juce::String::createStringFromData(data, sizeInBytes).trimStart();

    const char* bytes = text.toRawUTF8();

    const std::size_t byteCount = std::strlen(bytes);

    juce::var parsed;

    if (! text.startsWithChar('{') || nestingDepth(bytes, byteCount) > maximumNestingDepth) {
        return nullptr;
    }

    if (! juce::JSON::parse(text, parsed).wasOk()) {
        return nullptr;
    }

    return toElement(parsed);
}

std::unique_ptr<juce::XmlElement> StateJson::readXmlFile(const juce::File& file)
{
    const juce::String text = file.loadFileAsString();

    const std::string bytes = text.toStdString();

    if (! xmlWithinLimits(bytes)) {
        return nullptr;
    }

    return juce::XmlDocument::parse(text);
}

bool StateJson::legacyXmlWithinLimits(const void* data, int sizeInBytes)
{
    constexpr int headerBytes = 8;

    const char* const bytes = static_cast<const char*>(data);

    if (sizeInBytes <= headerBytes) {
        return false;
    }

    const auto declared  = juce::ByteOrder::littleEndianInt(bytes + sizeof(juce::uint32));
    const auto available = static_cast<juce::uint32>(sizeInBytes - headerBytes);
    const auto length    = std::min(declared, available);

    const std::string_view xml(bytes + headerBytes, length);

    return xmlWithinLimits(xml);
}

bool StateJson::xmlWithinLimits(std::string_view xml)
{
    int depth = 0;

    for (auto start = xml.find('<'); start != xml.npos; start = xml.find('<', start + 1)) {
        const std::size_t end = tagEnd(xml, start);

        if (end == xml.size() || xml[start + 1] == '!') {
            return false;
        }

        if (xml[start + 1] == '/') {
            --depth;
        }
        else if (xml[start + 1] != '?') {
            if (depth >= maximumNestingDepth) {
                return false;
            }

            if (xml[end - 1] != '/') {
                ++depth;
            }
        }

        start = end;

        if (depth < 0) {
            return false;
        }
    }

    return depth == 0;
}

std::unique_ptr<juce::XmlElement> StateJson::toElement(const juce::var& value)
{
    const juce::String tagName = value.getProperty(typeKey, juce::var()).toString();

    const juce::var propertiesValue = value.getProperty(propertiesKey, juce::var());
    const juce::var children        = value.getProperty(childrenKey,   juce::var());

    const bool propertiesAreWrongType = ! propertiesValue.isVoid() && ! propertiesValue.isObject();
    const bool childrenAreWrongType   = ! children.isVoid()        && ! children.isArray();
    const bool tagIsInvalid           = ! juce::XmlElement::isValidXmlName(tagName);

    if (! value.isObject() || tagIsInvalid || propertiesAreWrongType || childrenAreWrongType) {
        return nullptr;
    }

    auto element = std::make_unique<juce::XmlElement>(tagName);

    if (! copyAttributes(propertiesValue, *element)) {
        return nullptr;
    }

    for (int index = 0; index < children.size(); ++index) {
        std::unique_ptr<juce::XmlElement> child = toElement(children[index]);

        if (child == nullptr) {
            return nullptr;
        }

        element->addChildElement(child.release());
    }

    return element;
}

bool StateJson::copyAttributes(const juce::var& propertiesValue, juce::XmlElement& element)
{
    if (const juce::DynamicObject* properties = propertiesValue.getDynamicObject()) {
        for (const juce::NamedValueSet::NamedValue& property : properties->getProperties()) {
            const juce::String attributeName = property.name.toString();

            if (! juce::XmlElement::isValidXmlName(attributeName)) {
                return false;
            }

            element.setAttribute(attributeName, property.value.toString());
        }
    }

    return true;
}

int StateJson::nestingDepth(const char* bytes, std::size_t byteCount)
{
    int depth   = 0;
    int deepest = 0;

    bool insideString = false;
    bool escaped      = false;

    for (std::size_t index = 0; index < byteCount; ++index) {
        const char character = bytes[index];

        if (escaped) {
            escaped = false;
        }
        else if (insideString && character == '\\') {
            escaped = true;
        }
        else if (character == '"') {
            insideString = ! insideString;
        }
        else if (! insideString && (character == '{' || character == '[')) {
            ++depth;
            deepest = std::max(deepest, depth);
        }
        else if (! insideString && (character == '}' || character == ']')) {
            --depth;
        }
    }

    return deepest;
}

std::size_t StateJson::tagEnd(std::string_view xml, std::size_t start)
{
    std::size_t end = start + 1;

    char quote = 0;

    for (; end < xml.size(); ++end) {
        const char character = xml[end];

        if (character == '<') {
            end = xml.size();

            break;
        }

        if (quote != 0) {
            if (character == quote) {
                quote = 0;
            }
        }
        else if (character == '"' || character == '\'') {
            quote = character;
        }
        else if (character == '>') {
            break;
        }
    }

    return end;
}
