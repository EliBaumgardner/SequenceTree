import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("an ornament's figure plays its chain in order, each step weighted by its arrow's length", "[ornament]")
{
    OrnamentLibraries libraries;

    const juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));

    REQUIRE(steps.size() == 2);

    CHECK(steps[0].kind            == OrnamentInfo::NodeKind::Note);
    CHECK(steps[0].offset          == -1);
    CHECK(steps[0].velocityPercent == 70);
    CHECK(steps[0].durationWeight  == 250);
    CHECK(steps[1].kind            == OrnamentInfo::NodeKind::Host);
    CHECK(steps[1].offset          == 0);
    CHECK(steps[1].velocityPercent == 100);
    CHECK(steps[1].durationWeight  == 500);
}

TEST_CASE("a figure note saved with an offset or a velocity outside its range plays inside it", "[ornament]")
{
    OrnamentLibraries libraries;

    const juce::ValueTree ornament = buildLowerGrace(libraries, {});
    const juce::ValueTree figure   = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::ValueTree graceNote = figure.getChildWithProperty(ValueTreeIdentifiers::OrnamentVelocity, 70);

    REQUIRE(graceNote.isValid());

    graceNote.setProperty(ValueTreeIdentifiers::OrnamentOffset,   -90, nullptr);
    graceNote.setProperty(ValueTreeIdentifiers::OrnamentVelocity, 900, nullptr);

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(figure);

    REQUIRE(steps.size() == 2);

    CHECK(steps[0].offset          == -48);
    CHECK(steps[0].velocityPercent == 200);
}

TEST_CASE("a node added to the chain does not get a dangling arrow and assumes the duration of the node before it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = libraries.addOrnament({}, JuceKit::Edit::untracked);

    const juce::ValueTree first = OrnamentFigure::addNode(ornament, std::nullopt, { 0, 0 }, JuceKit::Edit::untracked);

    const int firstId = first.getProperty(JuceKit::CanvasIdentifiers::Id);

    CHECK(! first.getChildWithName(JuceKit::CanvasIdentifiers::DanglingArrows).isValid());

    const juce::ValueTree second = OrnamentFigure::addNode(ornament, firstId, { 150, 50 }, JuceKit::Edit::untracked);

    const int secondId = second.getProperty(JuceKit::CanvasIdentifiers::Id);

    CHECK(! second.getChildWithName(JuceKit::CanvasIdentifiers::DanglingArrows).isValid());

    const std::vector<OrnamentInfo::Step> initialSteps = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));

    REQUIRE(initialSteps.size() == 2);

    CHECK(initialSteps[0].durationWeight == 375);
    CHECK(initialSteps[1].durationWeight == 375);

    OrnamentFigure::addDanglingArrow(ornament, secondId, { 200, 0 }, JuceKit::Edit::untracked);

    const std::vector<OrnamentInfo::Step> stepsWithDangling = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));

    REQUIRE(stepsWithDangling.size() == 2);

    CHECK(stepsWithDangling[0].durationWeight == 375);
    CHECK(stepsWithDangling[1].durationWeight == 500);

    OrnamentFigure::removeDanglingArrow(ornament, JuceKit::Edit::untracked);

    const std::vector<OrnamentInfo::Step> stepsAfterRemoval = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));

    REQUIRE(stepsAfterRemoval.size() == 2);

    CHECK(stepsAfterRemoval[0].durationWeight == 375);
    CHECK(stepsAfterRemoval[1].durationWeight == 375);
}

TEST_CASE("a figure stays one chain", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const int noteId = figure.getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int hostId = figure.getChild(1).getProperty(JuceKit::CanvasIdentifiers::Id);

    CHECK(! OrnamentFigure::addNode(ornament, noteId, { 50, 0 }, JuceKit::Edit::untracked).isValid());
    CHECK(! OrnamentFigure::addNode(ornament, std::nullopt, { 0, 100 }, JuceKit::Edit::untracked).isValid());
    CHECK(OrnamentFigure::addNode(ornament, hostId, { 300, 0 }, JuceKit::Edit::untracked).isValid());
    CHECK(figure.getNumChildren() == 3);
}

TEST_CASE("the host is a mark one node carries: picking another node moves it, picking the host again clears it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::UndoManager undoManager;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});
    juce::ValueTree figure   = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const int noteId = figure.getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id);
    const int hostId = figure.getChild(1).getProperty(JuceKit::CanvasIdentifiers::Id);

    OrnamentFigure::toggleHost(ornament, noteId, JuceKit::Edit::untracked);

    const std::vector<OrnamentInfo::Step> moved = OrnamentFigure::steps(figure);

    REQUIRE(moved.size() == 2);

    CHECK(moved[0].kind == OrnamentInfo::NodeKind::Host);
    CHECK(moved[1].kind == OrnamentInfo::NodeKind::Note);
    CHECK(OrnamentFigure::isComplete(ornament));

    OrnamentFigure::toggleHost(ornament, noteId, JuceKit::Edit::untracked);

    CHECK(static_cast<int>(figure.getProperty(ValueTreeIdentifiers::OrnamentHostId)) == OrnamentInfo::noHostId);
    CHECK(! OrnamentFigure::isComplete(ornament));

    OrnamentFigure::toggleHost(ornament, hostId, JuceKit::Edit::untracked);

    OrnamentFigure::removeNode(ornament, hostId, JuceKit::Edit::join(undoManager));

    CHECK(static_cast<int>(figure.getProperty(ValueTreeIdentifiers::OrnamentHostId)) == OrnamentInfo::noHostId);

    undoManager.undo();

    CHECK(static_cast<int>(figure.getProperty(ValueTreeIdentifiers::OrnamentHostId)) == hostId);
    CHECK(OrnamentFigure::isComplete(ornament));
}

TEST_CASE("removing the middle of three nodes joins its neighbours", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = libraries.addOrnament({}, JuceKit::Edit::untracked);

    const juce::ValueTree first  = OrnamentFigure::addNode(ornament, std::nullopt, { 0, 0 }, JuceKit::Edit::untracked);
    const juce::ValueTree middle = OrnamentFigure::addNode(ornament, first.getProperty(JuceKit::CanvasIdentifiers::Id), { 100, 0 }, JuceKit::Edit::untracked);
    const juce::ValueTree last   = OrnamentFigure::addNode(ornament, middle.getProperty(JuceKit::CanvasIdentifiers::Id), { 300, 0 }, JuceKit::Edit::untracked);

    OrnamentFigure::toggleHost(ornament, last.getProperty(JuceKit::CanvasIdentifiers::Id), JuceKit::Edit::untracked);

    OrnamentFigure::removeNode(ornament, middle.getProperty(JuceKit::CanvasIdentifiers::Id), JuceKit::Edit::untracked);

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));

    REQUIRE(steps.size() == 2);

    CHECK(first.getChildWithName(JuceKit::CanvasIdentifiers::NodeChildrenIds).getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id) == last.getProperty(JuceKit::CanvasIdentifiers::Id));
    CHECK(steps[0].durationWeight == 750);
    CHECK(steps[1].kind           == OrnamentInfo::NodeKind::Host);
    CHECK(steps[1].durationWeight == 750);
}

TEST_CASE("removing the last node hands its length to the node before it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);
    const juce::ValueTree note   = figure.getChild(0);

    OrnamentFigure::removeNode(ornament, figure.getChild(1).getProperty(JuceKit::CanvasIdentifiers::Id), JuceKit::Edit::untracked);

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(figure);

    REQUIRE(steps.size() == 1);

    CHECK(note.getChildWithName(JuceKit::CanvasIdentifiers::NodeChildrenIds).getNumChildren() == 0);
    CHECK(steps[0].durationWeight == 500);
}

TEST_CASE("moving the host sideways retimes the arrow that reaches it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    OrnamentFigure::setNodePosition(ornament, figure.getChild(1).getProperty(JuceKit::CanvasIdentifiers::Id), { 150, 0 }, JuceKit::Edit::untracked);

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(figure);

    REQUIRE(steps.size() == 2);

    CHECK(steps[0].durationWeight == 375);
    CHECK(steps[1].durationWeight == 500);
}

TEST_CASE("moving a node to another row shifts only its own offset", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);
    const juce::ValueTree note   = figure.getChild(0);
    const juce::ValueTree host   = figure.getChild(1);

    OrnamentFigure::setNodePosition(ornament, note.getProperty(JuceKit::CanvasIdentifiers::Id), { 0, -10 }, JuceKit::Edit::untracked);

    CHECK(note.getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(-1));

    OrnamentFigure::setNodePosition(ornament, note.getProperty(JuceKit::CanvasIdentifiers::Id), { 0, -100 }, JuceKit::Edit::untracked);

    CHECK(note.getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(1));
    CHECK(host.getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(0));
}

TEST_CASE("moving a node carries the nodes after it, so the arrows after it keep their lengths", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);
    const juce::ValueTree host   = figure.getChild(1);

    OrnamentFigure::setNodePosition(ornament, figure.getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id), { 50, -100 }, JuceKit::Edit::untracked);

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(figure);

    REQUIRE(steps.size() == 2);

    CHECK(host.getProperty(JuceKit::CanvasIdentifiers::XPosition)          == juce::var(150));
    CHECK(host.getProperty(JuceKit::CanvasIdentifiers::YPosition)          == juce::var(-100));
    CHECK(host.getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(0));
    CHECK(steps[0].durationWeight == 250);
    CHECK(steps[1].durationWeight == 500);
}

TEST_CASE("moving a node clears a typed duration on the arrow into it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::ValueTree connection = figure.getChild(0).getChildWithName(JuceKit::CanvasIdentifiers::NodeChildrenIds).getChild(0);

    connection.setProperty(ValueTreeIdentifiers::ArrowDuration, 300, nullptr);

    REQUIRE(OrnamentFigure::steps(figure)[0].durationWeight == 300);

    OrnamentFigure::setNodePosition(ornament, figure.getChild(1).getProperty(JuceKit::CanvasIdentifiers::Id), { 150, 0 }, JuceKit::Edit::untracked);

    CHECK(OrnamentFigure::steps(figure)[0].durationWeight == 375);
}

TEST_CASE("moving a node keeps a typed duration on the arrows that move with it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::ValueTree connection = figure.getChild(0).getChildWithName(JuceKit::CanvasIdentifiers::NodeChildrenIds).getChild(0);

    connection.setProperty(ValueTreeIdentifiers::ArrowDuration, 300, nullptr);

    OrnamentFigure::setNodePosition(ornament, figure.getChild(0).getProperty(JuceKit::CanvasIdentifiers::Id), { 50, 0 }, JuceKit::Edit::untracked);

    CHECK(OrnamentFigure::steps(figure)[0].durationWeight == 300);
}

TEST_CASE("moving a node in a figure whose chain loops back on itself moves each node once and returns", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);
    const juce::ValueTree note   = figure.getChild(0);

    juce::ValueTree host = figure.getChild(1);
    juce::ValueTree loopBack { ValueTreeIdentifiers::NodeId };

    const int noteId = note.getProperty(JuceKit::CanvasIdentifiers::Id);

    loopBack.setProperty(JuceKit::CanvasIdentifiers::Id, noteId, nullptr);

    host.getOrCreateChildWithName(JuceKit::CanvasIdentifiers::NodeChildrenIds, nullptr).addChild(loopBack, -1, nullptr);

    OrnamentFigure::setNodePosition(ornament, noteId, { 50, 0 }, JuceKit::Edit::untracked);

    CHECK(note.getProperty(JuceKit::CanvasIdentifiers::XPosition) == juce::var(50));
    CHECK(host.getProperty(JuceKit::CanvasIdentifiers::XPosition) == juce::var(150));
}
