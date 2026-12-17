module;

#include <algorithm>
#include <cstddef>
#include <map>
#include <memory>
#include <vector>

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;

void PublishedLibraries::load(const juce::File& libraryFolder)
{
    juce::PropertiesFile::Options settingsOptions;

    juce::Array<juce::File> directories;

    folder                                   = libraryFolder;
    settingsOptions.millisecondsBeforeSaving = 0;

    folder.createDirectory();

    settings    = std::make_unique<juce::PropertiesFile>(folder.getChildFile("Ornaments.settings"), settingsOptions);
    directories = folder.findChildFiles(juce::File::findDirectories, false);

    directories.sort();

    libraries.removeAllChildren(nullptr);

    libraryFolders.clear();

    for (const juce::File& directory : directories) {
        LibraryFolder loadedFolder;

        const juce::ValueTree library = readLibraryFolder(directory, loadedFolder);

        const LibraryProperties properties(library);

        const juce::String libraryUid = properties.libraryUid;

        if (! library.isValid() || libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid).isValid()) {
            continue;
        }

        libraryFolders[libraryUid] = loadedFolder;

        libraries.appendChild(library, nullptr);
    }
}

void PublishedLibraries::importLegacyLibraries(const juce::File& legacyFolder)
{
    juce::Array<juce::File> legacyFiles = legacyFolder.findChildFiles(juce::File::findFiles, false, "*.ornaments");

    if (settings == nullptr || settings->getBoolValue(ValueTreeIdentifiers::LegacyLibrariesImported.toString())) {
        return;
    }

    legacyFiles.sort();

    for (const juce::File& file : legacyFiles) {
        importLibrary(file);
    }

    settings->setValue(ValueTreeIdentifiers::LegacyLibrariesImported.toString(), true);
}

void PublishedLibraries::rescan()
{
    juce::Array<juce::File> directories = folder.findChildFiles(juce::File::findDirectories, false);

    directories.sort();

    for (auto libraryFolder = libraryFolders.begin(); libraryFolder != libraryFolders.end(); ) {
        if (libraryFolder->second.folder.isDirectory()) {
            ++libraryFolder;

            continue;
        }

        libraries.removeChild(libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryFolder->first), nullptr);

        libraryFolder = libraryFolders.erase(libraryFolder);
    }

    for (const juce::File& directory : directories) {
        const auto known = std::find_if(libraryFolders.begin(), libraryFolders.end(), [&directory](const auto& entry) { return entry.second.folder == directory; });

        LibraryFolder loadedFolder;

        if (known != libraryFolders.end() && newestChange(directory) <= known->second.savedAt) {
            continue;
        }

        const juce::ValueTree library = readLibraryFolder(directory, loadedFolder);

        const LibraryProperties properties(library);

        const juce::String libraryUid = properties.libraryUid;

        const juce::ValueTree loaded = libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid);

        if (! library.isValid() || (known == libraryFolders.end() && loaded.isValid()) || (known != libraryFolders.end() && known->first != libraryUid)) {
            continue;
        }

        libraries.addChild(library, libraries.indexOf(loaded), nullptr);
        libraries.removeChild(loaded, nullptr);

        libraryFolders[libraryUid] = loadedFolder;
    }
}

bool PublishedLibraries::publish(juce::ValueTree ornament)
{
    const juce::ValueTree patchLibrary = ornament.getParent();

    const LibraryProperties libraryInfo(patchLibrary);

    const OrnamentProperties ornamentInfo(ornament);

    const juce::String libraryUid  = libraryInfo.libraryUid;
    const juce::String ornamentUid = ornamentInfo.ornamentUid;

    juce::ValueTree published = ornament.createCopy();
    juce::ValueTree record    {ValueTreeIdentifiers::PublishedOrnament};

    if (! OrnamentFigure::isComplete(ornament) || libraryUid.isEmpty()) {
        return false;
    }

    rescan();

    juce::ValueTree library = libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid);

    if (! library.isValid()) {
        library = juce::ValueTree(ValueTreeIdentifiers::OrnamentLibrary);

        libraries.appendChild(library, nullptr);
    }

    published.removeChild(published.getChildWithName(ValueTreeIdentifiers::PublishedOrnament), nullptr);

    library.copyPropertiesFrom(patchLibrary, nullptr);

    const juce::ValueTree previous = library.getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, ornamentUid);

    const int previousIndex = library.indexOf(previous);

    library.removeChild(previous, nullptr);
    library.addChild(published, previousIndex, nullptr);

    const int publishedIndex = library.indexOf(published);

    LibraryFolder& libraryFolder = libraryFolders[libraryUid];

    if (! saveLibraryInfo(library, libraryFolder) || ! saveOrnamentFile(published, publishedIndex, libraryFolder)) {
        libraryFolder.savedAt = juce::Time();

        rescan();

        return false;
    }

    libraryFolder.savedAt = newestChange(libraryFolder.folder);

    record.copyPropertiesAndChildrenFrom(published, nullptr);

    ornament.removeChild(ornament.getChildWithName(ValueTreeIdentifiers::PublishedOrnament), nullptr);
    ornament.appendChild(record, nullptr);

    return true;
}

juce::ValueTree PublishedLibraries::importLibrary(const juce::File& source)
{
    LibraryFolder importedFolder;

    juce::ValueTree library;

    juce::String libraryUid;

    if (source.isDirectory()) {
        library = readLibraryFolder(source, importedFolder);
    }
    else {
        library = readLibraryFile(source);
    }

    const LibraryProperties properties(library);

    libraryUid = properties.libraryUid;

    if (! library.isValid() || libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid).isValid()) {
        return {};
    }

    if (! source.isDirectory()) {
        LibraryFolder& libraryFolder = libraryFolders[libraryUid];

        libraries.appendChild(library, nullptr);

        saveLibraryInfo(library, libraryFolder);

        for (int index = 0; index < library.getNumChildren(); ++index) {
            saveOrnamentFile(library.getChild(index), index, libraryFolder);
        }

        libraryFolder.savedAt = newestChange(libraryFolder.folder);

        return library;
    }

    const juce::File target = folder.getNonexistentChildFile(source.getFileName(), "", false);

    if (! folder.createDirectory().wasOk() || ! source.copyDirectoryTo(target)) {
        return {};
    }

    importedFolder.folder      = target;
    importedFolder.savedAt     = newestChange(target);
    libraryFolders[libraryUid] = importedFolder;

    libraries.appendChild(library, nullptr);

    return library;
}

bool PublishedLibraries::saveLibraryInfo(const juce::ValueTree& library, LibraryFolder& libraryFolder)
{
    const LibraryProperties properties(library);

    const juce::String libraryName = properties.libraryName;

    juce::String folderName = juce::File::createLegalFileName(libraryName.trim());

    juce::ValueTree libraryInfo {ValueTreeIdentifiers::OrnamentLibrary};

    if (folderName.isEmpty()) {
        folderName = "Library";
    }

    if (! folder.createDirectory().wasOk()) {
        return false;
    }

    if (libraryFolder.folder == juce::File()) {
        libraryFolder.folder = folder.getNonexistentChildFile(folderName, "", false);
    }

    if (libraryFolder.savedName != libraryName && libraryFolder.folder.isDirectory()) {
        const juce::File renamed = folder.getNonexistentChildFile(folderName, "", false);

        if (libraryFolder.folder.moveFileTo(renamed)) {
            libraryFolder.folder    = renamed;
            libraryFolder.savedName = libraryName;
        }
    }
    else {
        libraryFolder.savedName = libraryName;
    }

    if (! libraryFolder.folder.createDirectory().wasOk()) {
        return false;
    }

    libraryInfo.copyPropertiesFrom(library, nullptr);

    const juce::TemporaryFile infoFile(libraryFolder.folder.getChildFile(libraryInfoFileName));

    const std::unique_ptr<juce::XmlElement> infoXml = libraryInfo.createXml();

    return infoXml->writeTo(infoFile.getFile()) && infoFile.overwriteTargetFileWithTemporary();
}

bool PublishedLibraries::saveOrnamentFile(const juce::ValueTree& ornament, int index, LibraryFolder& libraryFolder)
{
    const OrnamentProperties ornamentInfo(ornament);

    const juce::String ornamentUid  = ornamentInfo.ornamentUid;
    const juce::String ornamentName = ornamentInfo.ornamentName;

    OrnamentFile& ornamentFile = libraryFolder.ornamentFiles[ornamentUid];

    const juce::String previousName = ornamentFile.fileName;

    juce::String fileName   = juce::File::createLegalFileName(ornamentName.trim());
    juce::String targetName = previousName;

    const std::unique_ptr<juce::XmlElement> xml = ornament.createXml();

    if (fileName.isEmpty()) {
        fileName = "Ornament";
    }

    if (previousName.isEmpty() || ornamentFile.savedName != ornamentName) {
        targetName = libraryFolder.folder.getNonexistentChildFile(fileName, ornamentExtension, false).getFileName();
    }

    xml->setAttribute(ValueTreeIdentifiers::OrnamentIndex, index);

    const juce::TemporaryFile temporaryFile(libraryFolder.folder.getChildFile(targetName));

    const bool written = xml->writeTo(temporaryFile.getFile()) && temporaryFile.overwriteTargetFileWithTemporary();

    if (! written) {
        return false;
    }

    ornamentFile.fileName  = targetName;
    ornamentFile.savedName = ornamentName;

    if (previousName.isNotEmpty() && previousName != targetName) {
        libraryFolder.folder.getChildFile(previousName).deleteFile();
    }

    return true;
}

void PublishedLibraries::takePublishedFigures(const juce::ValueTree& library)
{
    for (juce::ValueTree ornament : library) {
        const juce::ValueTree legacyFigure = ornament.getChildWithName(ValueTreeIdentifiers::PublishedFigure);

        juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

        if (! legacyFigure.isValid()) {
            continue;
        }

        figure.copyPropertiesAndChildrenFrom(legacyFigure, nullptr);

        ornament.removeChild(legacyFigure, nullptr);
    }
}

juce::Time PublishedLibraries::newestChange(const juce::File& directory)
{
    juce::Time newest = directory.getLastModificationTime();

    for (const juce::File& file : directory.findChildFiles(juce::File::findFiles, false)) {
        newest = std::max(newest, file.getLastModificationTime());
    }

    return newest;
}

juce::ValueTree PublishedLibraries::readLibraryFolder(const juce::File& directory, LibraryFolder& libraryFolder)
{
    const std::unique_ptr<juce::XmlElement> infoXml = StateJson::readXmlFile(directory.getChildFile(libraryInfoFileName));

    juce::Array<juce::File> fileList = directory.findChildFiles(juce::File::findFiles, false, juce::String("*") + ornamentExtension);

    juce::ValueTree library;

    if (infoXml == nullptr) {
        return {};
    }

    library = juce::ValueTree::fromXml(*infoXml);

    const LibraryProperties properties(library);

    const juce::String libraryUid = properties.libraryUid;

    if (library.getType() != ValueTreeIdentifiers::OrnamentLibrary || libraryUid.isEmpty()) {
        return {};
    }

    library.removeAllChildren(nullptr);

    fileList.sort();

    std::vector<juce::ValueTree> ornaments = readOrnamentFiles(fileList, libraryFolder);

    std::stable_sort(ornaments.begin(), ornaments.end(), [](const juce::ValueTree& first, const juce::ValueTree& second) {
        const OrnamentProperties firstInfo(first);
        const OrnamentProperties secondInfo(second);

        return firstInfo.listIndex < secondInfo.listIndex;
    });

    for (juce::ValueTree& ornament : ornaments) {
        OrnamentProperties ornamentInfo(ornament);

        ornamentInfo.listIndex.resetToDefault(nullptr);

        library.appendChild(ornament, nullptr);
    }

    takePublishedFigures(library);

    libraryFolder.folder    = directory;
    libraryFolder.savedAt   = newestChange(directory);
    libraryFolder.savedName = properties.libraryName;

    return library;
}

juce::ValueTree PublishedLibraries::readLibraryFile(const juce::File& file)
{
    const std::unique_ptr<juce::XmlElement> xml = StateJson::readXmlFile(file);

    juce::ValueTree library;

    if (xml == nullptr) {
        return {};
    }

    library = juce::ValueTree::fromXml(*xml);

    const LibraryProperties properties(library);

    const juce::String libraryUid = properties.libraryUid;

    if (library.getType() != ValueTreeIdentifiers::OrnamentLibrary || libraryUid.isEmpty()) {
        return {};
    }

    for (int index = library.getNumChildren() - 1; index >= 0; --index) {
        const juce::ValueTree ornament = library.getChild(index);

        const OrnamentProperties ornamentInfo(ornament);

        const juce::String ornamentUid = ornamentInfo.ornamentUid;

        if (ornament.getType() != ValueTreeIdentifiers::OrnamentData
            || ornamentUid.isEmpty()
            || ! ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).isValid()) {
            library.removeChild(index, nullptr);
        }
    }

    takePublishedFigures(library);

    return library;
}

std::vector<juce::ValueTree> PublishedLibraries::readOrnamentFiles(const juce::Array<juce::File>& fileList, LibraryFolder& libraryFolder)
{
    std::vector<juce::ValueTree> ornaments;

    for (const juce::File& file : fileList) {
        const std::unique_ptr<juce::XmlElement> xml = StateJson::readXmlFile(file);

        juce::ValueTree ornament;

        juce::String ornamentUid;

        if (xml == nullptr) {
            continue;
        }

        ornament = juce::ValueTree::fromXml(*xml);

        const OrnamentProperties ornamentInfo(ornament);

        ornamentUid = ornamentInfo.ornamentUid;

        if (ornament.getType() != ValueTreeIdentifiers::OrnamentData || ornamentUid.isEmpty() || ! ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure).isValid() || libraryFolder.ornamentFiles.count(ornamentUid) > 0) {
            continue;
        }

        libraryFolder.ornamentFiles[ornamentUid] = OrnamentFile { file.getFileName(), ornamentInfo.ornamentName };

        ornaments.push_back(ornament);
    }

    return ornaments;
}
