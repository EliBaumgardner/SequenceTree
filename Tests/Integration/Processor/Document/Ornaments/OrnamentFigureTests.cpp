import "Libraries/JuceProcessor.h";
import "Support/Catch2.h";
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

TEST_CASE("a node added to the chain does not get a dangling arrow and assumes the duration of the node before it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = libraries.addOrnament({}, nullptr);

    const juce::ValueTree first = OrnamentFigure::addNode(ornament, std::nullopt, { 0, 0 }, nullptr);

    const int firstId = first.getProperty(KitUI::CanvasIdentifiers::Id);

    CHECK(! first.getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows).isValid());

    const juce::ValueTree second = OrnamentFigure::addNode(ornament, firstId, { 150, 50 }, nullptr);

    const int secondId = second.getProperty(KitUI::CanvasIdentifiers::Id);

    CHECK(! second.getChildWithName(KitUI::CanvasIdentifiers::DanglingArrows).isValid());

    const std::vector<OrnamentInfo::Step> initialSteps = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));

    REQUIRE(initialSteps.size() == 2);

    CHECK(initialSteps[0].durationWeight == 375);
    CHECK(initialSteps[1].durationWeight == 375);

    OrnamentFigure::addDanglingArrow(ornament, secondId, { 200, 0 }, nullptr);

    const std::vector<OrnamentInfo::Step> stepsWithDangling = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));

    REQUIRE(stepsWithDangling.size() == 2);

    CHECK(stepsWithDangling[0].durationWeight == 375);
    CHECK(stepsWithDangling[1].durationWeight == 500);

    OrnamentFigure::removeDanglingArrow(ornament, nullptr);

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

    const int noteId = figure.getChild(0).getProperty(KitUI::CanvasIdentifiers::Id);
    const int hostId = figure.getChild(1).getProperty(KitUI::CanvasIdentifiers::Id);

    CHECK(! OrnamentFigure::addNode(ornament, noteId, { 50, 0 }, nullptr).isValid());
    CHECK(! OrnamentFigure::addNode(ornament, std::nullopt, { 0, 100 }, nullptr).isValid());
    CHECK(OrnamentFigure::addNode(ornament, hostId, { 300, 0 }, nullptr).isValid());
    CHECK(figure.getNumChildren() == 3);
}

TEST_CASE("the host is a mark one node carries: picking another node moves it, picking the host again clears it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::UndoManager undoManager;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});
    juce::ValueTree figure   = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    const int noteId = figure.getChild(0).getProperty(KitUI::CanvasIdentifiers::Id);
    const int hostId = figure.getChild(1).getProperty(KitUI::CanvasIdentifiers::Id);

    OrnamentFigure::toggleHost(ornament, noteId, nullptr);

    const std::vector<OrnamentInfo::Step> moved = OrnamentFigure::steps(figure);

    REQUIRE(moved.size() == 2);

    CHECK(moved[0].kind == OrnamentInfo::NodeKind::Host);
    CHECK(moved[1].kind == OrnamentInfo::NodeKind::Note);
    CHECK(OrnamentFigure::isComplete(ornament));

    OrnamentFigure::toggleHost(ornament, noteId, nullptr);

    CHECK(static_cast<int>(figure.getProperty(ValueTreeIdentifiers::OrnamentHostId)) == OrnamentFigure::noHostId);
    CHECK(! OrnamentFigure::isComplete(ornament));

    OrnamentFigure::toggleHost(ornament, hostId, nullptr);

    OrnamentFigure::removeNode(ornament, hostId, &undoManager);

    CHECK(static_cast<int>(figure.getProperty(ValueTreeIdentifiers::OrnamentHostId)) == OrnamentFigure::noHostId);

    undoManager.undo();

    CHECK(static_cast<int>(figure.getProperty(ValueTreeIdentifiers::OrnamentHostId)) == hostId);
    CHECK(OrnamentFigure::isComplete(ornament));
}

TEST_CASE("removing the middle of three nodes joins its neighbours", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = libraries.addOrnament({}, nullptr);

    const juce::ValueTree first  = OrnamentFigure::addNode(ornament, std::nullopt, { 0, 0 }, nullptr);
    const juce::ValueTree middle = OrnamentFigure::addNode(ornament, first.getProperty(KitUI::CanvasIdentifiers::Id), { 100, 0 }, nullptr);
    const juce::ValueTree last   = OrnamentFigure::addNode(ornament, middle.getProperty(KitUI::CanvasIdentifiers::Id), { 300, 0 }, nullptr);

    OrnamentFigure::toggleHost(ornament, last.getProperty(KitUI::CanvasIdentifiers::Id), nullptr);

    OrnamentFigure::removeNode(ornament, middle.getProperty(KitUI::CanvasIdentifiers::Id), nullptr);

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure));

    REQUIRE(steps.size() == 2);

    CHECK(first.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getChild(0).getProperty(KitUI::CanvasIdentifiers::Id) == last.getProperty(KitUI::CanvasIdentifiers::Id));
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

    OrnamentFigure::removeNode(ornament, figure.getChild(1).getProperty(KitUI::CanvasIdentifiers::Id), nullptr);

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(figure);

    REQUIRE(steps.size() == 1);

    CHECK(note.getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getNumChildren() == 0);
    CHECK(steps[0].durationWeight == 500);
}

TEST_CASE("moving the host sideways retimes the arrow that reaches it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    OrnamentFigure::setNodePosition(ornament, figure.getChild(1).getProperty(KitUI::CanvasIdentifiers::Id), { 150, 0 }, nullptr);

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

    OrnamentFigure::setNodePosition(ornament, note.getProperty(KitUI::CanvasIdentifiers::Id), { 0, -10 }, nullptr);

    CHECK(note.getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(-1));

    OrnamentFigure::setNodePosition(ornament, note.getProperty(KitUI::CanvasIdentifiers::Id), { 0, -100 }, nullptr);

    CHECK(note.getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(1));
    CHECK(host.getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(0));
}

TEST_CASE("moving a node carries the nodes after it, so the arrows after it keep their lengths", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);
    const juce::ValueTree host   = figure.getChild(1);

    OrnamentFigure::setNodePosition(ornament, figure.getChild(0).getProperty(KitUI::CanvasIdentifiers::Id), { 50, -100 }, nullptr);

    const std::vector<OrnamentInfo::Step> steps = OrnamentFigure::steps(figure);

    REQUIRE(steps.size() == 2);

    CHECK(host.getProperty(KitUI::CanvasIdentifiers::XPosition)          == juce::var(150));
    CHECK(host.getProperty(KitUI::CanvasIdentifiers::YPosition)          == juce::var(-100));
    CHECK(host.getProperty(ValueTreeIdentifiers::OrnamentOffset) == juce::var(0));
    CHECK(steps[0].durationWeight == 250);
    CHECK(steps[1].durationWeight == 500);
}

TEST_CASE("moving a node clears a typed duration on the arrow into it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::ValueTree connection = figure.getChild(0).getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getChild(0);

    connection.setProperty(ValueTreeIdentifiers::ArrowDuration, 300, nullptr);

    REQUIRE(OrnamentFigure::steps(figure)[0].durationWeight == 300);

    OrnamentFigure::setNodePosition(ornament, figure.getChild(1).getProperty(KitUI::CanvasIdentifiers::Id), { 150, 0 }, nullptr);

    CHECK(OrnamentFigure::steps(figure)[0].durationWeight == 375);
}

TEST_CASE("moving a node keeps a typed duration on the arrows that move with it", "[ornament]")
{
    OrnamentLibraries libraries;

    juce::ValueTree ornament = buildLowerGrace(libraries, {});

    const juce::ValueTree figure = ornament.getChildWithName(ValueTreeIdentifiers::OrnamentFigure);

    juce::ValueTree connection = figure.getChild(0).getChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds).getChild(0);

    connection.setProperty(ValueTreeIdentifiers::ArrowDuration, 300, nullptr);

    OrnamentFigure::setNodePosition(ornament, figure.getChild(0).getProperty(KitUI::CanvasIdentifiers::Id), { 50, 0 }, nullptr);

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

    const int noteId = note.getProperty(KitUI::CanvasIdentifiers::Id);

    loopBack.setProperty(KitUI::CanvasIdentifiers::Id, noteId, nullptr);

    host.getOrCreateChildWithName(KitUI::CanvasIdentifiers::NodeChildrenIds, nullptr).addChild(loopBack, -1, nullptr);

    OrnamentFigure::setNodePosition(ornament, noteId, { 50, 0 }, nullptr);

    CHECK(note.getProperty(KitUI::CanvasIdentifiers::XPosition) == juce::var(50));
    CHECK(host.getProperty(KitUI::CanvasIdentifiers::XPosition) == juce::var(150));
}
