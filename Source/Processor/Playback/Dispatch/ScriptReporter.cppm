export module SequenceTree.Processor:ScriptReporter;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeWriter;

/*
    ScriptReporter sends a running rule's printed lines and errors to the editor. During branch
    selection a script can report its choice but cannot move the voice or play a note. Moving the
    voice would ask the rule to choose again before it had returned its first answer.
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
