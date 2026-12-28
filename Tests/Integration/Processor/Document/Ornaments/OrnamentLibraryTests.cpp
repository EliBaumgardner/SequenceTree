import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("an ornament is a draft until published, publishing writes it to its library on disk, and an edit leaves changes to publish", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    OrnamentLibraries libraries;

    PublishedLibraries published;

    published.load(temporary.folder);

    juce::ValueTree hostOnly    = libraries.addOrnament({}, JuceKit::Edit::untracked);
    juce::ValueTree withoutHost = libraries.addOrnament({}, JuceKit::Edit::untracked);

    OrnamentFigure::addNode(hostOnly,    std::nullopt, { 0, 0 }, JuceKit::Edit::untracked);
    OrnamentFigure::addNode(withoutHost, std::nullopt, { 0, 0 }, JuceKit::Edit::untracked);

    OrnamentFigure::toggleHost(hostOnly, hostOnly.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id), JuceKit::Edit::untracked);

    CHECK(libraries.libraries.getNumChildren() == 1);
    CHECK(! OrnamentFigure::isComplete(hostOnly));
    CHECK(! OrnamentFigure::isComplete(withoutHost));
    CHECK(! published.publish(hostOnly));

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const juce::String uid = ornament.getProperty(ValueTreeIdentifiers::OrnamentUid);

    const int noteId = figure.getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int hostId = figure.getChild(1).getProperty(JuceKit::CanvasIdentifiers::Id);

    REQUIRE(OrnamentFigure::isComplete(ornament));

    CHECK(OrnamentFigure::statusOf(ornament) == OrnamentStatus::Draft);

    REQUIRE(published.publish(ornament));

    CHECK(OrnamentFigure::statusOf(ornament) == OrnamentStatus::Published);

    {
        PublishedLibraries reloaded;

        reloaded.load(temporary.folder);

        REQUIRE(reloaded.libraries.getNumChildren() == 1);

        const juce::ValueTree stored = reloaded.libraries.getChild(0).getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, uid);

        REQUIRE(stored.isValid());

        CHECK(stored.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).isEquivalentTo(figure));
        CHECK(! stored.getChildWithName(ValueTreeIdentifiers::PublishedOrnament).isValid());
    }

    ornament.setProperty(ValueTreeIdentifiers::OrnamentName, "Renamed", nullptr);

    CHECK(OrnamentFigure::statusOf(ornament) == OrnamentStatus::ChangesPending);

    OrnamentFigure::removeNode(ornament, hostId, JuceKit::Edit::untracked);

    CHECK(! OrnamentFigure::isComplete(ornament));
    CHECK(! published.publish(ornament));

    const juce::ValueTree storedAfterRefusal = published.libraries.getChild(0).getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, uid);
    const juce::ValueTree newHost            = OrnamentFigure::addNode(ornament, noteId, { 100, 0 }, JuceKit::Edit::untracked);

    CHECK(OrnamentFigure::steps(storedAfterRefusal.getChildWithName(ValueTreeIdentifiers::OrnamentFigure)).size() == 2);

    OrnamentFigure::toggleHost(ornament, newHost.getProperty(JuceKit::CanvasIdentifiers::Id), JuceKit::Edit::untracked);

    REQUIRE(published.publish(ornament));

    CHECK(OrnamentFigure::statusOf(ornament) == OrnamentStatus::Published);
    CHECK(published.libraries.getChild(0).getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, uid).getProperty(ValueTreeIdentifiers::OrnamentName).toString() == "Renamed");
}

TEST_CASE("another patch sees a published change only when it adds the library again, which keeps the ornaments that patch edited", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries firstPublished;
    PublishedLibraries secondPublished;

    OrnamentLibraries firstPatch;
    OrnamentLibraries secondPatch;

    const juce::RelativeTime laterSave = juce::RelativeTime::seconds(2.0);

    firstPublished.load(temporary.folder);
    secondPublished.load(temporary.folder);

    const juce::ValueTree library = firstPatch.addLibrary("Graces", JuceKit::Edit::untracked);

    const juce::String libraryUid = library.getProperty(ValueTreeIdentifiers::LibraryUid);

    juce::ValueTree lower = buildLowerGrace(firstPatch, library);
    juce::ValueTree upper = buildLowerGrace(firstPatch, library);

    const juce::String lowerUid = lower.getProperty(ValueTreeIdentifiers::OrnamentUid);
    const juce::String upperUid = upper.getProperty(ValueTreeIdentifiers::OrnamentUid);

    REQUIRE(firstPublished.publish(lower));
    REQUIRE(firstPublished.publish(upper));

    secondPublished.rescan();

    REQUIRE(secondPublished.libraries.getNumChildren() == 1);

    secondPatch.addPublished(secondPublished.libraries.getChild(0), {}, JuceKit::Edit::untracked);

    juce::ValueTree secondLower = secondPatch.findOrnament(lowerUid);
    juce::ValueTree secondUpper = secondPatch.findOrnament(upperUid);

    REQUIRE(secondLower.isValid());
    REQUIRE(secondUpper.isValid());

    CHECK(OrnamentFigure::statusOf(secondLower) == OrnamentStatus::Published);
    CHECK(OrnamentFigure::statusOf(secondUpper) == OrnamentStatus::Published);

    secondUpper.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).setProperty(ValueTreeIdentifiers::OrnamentOffset, -3, nullptr);
    lower.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).setProperty(ValueTreeIdentifiers::OrnamentOffset, -2, nullptr);

    CHECK(OrnamentFigure::statusOf(secondUpper) == OrnamentStatus::ChangesPending);

    const juce::ValueTree added = buildLowerGrace(firstPatch, library);

    const juce::String addedUid = added.getProperty(ValueTreeIdentifiers::OrnamentUid);

    REQUIRE(firstPublished.publish(lower));
    REQUIRE(firstPublished.publish(added));

    const juce::Time laterSaveTime = juce::Time::getCurrentTime() + laterSave;

    firstPublished.libraryFolders[libraryUid].folder.setLastModificationTime(laterSaveTime);

    CHECK(secondPatch.findOrnament(lowerUid).getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(-1));
    CHECK(! secondPatch.findOrnament(addedUid).isValid());

    secondPublished.rescan();

    secondPatch.addPublished(secondPublished.libraries.getChild(0), {}, JuceKit::Edit::untracked);

    const juce::ValueTree readdedLower = secondPatch.findOrnament(lowerUid);
    const juce::ValueTree readdedUpper = secondPatch.findOrnament(upperUid);

    CHECK(secondPatch.libraries.getNumChildren() == 1);
    CHECK(secondPatch.libraries.getChild(0).getNumChildren() == 3);
    CHECK(readdedLower.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(-2));
    CHECK(readdedUpper.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(-3));
    CHECK(OrnamentFigure::statusOf(readdedLower) == OrnamentStatus::Published);
    CHECK(OrnamentFigure::statusOf(readdedUpper) == OrnamentStatus::ChangesPending);
    CHECK(secondPatch.findOrnament(addedUid).isValid());
}

TEST_CASE("a library ornament that another patch published since this patch took it is reported before it is replaced", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries firstPublished;
    PublishedLibraries secondPublished;

    OrnamentLibraries firstPatch;
    OrnamentLibraries secondPatch;

    const juce::RelativeTime laterSave = juce::RelativeTime::seconds(2.0);

    firstPublished.load(temporary.folder);
    secondPublished.load(temporary.folder);

    const juce::ValueTree library = firstPatch.addLibrary("Graces", JuceKit::Edit::untracked);

    const juce::String libraryUid = library.getProperty(ValueTreeIdentifiers::LibraryUid);

    juce::ValueTree lower = buildLowerGrace(firstPatch, library);

    const juce::String lowerUid = lower.getProperty(ValueTreeIdentifiers::OrnamentUid);

    REQUIRE(firstPublished.publish(lower));

    secondPublished.rescan();
    secondPatch.addPublished(secondPublished.libraries.getChild(0), {}, JuceKit::Edit::untracked);

    juce::ValueTree secondLower = secondPatch.findOrnament(lowerUid);

    REQUIRE(secondLower.isValid());

    lower.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).setProperty(ValueTreeIdentifiers::OrnamentOffset, -2, nullptr);
    secondLower.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).setProperty(ValueTreeIdentifiers::OrnamentOffset, -3, nullptr);

    const bool changedBeforeOtherPublish = firstPublished.holdsOtherVersion(lower);

    REQUIRE(secondPublished.publish(secondLower));

    const juce::Time laterSaveTime = juce::Time::getCurrentTime() + laterSave;

    secondPublished.libraryFolders[libraryUid].folder.setLastModificationTime(laterSaveTime);

    const bool changedForPublisher      = secondPublished.holdsOtherVersion(secondLower);
    const bool changedAfterOtherPublish = firstPublished.holdsOtherVersion(lower);

    firstPatch.addPublished(firstPublished.libraries.getChild(0), {}, JuceKit::Edit::untracked);

    CHECK_FALSE(changedBeforeOtherPublish);
    CHECK_FALSE(changedForPublisher);
    CHECK(changedAfterOtherPublish);
    CHECK_FALSE(firstPublished.holdsOtherVersion(lower));
    CHECK(lower.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(0).getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(-2));
}

TEST_CASE("adding one ornament brings its library holding only that ornament, and removing from the patch leaves the disk alone", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries published;

    OrnamentLibraries source;
    OrnamentLibraries patch;

    published.load(temporary.folder);

    const juce::ValueTree library = source.addLibrary("Graces", JuceKit::Edit::untracked);

    const juce::String libraryUid = library.getProperty(ValueTreeIdentifiers::LibraryUid);

    const juce::ValueTree lower = buildLowerGrace(source, library);
    const juce::ValueTree upper = buildLowerGrace(source, library);

    const juce::String lowerUid = lower.getProperty(ValueTreeIdentifiers::OrnamentUid);
    const juce::String upperUid = upper.getProperty(ValueTreeIdentifiers::OrnamentUid);

    REQUIRE(published.publish(lower));
    REQUIRE(published.publish(upper));

    const juce::ValueTree storedUpper = published.libraries.getChild(0).getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, upperUid);

    patch.addPublished(published.libraries.getChild(0), storedUpper, JuceKit::Edit::untracked);

    REQUIRE(patch.libraries.getNumChildren() == 1);

    CHECK(patch.libraries.getChild(0).getProperty(ValueTreeIdentifiers::LibraryUid).toString() == libraryUid);
    CHECK(patch.libraries.getChild(0).getProperty(ValueTreeIdentifiers::LibraryName).toString() == "Graces");
    CHECK(patch.libraries.getChild(0).getNumChildren() == 1);
    CHECK(patch.findOrnament(upperUid).isValid());
    CHECK(! patch.findOrnament(lowerUid).isValid());
    CHECK(patch.activeOrnamentUid.get() == upperUid);

    patch.removeOrnament(upperUid, JuceKit::Edit::untracked);
    patch.removeLibrary(libraryUid, JuceKit::Edit::untracked);

    CHECK(patch.libraries.getNumChildren() == 0);
    CHECK(patch.activeOrnamentUid.get().isEmpty());
    CHECK(published.libraryFolders[libraryUid].folder.isDirectory());
    CHECK(published.libraries.getChild(0).getNumChildren() == 2);
}

TEST_CASE("replacing the patch's libraries keeps the chosen ornament when it sits in a later library", "[ornament]")
{
    OrnamentLibraries patch;
    OrnamentLibraries restored;

    const juce::ValueTree first  = patch.addLibrary("First", JuceKit::Edit::untracked);
    const juce::ValueTree second = patch.addLibrary("Second", JuceKit::Edit::untracked);

    patch.addOrnament(first, JuceKit::Edit::untracked);

    const juce::ValueTree chosen = patch.addOrnament(second, JuceKit::Edit::untracked);

    const juce::String chosenUid = chosen.getProperty(ValueTreeIdentifiers::OrnamentUid);

    patch.activeOrnamentUid = chosenUid;

    restored.replaceState(patch.libraries);

    CHECK(restored.libraries.isEquivalentTo(patch.libraries));
    CHECK(restored.activeOrnamentUid.get() == chosenUid);

    restored.replaceState({});

    CHECK(restored.libraries.getNumChildren() == 0);
    CHECK(restored.activeOrnamentUid.get().isEmpty());
}

TEST_CASE("duplicating an ornament gives it a new uid, an equal figure and makes it a draft", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    OrnamentLibraries libraries;

    PublishedLibraries published;

    published.load(temporary.folder);

    const juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::String uid = ornament.getProperty(ValueTreeIdentifiers::OrnamentUid);

    REQUIRE(published.publish(ornament));

    const juce::ValueTree duplicate = libraries.duplicateOrnament(uid, JuceKit::Edit::untracked);

    REQUIRE(duplicate.isValid());

    CHECK(duplicate.getProperty(ValueTreeIdentifiers::OrnamentUid).toString() != uid);
    CHECK(duplicate.getParent() == ornament.getParent());
    CHECK(duplicate.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).isEquivalentTo(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure)));
    CHECK(OrnamentFigure::statusOf(duplicate) == OrnamentStatus::Draft);
}

TEST_CASE("a rescan picks up libraries another instance published, changed or removed", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries first;
    PublishedLibraries second;

    OrnamentLibraries patch;

    first.load(temporary.folder);
    second.load(temporary.folder);

    juce::ValueTree library = patch.addLibrary("Shared", JuceKit::Edit::untracked);

    const juce::String uid = library.getProperty(ValueTreeIdentifiers::LibraryUid).toString();

    const juce::ValueTree ornament = buildLowerGrace(patch, library);

    REQUIRE(second.publish(ornament));

    first.rescan();

    REQUIRE(first.libraries.getNumChildren() == 1);

    CHECK(first.libraries.getChild(0).isEquivalentTo(second.libraries.getChild(0)));

    library.setProperty(ValueTreeIdentifiers::LibraryName, "Renamed", nullptr);

    REQUIRE(second.publish(ornament));

    const juce::Time laterSaveTime = juce::Time::getCurrentTime() + juce::RelativeTime::seconds(1.0);

    second.libraryFolders[uid].folder.setLastModificationTime(laterSaveTime);

    first.rescan();

    REQUIRE(first.libraries.getNumChildren() == 1);

    CHECK(first.libraries.getChild(0).getProperty(ValueTreeIdentifiers::LibraryName).toString() == "Renamed");

    REQUIRE(second.libraryFolders[uid].folder.deleteRecursively());

    first.rescan();

    CHECK(first.libraries.getNumChildren() == 0);
}

TEST_CASE("every library in the folder loads, a loaded library is never imported twice, and a published library reloads equal", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries reloaded;

    juce::ValueTree savedFirst;
    juce::ValueTree savedSecond;

    {
        PublishedLibraries published;

        OrnamentLibraries patch;

        published.load(temporary.folder);

        const juce::ValueTree first  = patch.addLibrary("First", JuceKit::Edit::untracked);
        const juce::ValueTree second = patch.addLibrary("Second", JuceKit::Edit::untracked);

        REQUIRE(published.publish(buildLowerGrace(patch, first)));
        REQUIRE(published.publish(buildLowerGrace(patch, second)));

        savedFirst  = published.libraries.getChild(0).createCopy();
        savedSecond = published.libraries.getChild(1).createCopy();
    }

    reloaded.load(temporary.folder);

    REQUIRE(reloaded.libraries.getNumChildren() == 2);

    const juce::ValueTree firstReloaded  = reloaded.libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, savedFirst.getProperty(ValueTreeIdentifiers::LibraryUid));
    const juce::ValueTree secondReloaded = reloaded.libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, savedSecond.getProperty(ValueTreeIdentifiers::LibraryUid));

    CHECK(firstReloaded.isEquivalentTo(savedFirst));
    CHECK(secondReloaded.isEquivalentTo(savedSecond));

    const juce::File copied = temporary.folder.getSiblingFile("SharedOrnaments");

    REQUIRE(temporary.folder.findChildFiles(juce::File::findDirectories, false).getFirst().copyDirectoryTo(copied));

    CHECK(! reloaded.importLibrary(copied).isValid());
    CHECK(reloaded.libraries.getNumChildren() == 2);

    copied.deleteRecursively();
}

TEST_CASE("a library is a folder holding one file per ornament, and publishing a renamed ornament renames its file", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries published;

    OrnamentLibraries patch;

    published.load(temporary.folder);

    const juce::ValueTree library = patch.addLibrary("Graces", JuceKit::Edit::untracked);

    juce::ValueTree lower = buildLowerGrace(patch, library);
    juce::ValueTree upper = buildLowerGrace(patch, library);

    const juce::File libraryFolder = temporary.folder.getChildFile("Graces");

    lower.setProperty(ValueTreeIdentifiers::OrnamentName, "Lower", nullptr);
    upper.setProperty(ValueTreeIdentifiers::OrnamentName, "Upper", nullptr);

    REQUIRE(published.publish(lower));
    REQUIRE(published.publish(upper));

    CHECK(libraryFolder.getChildFile(PublishedLibraries::libraryInfoFileName).existsAsFile());
    CHECK(libraryFolder.getChildFile(juce::String("Lower") + PublishedLibraries::ornamentExtension).existsAsFile());
    CHECK(libraryFolder.getChildFile(juce::String("Upper") + PublishedLibraries::ornamentExtension).existsAsFile());

    upper.setProperty(ValueTreeIdentifiers::OrnamentName, "Mordent", nullptr);

    REQUIRE(published.publish(upper));

    CHECK(libraryFolder.getChildFile(juce::String("Lower") + PublishedLibraries::ornamentExtension).existsAsFile());
    CHECK(! libraryFolder.getChildFile(juce::String("Upper") + PublishedLibraries::ornamentExtension).exists());
    CHECK(libraryFolder.getChildFile(juce::String("Mordent") + PublishedLibraries::ornamentExtension).existsAsFile());
}

TEST_CASE("a library saved as one .ornaments file converts to a folder once, and is not converted again", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries reloaded;

    juce::ValueTree legacyLibrary {ValueTreeIdentifiers::OrnamentLibrary};
    juce::ValueTree trill         {ValueTreeIdentifiers::OrnamentData};

    const juce::File libraryRoot  = temporary.folder.getChildFile("Libraries");
    const juce::File legacyFolder = temporary.folder.getChildFile("Legacy");

    trill.setProperty(ValueTreeIdentifiers::OrnamentUid,  juce::Uuid().toString(), nullptr);
    trill.setProperty(ValueTreeIdentifiers::OrnamentName, "Trill",                 nullptr);
    trill.appendChild(juce::ValueTree(ValueTreeIdentifiers::OrnamentFigure), nullptr);

    legacyLibrary.setProperty(ValueTreeIdentifiers::LibraryUid,  juce::Uuid().toString(), nullptr);
    legacyLibrary.setProperty(ValueTreeIdentifiers::LibraryName, "Old",                   nullptr);
    legacyLibrary.appendChild(trill, nullptr);

    REQUIRE(legacyFolder.createDirectory().wasOk());
    REQUIRE(legacyLibrary.createXml()->writeTo(legacyFolder.getChildFile("Old.ornaments")));

    {
        PublishedLibraries published;

        published.load(libraryRoot);
        published.importLegacyLibraries(legacyFolder);

        REQUIRE(published.libraries.getNumChildren() == 1);

        CHECK(published.libraries.getChild(0).isEquivalentTo(legacyLibrary));
        CHECK(libraryRoot.getChildFile("Old").getChildFile(juce::String("Trill") + PublishedLibraries::ornamentExtension).existsAsFile());
    }

    REQUIRE(libraryRoot.getChildFile("Old").deleteRecursively());

    reloaded.load(libraryRoot);
    reloaded.importLegacyLibraries(legacyFolder);

    CHECK(reloaded.libraries.getNumChildren() == 0);
    CHECK(legacyFolder.getChildFile("Old.ornaments").existsAsFile());
}

TEST_CASE("a legacy library that could not be written is converted on the next try", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries published;

    juce::ValueTree legacyLibrary {ValueTreeIdentifiers::OrnamentLibrary};
    juce::ValueTree trill         {ValueTreeIdentifiers::OrnamentData};

    const juce::File libraryRoot  = temporary.folder.getChildFile("Libraries");
    const juce::File legacyFolder = temporary.folder.getChildFile("Legacy");

    trill.setProperty(ValueTreeIdentifiers::OrnamentUid,  juce::Uuid().toString(), nullptr);
    trill.setProperty(ValueTreeIdentifiers::OrnamentName, "Trill",                 nullptr);
    trill.appendChild(juce::ValueTree(ValueTreeIdentifiers::OrnamentFigure), nullptr);

    legacyLibrary.setProperty(ValueTreeIdentifiers::LibraryUid,  juce::Uuid().toString(), nullptr);
    legacyLibrary.setProperty(ValueTreeIdentifiers::LibraryName, "Old",                   nullptr);
    legacyLibrary.appendChild(trill, nullptr);

    REQUIRE(legacyFolder.createDirectory().wasOk());
    REQUIRE(legacyLibrary.createXml()->writeTo(legacyFolder.getChildFile("Old.ornaments")));
    REQUIRE(libraryRoot.replaceWithText("in the way"));

    published.load(libraryRoot);
    published.importLegacyLibraries(legacyFolder);

    REQUIRE(libraryRoot.deleteFile());

    published.importLegacyLibraries(legacyFolder);

    CHECK(libraryRoot.getChildFile("Old").getChildFile(juce::String("Trill") + PublishedLibraries::ornamentExtension).existsAsFile());
}

TEST_CASE("a legacy library that could not be read is converted once its file is repaired", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries published;

    juce::ValueTree legacyLibrary {ValueTreeIdentifiers::OrnamentLibrary};
    juce::ValueTree trill         {ValueTreeIdentifiers::OrnamentData};

    const juce::File libraryRoot  = temporary.folder.getChildFile("Libraries");
    const juce::File legacyFolder = temporary.folder.getChildFile("Legacy");
    const juce::File legacyFile   = legacyFolder.getChildFile("Old.ornaments");

    trill.setProperty(ValueTreeIdentifiers::OrnamentUid,  juce::Uuid().toString(), nullptr);
    trill.setProperty(ValueTreeIdentifiers::OrnamentName, "Trill",                 nullptr);
    trill.appendChild(juce::ValueTree(ValueTreeIdentifiers::OrnamentFigure), nullptr);

    legacyLibrary.setProperty(ValueTreeIdentifiers::LibraryUid,  juce::Uuid().toString(), nullptr);
    legacyLibrary.setProperty(ValueTreeIdentifiers::LibraryName, "Old",                   nullptr);
    legacyLibrary.appendChild(trill, nullptr);

    REQUIRE(legacyFolder.createDirectory().wasOk());
    REQUIRE(legacyFile.replaceWithText("not a library"));

    published.load(libraryRoot);
    published.importLegacyLibraries(legacyFolder);

    REQUIRE(legacyLibrary.createXml()->writeTo(legacyFile));

    published.importLegacyLibraries(legacyFolder);

    CHECK(libraryRoot.getChildFile("Old").getChildFile(juce::String("Trill") + PublishedLibraries::ornamentExtension).existsAsFile());
}

TEST_CASE("a library folder that could not be copied whole leaves nothing behind", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries author;
    PublishedLibraries published;

    OrnamentLibraries patch;

    const juce::File authorRoot  = temporary.folder.getChildFile("Author");
    const juce::File libraryRoot = temporary.folder.getChildFile("Libraries");

    author.load(authorRoot);

    REQUIRE(author.publish(buildLowerGrace(patch, patch.addLibrary("First", JuceKit::Edit::untracked))));

    const juce::File sharedFolder = authorRoot.findChildFiles(juce::File::findDirectories, false).getFirst();
    const juce::File lockedFile   = sharedFolder.getChildFile("locked.txt");

    const std::filesystem::path lockedPath(lockedFile.getFullPathName().toStdString());

    REQUIRE(lockedFile.replaceWithText("cannot be read"));

    std::filesystem::permissions(lockedPath, std::filesystem::perms::none);

    published.load(libraryRoot);

    const bool importedPartly = published.importLibrary(sharedFolder).isValid();

    std::filesystem::permissions(lockedPath, std::filesystem::perms::owner_all);

    CHECK_FALSE(importedPartly);
    CHECK(libraryRoot.getNumberOfChildFiles(juce::File::findDirectories) == 0);
}

TEST_CASE("a library file nested deeper than a saved patch may be is skipped instead of read", "[ornament]")
{
    constexpr int nestingDepth = 200000;

    JuceKit::TemporaryFolder temporary;

    PublishedLibraries published;

    const juce::File libraryRoot  = temporary.folder.getChildFile("Libraries");
    const juce::File legacyFolder = temporary.folder.getChildFile("Legacy");

    std::string nestedXml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";

    for (int level = 0; level < nestingDepth; ++level) {
        nestedXml += "<OrnamentLibrary>";
    }

    for (int level = 0; level < nestingDepth; ++level) {
        nestedXml += "</OrnamentLibrary>";
    }

    REQUIRE(legacyFolder.createDirectory().wasOk());
    REQUIRE(legacyFolder.getChildFile("Deep.ornaments").replaceWithText(juce::String(nestedXml)));

    published.load(libraryRoot);
    published.importLegacyLibraries(legacyFolder);

    CHECK(published.libraries.getNumChildren() == 0);
}

TEST_CASE("an ornament file kept with a separate published figure reads that figure as the library's", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    PublishedLibraries published;

    OrnamentLibraries patch;

    const juce::File libraryFolder = temporary.folder.getChildFile("Old");

    const juce::ValueTree ornament      = buildLowerGrace(patch, {});
    const juce::ValueTree publishedPart = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::ValueTree libraryInfo  {ValueTreeIdentifiers::OrnamentLibrary};
    juce::ValueTree legacyFigure {ValueTreeIdentifiers::PublishedFigure};
    juce::ValueTree legacy       = ornament.createCopy();

    libraryInfo.setProperty(ValueTreeIdentifiers::LibraryUid,  juce::Uuid().toString(), nullptr);
    libraryInfo.setProperty(ValueTreeIdentifiers::LibraryName, "Old",                   nullptr);

    legacyFigure.copyPropertiesAndChildrenFrom(publishedPart, nullptr);

    legacy.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).getChild(1).setProperty(ValueTreeIdentifiers::OrnamentOffset, 5, nullptr);
    legacy.appendChild(legacyFigure, nullptr);

    REQUIRE(libraryFolder.createDirectory().wasOk());
    REQUIRE(libraryInfo.createXml()->writeTo(libraryFolder.getChildFile(PublishedLibraries::libraryInfoFileName)));
    REQUIRE(legacy.createXml()->writeTo(libraryFolder.getChildFile(juce::String("Grace") + PublishedLibraries::ornamentExtension)));

    published.load(temporary.folder);

    REQUIRE(published.libraries.getNumChildren() == 1);

    const juce::ValueTree stored = published.libraries.getChild(0).getChild(0);

    CHECK(stored.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).isEquivalentTo(publishedPart));
    CHECK(! stored.getChildWithName(ValueTreeIdentifiers::PublishedFigure).isValid());
}

TEST_CASE("an ornament file that could not be written keeps its old file as the one to replace, so no stale copy is left behind", "[ornament]")
{
    JuceKit::TemporaryFolder temporary;

    OrnamentLibraries libraries;

    PublishedLibraries published;

    juce::Array<juce::File> savedFiles;
    juce::Array<juce::File> remainingFiles;

    const juce::String ornamentPattern = juce::String("*") + PublishedLibraries::ornamentExtension;

    published.load(temporary.folder);

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    ornament.setProperty(ValueTreeIdentifiers::OrnamentName, "First", nullptr);

    REQUIRE(published.publish(ornament));

    temporary.folder.findChildFiles(savedFiles, juce::File::findFiles, true, ornamentPattern);

    REQUIRE(savedFiles.size() == 1);

    const juce::File libraryFolder = savedFiles.getFirst().getParentDirectory();

    libraryFolder.setReadOnly(true);

    ornament.setProperty(ValueTreeIdentifiers::OrnamentName, "Second", nullptr);

    CHECK(! published.publish(ornament));
    CHECK(OrnamentFigure::statusOf(ornament) == OrnamentStatus::ChangesPending);

    libraryFolder.setReadOnly(false);

    ornament.setProperty(ValueTreeIdentifiers::OrnamentName, "Third", nullptr);

    REQUIRE(published.publish(ornament));

    temporary.folder.findChildFiles(remainingFiles, juce::File::findFiles, true, ornamentPattern);

    REQUIRE(remainingFiles.size() == 1);

    CHECK(remainingFiles.getFirst().getFileNameWithoutExtension() == "Third");
}
