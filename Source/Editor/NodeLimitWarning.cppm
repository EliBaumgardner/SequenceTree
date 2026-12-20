export module SequenceTree.Editor:NodeLimitWarning;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;

/*
    NodeLimitWarning alerts the user when the graph contains more playable nodes than NodeRowSlab
    can track. NodeRowSlab tracks fewer nodes for note previews than for playback. Past the preview
    limit, a preview set to a count above 1 may take a different branch than playback takes on that
    visit. Past the playback limit, playback may stop updating some visit counts, so branches that
    depend on those counts may never play.

    NodeLimitWarning::handleAsyncUpdate counts nodes after graph changes. When the count passes a
    limit it has not yet warned about, it shows one dialog about the higher limit passed. It warns
    about a limit again only after the count has dropped below it.
*/

class NodeLimitWarning : private juce::ValueTree::Listener, private juce::AsyncUpdater
{
public:

    NodeLimitWarning(GraphState& graphState, juce::Component& target);
    ~NodeLimitWarning() override;

private:

    void handleAsyncUpdate() override;

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;

    int countPlayableNodes() const;

    enum class NodeLimit { None, Preview, Playback };

    GraphState&      graphState;
    juce::Component& target;

    NodeLimit warnedLimit = NodeLimit::None;
};
