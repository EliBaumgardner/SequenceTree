#include "OrnamentLibraries.h"
#include "OrnamentFigure.h"
#include "Processor/Document/Graph/ArrowBindingOps.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include "Core/Model/ArrowInfo.h"
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>

#include <vector>

OrnamentLibraries::OrnamentLibraries()
{
    activeOrnamentUid.referTo(libraries, ValueTreeIdentifiers::ActiveOrnamentUid, nullptr);

    libraries.addListener(this);
}

OrnamentLibraries::~OrnamentLibraries()
{
    libraries.removeListener(this);
}

void OrnamentLibraries::replaceState(const juce::ValueTree& restoredLibraries)
{
    libraries.removeAllChildren(nullptr);

    libraries.copyPropertiesFrom(restoredLibraries, nullptr);

    for (const juce::ValueTree& library : restoredLibraries) {
        libraries.appendChild(library.createCopy(), nullptr);
    }
}

void OrnamentLibraries::addPublished(const juce::ValueTree& publishedLibrary, const juce::ValueTree& publishedOrnament, juce::UndoManager* undoManager)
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
        library.copyPropertiesFrom(publishedLibrary, undoManager);
    }
    else {
        library = juce::ValueTree(ValueTreeIdentifiers::OrnamentLibrary);

        library.copyPropertiesFrom(publishedLibrary, nullptr);

        libraries.appendChild(library, undoManager);
    }

    mergePublishedOrnaments(takenOrnaments, undoManager, library);
}

void OrnamentLibraries::removeLibrary(const juce::String& libraryUid, juce::UndoManager* undoManager)
{
    const juce::ValueTree library = libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid);

    libraries.removeChild(library, undoManager);
}

void OrnamentLibraries::removeOrnament(const juce::String& uid, juce::UndoManager* undoManager)
{
    const juce::ValueTree ornament = findOrnament(uid);
    juce::ValueTree       library  = ornament.getParent();

    library.removeChild(ornament, undoManager);
}

juce::ValueTree OrnamentLibraries::addLibrary(const juce::String& name, juce::UndoManager* undoManager)
{
    juce::ValueTree library {ValueTreeIdentifiers::OrnamentLibrary};

    LibraryProperties properties(library);

    const juce::String libraryUid = juce::Uuid().toString();

    properties.libraryUid .setValue(libraryUid, nullptr);
    properties.libraryName.setValue(name,       nullptr);

    libraries.appendChild(library, undoManager);

    return library;
}

juce::ValueTree OrnamentLibraries::addOrnament(juce::ValueTree library, juce::UndoManager* undoManager)
{
    juce::ValueTree ornament {ValueTreeIdentifiers::OrnamentData};
    juce::ValueTree figure   {ValueTreeIdentifiers::OrnamentFigure};

    if (! library.isValid()) {
        library = libraries.getChild(0);
    }

    if (! library.isValid()) {
        library = addLibrary("My Ornaments", undoManager);
    }

    const int ornamentNumber = library.getNumChildren() + 1;

    const juce::String ornamentUid  = juce::Uuid().toString();
    const juce::String ornamentName = "Ornament " + juce::String(ornamentNumber);

    OrnamentProperties properties(ornament);

    juce::CachedValue<int> hostId(figure, ValueTreeIdentifiers::OrnamentHostId, nullptr, OrnamentFigure::noHostId);

    properties.ornamentUid     .setValue(ornamentUid,                           nullptr);
    properties.ornamentName    .setValue(ornamentName,                          nullptr);
    properties.symbol          .setValue({},                                    nullptr);
    properties.nextFigureNodeId.setValue(OrnamentProperties::firstFigureNodeId, nullptr);
    hostId                     .setValue(OrnamentFigure::noHostId,              nullptr);

    ornament.appendChild(figure, nullptr);

    library.appendChild(ornament, undoManager);

    return ornament;
}

juce::ValueTree OrnamentLibraries::duplicateOrnament(const juce::String& uid, juce::UndoManager* undoManager)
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

    duplicateProperties.ornamentUid .setValue(duplicateUid, nullptr);
    duplicateProperties.ornamentName.setValue(copyName,     nullptr);

    duplicate.removeChild(duplicate.getChildWithName(ValueTreeIdentifiers::PublishedOrnament), nullptr);

    const int duplicateIndex = library.indexOf(source) + 1;

    library.addChild(duplicate, duplicateIndex, undoManager);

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

    activeOrnamentUid.setValue(added.ornamentUid, nullptr);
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

    activeOrnamentUid.setValue(activeUid, nullptr);
}

void OrnamentLibraries::mergePublishedOrnaments(std::vector<juce::ValueTree>& takenOrnaments, juce::UndoManager* undoManager, juce::ValueTree& library)
{
    for (const juce::ValueTree& published : takenOrnaments) {
        const OrnamentProperties ornamentInfo(published);

        const juce::String ornamentUid = ornamentInfo.ornamentUid;

        juce::ValueTree ornament = findOrnament(ornamentUid);
        juce::ValueTree taken    = published.createCopy();
        juce::ValueTree record { ValueTreeIdentifiers::PublishedOrnament };

        const juce::ValueTree previousRecord = ornament.getChildWithName(ValueTreeIdentifiers::PublishedOrnament);

        const bool edited = ornament.isValid() && OrnamentFigure::statusOf(ornament) != OrnamentStatus::Published;

        record.copyPropertiesAndChildrenFrom(published, nullptr);

        if (edited && ! previousRecord.isEquivalentTo(record)) {
            ornament.removeChild(previousRecord, undoManager);
            ornament.appendChild(record, undoManager);
        }

        if (edited) {
            continue;
        }

        taken.appendChild(record, nullptr);

        if (! ornament.isValid()) {
            library.appendChild(taken, undoManager);
        }
        else if (! ornament.isEquivalentTo(taken)) {
            ornament.copyPropertiesAndChildrenFrom(taken, undoManager);
        }
    }
}
