export module SequenceTree.Processor:ScriptReporter;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeWriter;

/*
    ScriptReporter sends a traversal script's printed text and faults through AudioUIBridge to the
    Console and Errors panes of the rules window. Each report identifies the traversal that ran
    the script.

    TraversalSession uses ScriptReporter for calls that may report results but cannot advance
    playback or play a note. TraversalStepper provides those additional operations while running a
    script's main function. ScriptReporter's advance answers AdvanceRefused, so a global advance()
    inside Traversal.advance or Traversal.init returns nil and leaves current where it is.

    ScriptReporter runs on the audio thread, inside the script call it reports on.
*/

export class ScriptReporter : public ScriptHost
{
public:

    explicit ScriptReporter(BridgeWriter& writer);

    AdvanceResult advance(int steps) noexcept [[clang::nonblocking]] override;

    double noteDuration(NodeInfo::Id nodeId) noexcept [[clang::nonblocking]] override;

    void playNote   (const ScriptNote& note)          noexcept [[clang::nonblocking]] override;
    void logConsole (const ScriptConsoleEvent& event) noexcept [[clang::nonblocking]] override;
    void reportFault(const ScriptFault& fault)        noexcept [[clang::nonblocking]] override;

    BridgeWriter& writer;

    std::optional<int> runId {};
    std::optional<int> traversalId {};
};
