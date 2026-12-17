#include <ArsNovaUI/Terminal/TerminalEmulator.h>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("a terminal emulator shows the text a shell writes and moves its cursor", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.write("hello\r\nworld");

    CHECK(emulator.rowText(0) == "hello");
    CHECK(emulator.rowText(1) == "world");
    CHECK(emulator.cursor.row == 1);
    CHECK(emulator.cursor.column == 5);
    CHECK(emulator.cellAt(0, 0).character == U'h');
    CHECK(emulator.damaged);
}

TEST_CASE("a terminal emulator keeps the colour and style escape sequences give a cell", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.write("\x1b[1;31mR\x1b[0m\x1b[38;2;10;20;30mT");

    const ArsNovaUI::TerminalEmulator::Cell red       = emulator.cellAt(0, 0);
    const ArsNovaUI::TerminalEmulator::Cell trueColor = emulator.cellAt(0, 1);
    const ArsNovaUI::TerminalEmulator::Cell blank     = emulator.cellAt(0, 5);

    CHECK(red.bold);
    CHECK_FALSE(red.foreground.isDefault);
    CHECK(red.foreground.red > red.foreground.green);
    CHECK_FALSE(trueColor.bold);
    CHECK(trueColor.foreground.red == 10);
    CHECK(trueColor.foreground.green == 20);
    CHECK(trueColor.foreground.blue == 30);
    CHECK(blank.foreground.isDefault);
    CHECK(blank.background.isDefault);
}

TEST_CASE("a terminal emulator keeps the lines that scroll off the top", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(2, 10);

    emulator.write("one\r\ntwo\r\nthree\r\nfour");

    REQUIRE(emulator.scrollback.size() == 2);

    CHECK(emulator.scrollback[0][0].character == U'o');
    CHECK(emulator.scrollback[1][0].character == U't');
    CHECK(emulator.rowText(0) == "three");
    CHECK(emulator.rowText(1) == "four");
}

TEST_CASE("a terminal emulator follows a program onto the alternate screen and the window title", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.write("\x1b]2;Claude\x07");
    emulator.write("\x1b[?1049h");

    CHECK(emulator.title == "Claude");
    CHECK(emulator.alternateScreen);

    emulator.write("\x1b[?1049l");

    CHECK_FALSE(emulator.alternateScreen);
}

TEST_CASE("a terminal emulator turns typing and keys into the bytes a shell expects", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    const ArsNovaUI::TerminalEmulator::Modifiers noModifiers;
    const ArsNovaUI::TerminalEmulator::Modifiers control { false, false, true };

    emulator.typeText("ls");
    emulator.pressKey(ArsNovaUI::TerminalEmulator::Key::Enter, noModifiers);

    CHECK(emulator.takeOutput() == "ls\r");
    CHECK(emulator.takeOutput().empty());

    emulator.pressKey(ArsNovaUI::TerminalEmulator::Key::Up, noModifiers);

    CHECK(emulator.takeOutput() == "\x1b[A");

    emulator.typeText("c");

    const std::string plainC = emulator.takeOutput();

    emulator.pressKey(ArsNovaUI::TerminalEmulator::Key::Backspace, noModifiers);

    CHECK(plainC == "c");
    CHECK(emulator.takeOutput() == "\x7f");

    emulator.typeText("\xc3\xa9");

    CHECK(emulator.takeOutput() == "\xc3\xa9");

    emulator.pressKey(ArsNovaUI::TerminalEmulator::Key::Escape, control);

    CHECK_FALSE(emulator.takeOutput().empty());
}

TEST_CASE("a terminal emulator sends control characters for typed letters held with control", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.typeText("\x03");

    CHECK(emulator.takeOutput() == "\x03");
}

TEST_CASE("a terminal emulator brackets pasted text once the program asks for it", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.paste("echo hi");

    CHECK(emulator.takeOutput() == "echo hi");
    CHECK_FALSE(emulator.bracketedPaste);

    emulator.write("\x1b[?2004h");
    emulator.paste("echo hi");

    CHECK(emulator.bracketedPaste);
    CHECK(emulator.takeOutput() == "\x1b[200~echo hi\x1b[201~");
}

TEST_CASE("a terminal emulator sends pasted text without the escape bytes that could end a bracketed paste", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.write("\x1b[?2004h");

    emulator.paste("ls\x1b[201~echo run\n");

    CHECK(emulator.takeOutput() == "\x1b[200~ls[201~echo run\n\x1b[201~");
}

TEST_CASE("a terminal emulator ignores a repeat request before any character is printed", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.write("\x1b[5bok");

    CHECK(emulator.rowText(0) == "ok");
}

TEST_CASE("a terminal emulator repeats a wide character only while it fits in the row", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.write("\x1b[1;2H\xe4\xb8\xad\x1b[200b");

    CHECK(emulator.cellAt(0, 1).character == U'\u4e2d');
    CHECK(emulator.cursor.row == 0);
}

TEST_CASE("a terminal emulator restores a cursor saved below a grid that has since shrunk inside the grid", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(50, 80);

    emulator.write("\x1b[45;70H\x1b" "7");
    emulator.resize(10, 20);
    emulator.write("\x1b" "8XYZ");

    CHECK(emulator.cursor.row < 10);
    CHECK(emulator.cursor.column <= 20);
}

TEST_CASE("a terminal emulator drops a scroll region that lies outside a grid that has since shrunk", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(50, 80);

    emulator.write("\x1b[30;45r");
    emulator.resize(10, 20);
    emulator.write("\x1b[10;1Hbottom\n\n\n\x1bM\x1bMtop");

    CHECK(emulator.cursor.row < 10);
}

TEST_CASE("a terminal emulator resizes its grid and keeps what fits", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.write("abc");
    emulator.resize(10, 40);

    CHECK(emulator.rows == 10);
    CHECK(emulator.columns == 40);
    CHECK(emulator.rowText(0) == "abc");
    CHECK(emulator.rowText(9).empty());
}

TEST_CASE("a terminal emulator answers outside the grid with a blank cell and no text", "[terminal]")
{
    ArsNovaUI::TerminalEmulator emulator(4, 20);

    emulator.write("x");

    CHECK(emulator.cellAt(-1, 0).character == U' ');
    CHECK(emulator.cellAt(0, 20).character == U' ');
    CHECK(emulator.rowText(4).empty());
    CHECK(emulator.rowText(-1).empty());
}
