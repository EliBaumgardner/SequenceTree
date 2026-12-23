module SequenceTree.Processor;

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

    juce::var parsed;

    if (! text.startsWithChar('{') || juce::JSON::parse(text, parsed).failed()) {
        return nullptr;
    }

    return toElement(parsed);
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
