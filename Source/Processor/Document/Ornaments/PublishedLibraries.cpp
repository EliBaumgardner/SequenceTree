module SequenceTree.Processor;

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

    libraries.removeAllChildren(JuceKit::Edit::untracked);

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

        libraries.appendChild(library, JuceKit::Edit::untracked);
    }
}

void PublishedLibraries::importLegacyLibraries(const juce::File& legacyFolder)
{
    juce::Array<juce::File> legacyFiles = legacyFolder.findChildFiles(juce::File::findFiles, false, "*.ornaments");

    bool isEveryLibraryConverted = true;

    if (settings == nullptr || settings->getBoolValue(ValueTreeIdentifiers::LegacyLibrariesImported.toString())) {
        return;
    }

    legacyFiles.sort();

    for (const juce::File& file : legacyFiles) {
        const juce::ValueTree library = readLibraryFile(file);

        const LibraryProperties properties(library);

        const juce::String libraryUid = properties.libraryUid;

        const bool isHeld = libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid).isValid();

        if (! library.isValid() || (! isHeld && ! saveImportedLibrary(library))) {
            isEveryLibraryConverted = false;
        }
    }

    if (isEveryLibraryConverted) {
        settings->setValue(ValueTreeIdentifiers::LegacyLibrariesImported.toString(), true);
    }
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

        libraries.removeChild(libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryFolder->first), JuceKit::Edit::untracked);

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

        libraries.addChild(library, libraries.indexOf(loaded), JuceKit::Edit::untracked);
        libraries.removeChild(loaded, JuceKit::Edit::untracked);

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

        libraries.appendChild(library, JuceKit::Edit::untracked);
    }

    published.removeChild(published.getChildWithName(ValueTreeIdentifiers::PublishedOrnament), JuceKit::Edit::untracked);

    library.copyPropertiesFrom(patchLibrary, JuceKit::Edit::untracked);

    const juce::ValueTree previous = library.getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, ornamentUid);

    const int previousIndex = library.indexOf(previous);

    library.removeChild(previous, JuceKit::Edit::untracked);
    library.addChild(published, previousIndex, JuceKit::Edit::untracked);

    const int publishedIndex = library.indexOf(published);

    LibraryFolder& libraryFolder = libraryFolders[libraryUid];

    if (! saveLibraryInfo(library, libraryFolder) || ! saveOrnamentFile(published, publishedIndex, libraryFolder)) {
        libraryFolder.savedAt = juce::Time();

        rescan();

        return false;
    }

    libraryFolder.savedAt = newestChange(libraryFolder.folder);

    record.copyPropertiesAndChildrenFrom(published, JuceKit::Edit::untracked);

    ornament.removeChild(ornament.getChildWithName(ValueTreeIdentifiers::PublishedOrnament), JuceKit::Edit::untracked);
    ornament.appendChild(record, JuceKit::Edit::untracked);

    return true;
}

bool PublishedLibraries::holdsOtherVersion(const juce::ValueTree& ornament)
{
    const juce::ValueTree patchLibrary = ornament.getParent();
    const juce::ValueTree basedOn      = ornament.getChildWithName(ValueTreeIdentifiers::PublishedOrnament);

    const LibraryProperties libraryInfo(patchLibrary);

    const OrnamentProperties ornamentInfo(ornament);

    const juce::String libraryUid  = libraryInfo.libraryUid;
    const juce::String ornamentUid = ornamentInfo.ornamentUid;

    juce::ValueTree comparable {ValueTreeIdentifiers::PublishedOrnament};

    rescan();

    const juce::ValueTree library   = libraries.getChildWithProperty(ValueTreeIdentifiers::LibraryUid, libraryUid);
    const juce::ValueTree published = library.getChildWithProperty(ValueTreeIdentifiers::OrnamentUid, ornamentUid);

    comparable.copyPropertiesAndChildrenFrom(published, JuceKit::Edit::untracked);

    return published.isValid() && ! comparable.isEquivalentTo(basedOn);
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
        if (! saveImportedLibrary(library)) {
            return {};
        }

        return library;
    }

    const juce::File target = folder.getNonexistentChildFile(source.getFileName(), "", false);

    if (! folder.createDirectory().wasOk()) {
        return {};
    }

    if (! source.copyDirectoryTo(target)) {
        target.deleteRecursively();

        return {};
    }

    importedFolder.folder      = target;
    importedFolder.savedAt     = newestChange(target);
    libraryFolders[libraryUid] = importedFolder;

    libraries.appendChild(library, JuceKit::Edit::untracked);

    return library;
}

bool PublishedLibraries::saveLibraryInfo(const juce::ValueTree& library, LibraryFolder& libraryFolder)
{
    const LibraryProperties properties(library);

    const juce::String libraryName = properties.libraryName;

    juce::String folderName = juce::File::createLegalFileName(libraryName.trim());

    juce::ValueTree libraryInfo {ValueTreeIdentifiers::OrnamentLibrary};

    juce::MemoryOutputStream infoText;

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

    libraryInfo.copyPropertiesFrom(library, JuceKit::Edit::untracked);

    const juce::File infoFile = libraryFolder.folder.getChildFile(libraryInfoFileName);

    const std::unique_ptr<juce::XmlElement> infoXml = libraryInfo.createXml();

    infoXml->writeTo(infoText, {});

    const juce::MemoryBlock infoBytes = infoText.getMemoryBlock();

    return JuceKit::replaceFile(infoFile, infoBytes);
}

bool PublishedLibraries::saveImportedLibrary(const juce::ValueTree& library)
{
    LibraryFolder importedFolder;

    const LibraryProperties properties(library);

    const juce::String libraryUid = properties.libraryUid;

    bool isSaved = saveLibraryInfo(library, importedFolder);

    for (int index = 0; isSaved && index < library.getNumChildren(); ++index) {
        isSaved = saveOrnamentFile(library.getChild(index), index, importedFolder);
    }

    if (! isSaved) {
        importedFolder.folder.deleteRecursively();

        return false;
    }

    importedFolder.savedAt     = newestChange(importedFolder.folder);
    libraryFolders[libraryUid] = importedFolder;

    libraries.appendChild(library, JuceKit::Edit::untracked);

    return true;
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

    juce::MemoryOutputStream ornamentText;

    if (fileName.isEmpty()) {
        fileName = "Ornament";
    }

    if (previousName.isEmpty() || ornamentFile.savedName != ornamentName) {
        targetName = libraryFolder.folder.getNonexistentChildFile(fileName, ornamentExtension, false).getFileName();
    }

    xml->setAttribute(ValueTreeIdentifiers::OrnamentIndex, index);

    xml->writeTo(ornamentText, {});

    const juce::File targetFile = libraryFolder.folder.getChildFile(targetName);

    const juce::MemoryBlock ornamentBytes = ornamentText.getMemoryBlock();

    if (! JuceKit::replaceFile(targetFile, ornamentBytes)) {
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

        figure.copyPropertiesAndChildrenFrom(legacyFigure, JuceKit::Edit::untracked);

        ornament.removeChild(legacyFigure, JuceKit::Edit::untracked);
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
    const std::unique_ptr<juce::XmlElement> infoXml = juce::parseXML(directory.getChildFile(libraryInfoFileName).loadFileAsString());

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

    library.removeAllChildren(JuceKit::Edit::untracked);

    fileList.sort();

    std::vector<juce::ValueTree> ornaments = readOrnamentFiles(fileList, libraryFolder);

    std::stable_sort(ornaments.begin(), ornaments.end(), [](const juce::ValueTree& first, const juce::ValueTree& second) {
        const OrnamentProperties firstInfo(first);
        const OrnamentProperties secondInfo(second);

        return firstInfo.listIndex < secondInfo.listIndex;
    });

    for (juce::ValueTree& ornament : ornaments) {
        OrnamentProperties ornamentInfo(ornament);

        ornamentInfo.listIndex.resetToDefault(JuceKit::Edit::untracked);

        library.appendChild(ornament, JuceKit::Edit::untracked);
    }

    takePublishedFigures(library);

    libraryFolder.folder    = directory;
    libraryFolder.savedAt   = newestChange(directory);
    libraryFolder.savedName = properties.libraryName;

    return library;
}

juce::ValueTree PublishedLibraries::readLibraryFile(const juce::File& file)
{
    const std::unique_ptr<juce::XmlElement> xml = juce::parseXML(file.loadFileAsString());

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
            library.removeChild(index, JuceKit::Edit::untracked);
        }
    }

    takePublishedFigures(library);

    return library;
}

std::vector<juce::ValueTree> PublishedLibraries::readOrnamentFiles(const juce::Array<juce::File>& fileList, LibraryFolder& libraryFolder)
{
    std::vector<juce::ValueTree> ornaments;

    for (const juce::File& file : fileList) {
        const std::unique_ptr<juce::XmlElement> xml = juce::parseXML(file.loadFileAsString());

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
