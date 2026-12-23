module SequenceTree.Processor;

const juce::Identifier ValueTreeIdentifiers::PluginState            {"PluginState"};
const juce::Identifier ValueTreeIdentifiers::SchemaVersion          {"SchemaVersion"};
const juce::Identifier ValueTreeIdentifiers::Parameter              {"PARAM"};
const juce::Identifier ValueTreeIdentifiers::NodeMap                {"NodeMap"};
const juce::Identifier ValueTreeIdentifiers::Patch                  {"Patch"};
const juce::Identifier ValueTreeIdentifiers::PatchName              {"PatchName"};
const juce::Identifier ValueTreeIdentifiers::PatchFile              {"PatchFile"};
const juce::Identifier ValueTreeIdentifiers::CanvasSettings         {"CanvasSettings"};
const juce::Identifier ValueTreeIdentifiers::GraphGridMultiplier    {"GraphGridMultiplier"};
const juce::Identifier ValueTreeIdentifiers::OrnamentGridMultiplier {"OrnamentGridMultiplier"};

const juce::Identifier ValueTreeIdentifiers::RootNodeData         {"RootNodeData"};
const juce::Identifier ValueTreeIdentifiers::ModulatorRootData    {"ModulatorRootData"};
const juce::Identifier ValueTreeIdentifiers::EncapsulatorData     {"EncapsulatorData"};
const juce::Identifier ValueTreeIdentifiers::NodeData             {"NodeData"};
const juce::Identifier ValueTreeIdentifiers::AlternativeNodeData  {"AlternativeNodeData"};
const juce::Identifier ValueTreeIdentifiers::TraversalFlagData    {"TraversalFlagData"};
const juce::Identifier ValueTreeIdentifiers::ModulatorData        {"ModulatorData"};
const juce::Identifier ValueTreeIdentifiers::AlternativeModulatorData {"AlternativeModulatorData"};

const juce::Identifier ValueTreeIdentifiers::EncapsulatedIds      {"EncapsulatedIds"};
const juce::Identifier ValueTreeIdentifiers::EncapsulatorId       {"EncapsulatorId"};
const juce::Identifier ValueTreeIdentifiers::EncapsulatorLabel    {"EncapsulatorLabel"};

const juce::Identifier ValueTreeIdentifiers::SelectionClipboard   {"SelectionClipboard"};

const juce::Identifier ValueTreeIdentifiers::MidiNotesData        {"MidiNotesData"};
const juce::Identifier ValueTreeIdentifiers::MidiNoteData         {"MidiNoteData"};

const juce::Identifier ValueTreeIdentifiers::ArrowType            {"ArrowType"};
const juce::Identifier ValueTreeIdentifiers::ArrowXBinding        {"ArrowXBinding"};
const juce::Identifier ValueTreeIdentifiers::ArrowYBinding        {"ArrowYBinding"};
const juce::Identifier ValueTreeIdentifiers::ArrowXMillisecondsPerSpace {"ArrowXMillisecondsPerSpace"};
const juce::Identifier ValueTreeIdentifiers::ArrowYMillisecondsPerSpace {"ArrowYMillisecondsPerSpace"};
const juce::Identifier ValueTreeIdentifiers::ArrowXSemitonesPerSpace    {"ArrowXSemitonesPerSpace"};
const juce::Identifier ValueTreeIdentifiers::ArrowYSemitonesPerSpace    {"ArrowYSemitonesPerSpace"};
const juce::Identifier ValueTreeIdentifiers::LegacyArrowXMultiplier     {"ArrowXMultiplier"};
const juce::Identifier ValueTreeIdentifiers::LegacyArrowYMultiplier     {"ArrowYMultiplier"};
const juce::Identifier ValueTreeIdentifiers::ArrowPitchOffset     {"ArrowPitchOffset"};
const juce::Identifier ValueTreeIdentifiers::ArrowXTarget         {"ArrowXTarget"};
const juce::Identifier ValueTreeIdentifiers::ArrowYTarget         {"ArrowYTarget"};
const juce::Identifier ValueTreeIdentifiers::ArrowDuration         {"ArrowDuration"};
const juce::Identifier ValueTreeIdentifiers::ArrowDurationRatio    {"ArrowDurationRatio"};
const juce::Identifier ValueTreeIdentifiers::ArrowSync             {"ArrowSync"};

const juce::Identifier ValueTreeIdentifiers::RootNodeId           {"RootNodeId"};

const juce::Identifier ValueTreeIdentifiers::NodeId               {"NodeId"};

const juce::Identifier ValueTreeIdentifiers::CountLimit           {"CountLimit"};
const juce::Identifier ValueTreeIdentifiers::TriggerLimit         {"TriggerLimit"};
const juce::Identifier ValueTreeIdentifiers::SwitchCountLimit     {"SwitchCountLimit"};
const juce::Identifier ValueTreeIdentifiers::LoopLimit            {"LoopLimit"};
const juce::Identifier ValueTreeIdentifiers::SubLoopCountLimit    {"SubLoopCountLimit"};

const juce::Identifier ValueTreeIdentifiers::RepeatValue          {"RepeatValue"};
const juce::Identifier ValueTreeIdentifiers::Probability          {"Probability"};

const juce::Identifier ValueTreeIdentifiers::Radius               {"Radius"};
const juce::Identifier ValueTreeIdentifiers::NodeColour           {"NodeColour"};

const juce::Identifier ValueTreeIdentifiers::MidiPitch            {"MidiPitch"};
const juce::Identifier ValueTreeIdentifiers::MidiVelocity         {"MidiVelocity"};
const juce::Identifier ValueTreeIdentifiers::MidiDuration         {"MidiDuration"};
const juce::Identifier ValueTreeIdentifiers::MidiChannel          {"MidiChannel"};

const juce::Identifier ValueTreeIdentifiers::ModAmount            {"ModAmount"};

const juce::Identifier ValueTreeIdentifiers::TraversalData        {"TraversalData"};
const juce::Identifier ValueTreeIdentifiers::TraversalId          {"TraversalId"};
const juce::Identifier ValueTreeIdentifiers::TraversalInstance    {"TraversalInstance"};
const juce::Identifier ValueTreeIdentifiers::TraversalFlagValue   {"TraversalFlagValue"};
const juce::Identifier ValueTreeIdentifiers::TempoMultiplier      {"TempoMultiplier"};
const juce::Identifier ValueTreeIdentifiers::TraversalColour      {"TraversalColour"};
const juce::Identifier ValueTreeIdentifiers::TraversalChannel     {"TraversalChannel"};
const juce::Identifier ValueTreeIdentifiers::TraversalTranspose   {"TraversalTranspose"};
const juce::Identifier ValueTreeIdentifiers::TraversalVelocity    {"TraversalVelocity"};
const juce::Identifier ValueTreeIdentifiers::TraversalChildrenIds {"TraversalChildrenIds"};
const juce::Identifier ValueTreeIdentifiers::DisabledTraversalIds {"DisabledTraversalIds"};
const juce::Identifier ValueTreeIdentifiers::TraversalMap         {"TraversalMap"};

const juce::Identifier ValueTreeIdentifiers::TraversalRules       {"TraversalRules"};
const juce::Identifier ValueTreeIdentifiers::TraversalRuleData    {"TraversalRuleData"};
const juce::Identifier ValueTreeIdentifiers::TraversalRuleFolders {"TraversalRuleFolders"};
const juce::Identifier ValueTreeIdentifiers::TraversalRuleFolder  {"TraversalRuleFolder"};

const juce::Identifier ValueTreeIdentifiers::RuleName             {"RuleName"};
const juce::Identifier ValueTreeIdentifiers::RuleSource           {"RuleSource"};
const juce::Identifier ValueTreeIdentifiers::RuleFolderId         {"RuleFolderId"};
const juce::Identifier ValueTreeIdentifiers::ActiveRuleId         {"ActiveRuleId"};

const juce::Identifier ValueTreeIdentifiers::FolderId             {"FolderId"};
const juce::Identifier ValueTreeIdentifiers::FolderName           {"FolderName"};
const juce::Identifier ValueTreeIdentifiers::FolderParentId       {"FolderParentId"};

const juce::Identifier ValueTreeIdentifiers::OrnamentLibraries    {"OrnamentLibraries"};
const juce::Identifier ValueTreeIdentifiers::OrnamentLibrary      {"OrnamentLibrary"};
const juce::Identifier ValueTreeIdentifiers::LibraryUid           {"LibraryUid"};
const juce::Identifier ValueTreeIdentifiers::LibraryName          {"LibraryName"};

const juce::Identifier ValueTreeIdentifiers::OrnamentData         {"OrnamentData"};
const juce::Identifier ValueTreeIdentifiers::OrnamentFigure       {"OrnamentFigure"};
const juce::Identifier ValueTreeIdentifiers::PublishedFigure      {"PublishedFigure"};
const juce::Identifier ValueTreeIdentifiers::PublishedOrnament    {"PublishedOrnament"};
const juce::Identifier ValueTreeIdentifiers::OrnamentNoteData     {"OrnamentNoteData"};

const juce::Identifier ValueTreeIdentifiers::OrnamentUid          {"OrnamentUid"};
const juce::Identifier ValueTreeIdentifiers::OrnamentName         {"OrnamentName"};
const juce::Identifier ValueTreeIdentifiers::OrnamentSymbol       {"OrnamentSymbol"};
const juce::Identifier ValueTreeIdentifiers::OrnamentOffset       {"OrnamentOffset"};
const juce::Identifier ValueTreeIdentifiers::OrnamentVelocity     {"OrnamentVelocity"};
const juce::Identifier ValueTreeIdentifiers::ActiveOrnamentUid    {"ActiveOrnamentUid"};
const juce::Identifier ValueTreeIdentifiers::OrnamentIndex        {"OrnamentIndex"};
const juce::Identifier ValueTreeIdentifiers::LegacyLibrariesImported {"LegacyLibrariesImported"};
const juce::Identifier ValueTreeIdentifiers::NextFigureNodeId     {"NextFigureNodeId"};
const juce::Identifier ValueTreeIdentifiers::OrnamentHostId       {"OrnamentHostId"};
