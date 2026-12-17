#include <ArsNovaUI/Terminal/PtySession.h>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <fcntl.h>
#include <signal.h>
#include <string>
#include <thread>
#include <unistd.h>

static constexpr int attempts      = 300;
static constexpr int attemptWaitMs = 10;

static void waitForExit(ArsNovaUI::PtySession& session)
{
    for (int attempt = 0; attempt < attempts && session.running; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(attemptWaitMs));
    }
}

static std::string waitForOutput(ArsNovaUI::PtySession& session, const std::string& expected)
{
    std::string collected;

    for (int attempt = 0; attempt < attempts && collected.find(expected) == std::string::npos; ++attempt) {
        collected += session.takeOutput();

        std::this_thread::sleep_for(std::chrono::milliseconds(attemptWaitMs));
    }

    return collected;
}

TEST_CASE("a pty session runs a program on a terminal and reads what it prints", "[pty]")
{
    ArsNovaUI::PtySession session;

    ArsNovaUI::PtySession::Launch launch;

    launch.program   = "/bin/sh";
    launch.arguments = { "-c", "test -t 1 && echo onterminal; echo \"$PTYTEST\"; pwd" };
    launch.environment.push_back({ "PTYTEST", "fromenvironment" });
    launch.workingDirectory = "/tmp";

    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::Started);

    const std::string output = waitForOutput(session, "tmp");

    CHECK(output.find("onterminal") != std::string::npos);
    CHECK(output.find("fromenvironment") != std::string::npos);
    CHECK(output.find("/tmp") != std::string::npos);

    session.stop();

    CHECK_FALSE(session.running);
}

TEST_CASE("a pty session's program starts with default signal handling and none of the host's open files", "[pty]")
{
    ArsNovaUI::PtySession session;

    ArsNovaUI::PtySession::Launch launch;

    struct sigaction ignoreAction {};
    struct sigaction previousAction {};

    const int hostDescriptor = ::open("/dev/null", O_RDONLY);

    const std::string descriptorPath = "/dev/fd/" + std::to_string(hostDescriptor);

    ignoreAction.sa_handler = SIG_IGN;

    sigaction(SIGINT, &ignoreAction, &previousAction);

    launch.program   = "/bin/sh";
    launch.arguments = { "-c", "if [ -e " + descriptorPath + " ]; then echo inherited; fi; echo checked; kill -INT $$; echo survived" };

    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::Started);

    const std::string output = waitForOutput(session, "checked");

    waitForExit(session);

    const std::string rest = session.takeOutput();

    sigaction(SIGINT, &previousAction, nullptr);

    ::close(hostDescriptor);

    CHECK(output.find("inherited") == std::string::npos);
    CHECK((output + rest).find("survived") == std::string::npos);
}

TEST_CASE("a pty session whose working folder cannot be entered does not start its program", "[pty]")
{
    ArsNovaUI::PtySession session;

    ArsNovaUI::PtySession::Launch launch;

    launch.program          = "/bin/sh";
    launch.arguments        = { "-c", "echo started" };
    launch.workingDirectory = "/nonexistent-sequencetree-folder";

    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::Started);

    waitForExit(session);

    CHECK(session.takeOutput().find("started") == std::string::npos);
}

TEST_CASE("a pty session passes typed bytes to the program and tells when it exits", "[pty]")
{
    ArsNovaUI::PtySession session;

    ArsNovaUI::PtySession::Launch launch;

    std::atomic<int> exitCalls { 0 };
    std::atomic<int> outputCalls { 0 };

    launch.program   = "/bin/sh";
    launch.arguments = { "-c", "read line; echo got$line; exit 3" };

    session.onExit   = [&exitCalls](int) { ++exitCalls; };
    session.onOutput = [&outputCalls] { ++outputCalls; };

    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::Started);

    session.write("abc\n");

    const std::string output = waitForOutput(session, "gotabc");

    waitForExit(session);

    CHECK(output.find("gotabc") != std::string::npos);
    CHECK_FALSE(session.running);
    CHECK(exitCalls == 1);
    CHECK(outputCalls > 0);

    session.stop();

    CHECK(exitCalls == 1);
}

TEST_CASE("writing more than a program reads returns at once and the rest waits for the program", "[pty]")
{
    constexpr std::size_t pastedBytes = 1u << 20;

    constexpr auto writeLimit = std::chrono::milliseconds(500);

    ArsNovaUI::PtySession session;

    ArsNovaUI::PtySession::Launch launch;

    const std::string pasted(pastedBytes, 'a');

    launch.program   = "/bin/sh";
    launch.arguments = { "-c", "stty raw -echo; echo ready; sleep 5" };

    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::Started);

    waitForOutput(session, "ready");

    const auto writeStart = std::chrono::steady_clock::now();

    session.write(pasted);

    const auto writeTime = std::chrono::steady_clock::now() - writeStart;

    session.stop();

    CHECK(writeTime < writeLimit);
}

TEST_CASE("a pty session tells the program its new size", "[pty]")
{
    ArsNovaUI::PtySession session;

    ArsNovaUI::PtySession::Launch launch;

    launch.program   = "/bin/sh";
    launch.arguments = { "-c", "stty size; read line; stty size; sleep 5" };
    launch.rows      = 30;
    launch.columns   = 100;

    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::Started);

    const std::string firstSize = waitForOutput(session, "30 100");

    session.resize(40, 120);
    session.write("\n");

    const std::string secondSize = waitForOutput(session, "40 120");

    CHECK(firstSize.find("30 100") != std::string::npos);
    CHECK(secondSize.find("40 120") != std::string::npos);

    session.stop();

    CHECK_FALSE(session.running);
}

TEST_CASE("a pty session stops a program that ignores the hang-up and starts only once", "[pty]")
{
    ArsNovaUI::PtySession session;

    ArsNovaUI::PtySession::Launch launch;

    launch.program   = "/bin/sh";
    launch.arguments = { "-c", "trap '' HUP; echo ready; sleep 30" };

    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::Started);
    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::AlreadyRunning);

    waitForOutput(session, "ready");

    const auto stopStarted = std::chrono::steady_clock::now();

    session.stop();

    const auto stopTime = std::chrono::steady_clock::now() - stopStarted;

    CHECK_FALSE(session.running);
    CHECK(stopTime < std::chrono::seconds(3));
    CHECK(session.childId == -1);
}

TEST_CASE("a pty session reports a program that cannot be started as an exit", "[pty]")
{
    ArsNovaUI::PtySession session;

    ArsNovaUI::PtySession::Launch launch;

    std::atomic<int> exitStatus { 0 };

    launch.program = "/nonexistent/program";

    session.onExit = [&exitStatus](int status) { exitStatus = status; };

    REQUIRE(session.start(launch) == ArsNovaUI::PtySession::StartResult::Started);

    waitForExit(session);

    CHECK_FALSE(session.running);
    CHECK(exitStatus != 0);

    session.stop();
}
