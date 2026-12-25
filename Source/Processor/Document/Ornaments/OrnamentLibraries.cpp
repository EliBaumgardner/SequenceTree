module SequenceTree.Processor;

OrnamentLibraries::OrnamentLibraries()
{
    activeOrnamentUid.referTo(libraries, ValueTreeIdentifiers::ActiveOrnamentUid, nullptr);
}

void OrnamentLibraries::replaceState(const juce::ValueTree& restoredLibraries)
{
    libraries.removeAllChildren(JuceKit::Edit::untracked);

    libraries.copyPropertiesFrom(restoredLibraries, JuceKit::Edit::untracked);

    for (const juce::ValueTree& library : restoredLibraries) {
        libraries.appendChild(library.createCopy(), JuceKit::Edit::untracked);
    }
}

void OrnamentLibraries::addPublished(const juce::ValueTree& publishedLibrary, const juce::ValueTree& publishedOrnament, JuceKit::Edit edit)
{
    const LibraryProperties publishedInfo(publishedLibrary);

    const juce::String libraryUid = publishedInfo.libraryUid;

    juce::ValueTree library = libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid);

    std::vector<juce::ValueTree> takenOrnaments;

    if (publishedOrnament.isValid()) {
        takenOrnaments.push_back(publishedOrnament);
    }
    else {
        for (const juce::ValueTree& ornament : publishedLibrary) {
            takenOrnaments.push_back(ornament);
        }
    }

    if (library.isValid()) {
        library.copyPropertiesFrom(publishedLibrary, edit);
    }
    else {
        library = juce::ValueTree(ValueTreeIdentifiers::OrnamentLibrary);

        library.copyPropertiesFrom(publishedLibrary, JuceKit::Edit::untracked);

        libraries.appendChild(library, edit);
    }

    mergePublishedOrnaments(takenOrnaments, edit, library);
}

void OrnamentLibraries::removeLibrary(const juce::String& libraryUid, JuceKit::Edit edit)
{
    const juce::ValueTree library = libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid);

    libraries.removeChild(library, edit);
}

void OrnamentLibraries::removeOrnament(const juce::String& uid, JuceKit::Edit edit)
{
    const juce::ValueTree ornament = findOrnament(uid);
    juce::ValueTree       library  = ornament.getParent();

    library.removeChild(ornament, edit);
}

juce::ValueTree OrnamentLibraries::addLibrary(const juce::String& name, JuceKit::Edit edit)
{
    juce::ValueTree library {ValueTreeIdentifiers::OrnamentLibrary};

    LibraryProperties properties(library);

    const juce::String libraryUid = juce::Uuid().toString();

    properties.libraryUid .setValue(libraryUid, JuceKit::Edit::untracked);
    properties.libraryName.setValue(name,       JuceKit::Edit::untracked);

    libraries.appendChild(library, edit);

    return library;
}

juce::ValueTree OrnamentLibraries::addOrnament(juce::ValueTree library, JuceKit::Edit edit)
{
    juce::ValueTree ornament {ValueTreeIdentifiers::OrnamentData};
    juce::ValueTree figure   {ValueTreeIdentifiers::OrnamentFigure};

    if (! library.isValid()) {
        library = libraries.getChild(0);
    }

    if (! library.isValid()) {
        library = addLibrary("My Ornaments", edit);
    }

    const int ornamentNumber = library.getNumChildren() + 1;

    const juce::String ornamentUid  = juce::Uuid().toString();
    const juce::String ornamentName = "Ornament " + juce::String(ornamentNumber);

    OrnamentProperties properties(ornament);

    FigureProperties figureProperties(figure);

    properties.ornamentUid .setValue(ornamentUid,  JuceKit::Edit::untracked);
    properties.ornamentName.setValue(ornamentName, JuceKit::Edit::untracked);

    DocumentSchema::fillMissing(properties.symbol,           JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(properties.nextFigureNodeId, JuceKit::Edit::untracked);
    DocumentSchema::fillMissing(figureProperties.hostId,     JuceKit::Edit::untracked);

    ornament.appendChild(figure, JuceKit::Edit::untracked);

    library.appendChild(ornament, edit);

    return ornament;
}

juce::ValueTree OrnamentLibraries::duplicateOrnament(const juce::String& uid, JuceKit::Edit edit)
{
    const juce::ValueTree source    = findOrnament(uid);
    juce::ValueTree       library   = source.getParent();
    juce::ValueTree       duplicate = source.createCopy();

    const OrnamentProperties sourceProperties(source);

    OrnamentProperties duplicateProperties(duplicate);

    const juce::String sourceName   = sourceProperties.ornamentName;
    const juce::String copyName     = sourceName + " copy";
    const juce::String duplicateUid = juce::Uuid().toString();

    if (! source.isValid()) {
        return {};
    }

    duplicateProperties.ornamentUid .setValue(duplicateUid, JuceKit::Edit::untracked);
    duplicateProperties.ornamentName.setValue(copyName,     JuceKit::Edit::untracked);

    duplicate.removeChild(duplicate.getChildWithName(ValueTreeIdentifiers::PublishedOrnament), JuceKit::Edit::untracked);

    const int duplicateIndex = library.indexOf(source) + 1;

    library.addChild(duplicate, duplicateIndex, edit);

    return duplicate;
}

juce::ValueTree OrnamentLibraries::findOrnament(const juce::String& uid) const
{
    for (const juce::ValueTree& library : libraries) {
        const juce::ValueTree ornament = library.getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, uid);

        if (ornament.isValid()) {
            return ornament;
        }
    }

    return {};
}

void OrnamentLibraries::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& child)
{
    const juce::String storedActiveUid = activeOrnamentUid;

    juce::ValueTree addedOrnament = child;

    if (storedActiveUid.isNotEmpty()) {
        return;
    }

    if (child.getType() == ValueTreeIdentifiers::OrnamentLibrary) {
        addedOrnament = child.getChild(0);
    }

    if (addedOrnament.getType() != ValueTreeIdentifiers::OrnamentData) {
        return;
    }

    const OrnamentProperties added(addedOrnament);

    activeOrnamentUid.setValue(added.ornamentUid, JuceKit::Edit::untracked);
}

void OrnamentLibraries::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int)
{
    const juce::String storedActiveUid = activeOrnamentUid;

    juce::String activeUid;

    if (findOrnament(storedActiveUid).isValid()) {
        return;
    }

    for (const juce::ValueTree& library : libraries) {
        if (library.getNumChildren() > 0) {
            const OrnamentProperties firstOrnament(library.getChild(0));

            activeUid = firstOrnament.ornamentUid;

            break;
        }
    }

    activeOrnamentUid.setValue(activeUid, JuceKit::Edit::untracked);
}

void OrnamentLibraries::mergePublishedOrnaments(std::vector<juce::ValueTree>& takenOrnaments, JuceKit::Edit edit, juce::ValueTree& library)
{
    for (const juce::ValueTree& published : takenOrnaments) {
        const OrnamentProperties ornamentInfo(published);

        const juce::String ornamentUid = ornamentInfo.ornamentUid;

        juce::ValueTree ornament = findOrnament(ornamentUid);
        juce::ValueTree taken    = published.createCopy();
        juce::ValueTree record { ValueTreeIdentifiers::PublishedOrnament };

        const juce::ValueTree previousRecord = ornament.getChildWithName(ValueTreeIdentifiers::PublishedOrnament);

        const bool edited = ornament.isValid() && OrnamentFigure::statusOf(ornament) != OrnamentStatus::Published;

        record.copyPropertiesAndChildrenFrom(published, JuceKit::Edit::untracked);

        if (edited && ! previousRecord.isEquivalentTo(record)) {
            ornament.removeChild(previousRecord, edit);
            ornament.appendChild(record, edit);
        }

        if (edited) {
            continue;
        }

        taken.appendChild(record, JuceKit::Edit::untracked);

        if (! ornament.isValid()) {
            library.appendChild(taken, edit);
        }
        else if (! ornament.isEquivalentTo(taken)) {
            ornament.copyPropertiesAndChildrenFrom(taken, edit);
        }
    }
}
