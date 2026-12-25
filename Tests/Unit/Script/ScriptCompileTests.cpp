import "Libraries/Scripting.h";
import "JuceKit/Catch2.h";
import SequenceTree.Core;
import SequenceTree.CoreTestSupport;
import std;

TEST_CASE("an empty top-level error reports its line instead of throwing", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript("error('')\n");

    REQUIRE_FALSE(result.succeeded());
    REQUIRE_FALSE(result.diagnostics.empty());

    CHECK(result.diagnostics.back().line == 1);
    CHECK_FALSE(result.diagnostics.back().message.empty());
}

TEST_CASE("the default script compiles to a main and leaves advance built in", "[script]")
{
    const std::shared_ptr<ScriptProgram> program = compileProgram(defaultTraversalScriptSource());

    CHECK(program->mainRef != LUA_NOREF);
    CHECK(program->advanceRef == LUA_NOREF);
    CHECK(program->generation > 0);
}

TEST_CASE("every grammar error is reported with its line, column and length", "[script]")
{
    const ScriptCompileResult result = checkTraversalScript(
        "local Traversal = {}\n"
        "function Traversal.main(self)\n"
        "    local pitch = = 1\n"
        "end\n"
        "local spare = )\n"
        "return Traversal\n");

    std::vector<int> lines;

    for (const ScriptDiagnostic& diagnostic : result.diagnostics) {
        lines.push_back(diagnostic.line);
    }

    REQUIRE(result.diagnostics.size() == 2);

    CHECK(lines == std::vector<int> { 3, 5 });
    CHECK(result.diagnostics[0].column == 19);
    CHECK(result.diagnostics[0].length == 1);
    CHECK(result.diagnostics[1].column == 15);
    CHECK(result.program == nullptr);
}

TEST_CASE("a diagnostic's column and length count characters, not bytes", "[script]")
{
    const ScriptCompileResult result = checkTraversalScript(
        "local Traversal = {}\n"
        "local name = '\xC3\xB6\xC3\xB6\xC3\xB6' )\n"
        "return Traversal\n");

    REQUIRE_FALSE(result.diagnostics.empty());

    CHECK(result.diagnostics[0].line == 2);
    CHECK(result.diagnostics[0].column == 20);
    CHECK(result.diagnostics[0].length == 1);
}

TEST_CASE("an error while the script first runs is reported on its line", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(
        "local Traversal = {}\n"
        "local broken = nil\n"
        "local value = broken.pitch\n"
        "return Traversal\n");

    REQUIRE(result.diagnostics.size() == 1);

    CHECK(result.diagnostics[0].line == 3);
    CHECK(result.diagnostics[0].message.find("attempt to index nil") != std::string::npos);
    CHECK(result.program == nullptr);
}

TEST_CASE("a first run that never ends is reported on the line of its loop", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(
        "local Traversal = {}\n"
        "local count = 0\n"
        "while true do count = count + 1 end\n"
        "return Traversal\n");

    REQUIRE_FALSE(result.diagnostics.empty());

    CHECK(result.diagnostics.back().line == 3);
    CHECK(result.diagnostics.back().message.find("endless loop") != std::string::npos);
    CHECK(result.program == nullptr);
}

TEST_CASE("an error value that is not text, raised while the script first runs, is reported in words", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(
        "local Traversal = {}\n"
        "error({ code = 1 })\n"
        "return Traversal\n");

    REQUIRE_FALSE(result.diagnostics.empty());

    CHECK(result.diagnostics.back().message.starts_with("table"));
    CHECK(result.program == nullptr);
}

TEST_CASE("a script must return its table, and main and advance in it must be functions", "[script]")
{
    const ScriptCompileResult noTable  = compileTraversalScript("local Traversal = {}\n");
    const ScriptCompileResult badMain  = compileTraversalScript("return { main = 4 }\n");
    const ScriptCompileResult onlyMain = compileTraversalScript("return { main = function(self) end }\n");

    CHECK(! noTable.succeeded());
    CHECK(! badMain.succeeded());
    CHECK(onlyMain.succeeded());
}

TEST_CASE("the outline lists the table, its variables and its functions with their lines", "[script]")
{
    const ScriptCompileResult result = checkTraversalScript(
        "local Walk = {}\n"
        "function Walk.initShared(shared)\n"
        "    shared.total = 0\n"
        "end\n"
        "function Walk.init(self)\n"
        "    self.steps = 0\n"
        "    self.last = nil\n"
        "end\n"
        "function Walk.advance(self, numSteps)\n"
        "end\n"
        "return Walk\n");

    std::vector<std::string> names;
    std::vector<int>         lines;

    for (const ScriptOutlineEntry& entry : result.outline.entries) {
        names.push_back(entry.name);
        lines.push_back(entry.line);
    }

    CHECK(result.outline.className == "Walk");
    CHECK(names == std::vector<std::string> { "initShared()", "total", "init()", "steps", "last", "advance(numSteps)" });
    CHECK(lines == std::vector<int> { 2, 3, 5, 6, 7, 9 });
    CHECK(result.outline.entries[1].kind == ScriptOutlineEntry::Kind::Global);
    CHECK(result.outline.entries[3].kind == ScriptOutlineEntry::Kind::Member);
}

TEST_CASE("the outline is kept when the script has a grammar error further on", "[script]")
{
    const ScriptCompileResult result = checkTraversalScript(
        "local Traversal = {}\n"
        "function Traversal.main(self)\n"
        "end\n"
        "local spare = )\n");

    CHECK(! result.succeeded());
    CHECK(result.outline.className == "Traversal");
    CHECK(result.outline.entries.size() == 1);
}

TEST_CASE("a script cannot reach the clock, coroutines or the library's random numbers, and the other libraries run", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(
        "assert(os == nil and coroutine == nil)\n"
        "assert(math.random == nil and math.randomseed == nil)\n"
        "assert(table.concat({ 'a', 'b' }) == 'ab')\n"
        "assert(string.upper('a') == 'A')\n"
        "assert(math.floor(1.5) == 1)\n"
        "assert(bit32.band(3, 1) == 1)\n"
        "assert(utf8.char(65) == 'A')\n"
        "assert(buffer.len(buffer.create(4)) == 4)\n"
        "assert(vector.magnitude(vector.create(3, 4, 0)) == 5)\n"
        "assert(type(debug.traceback()) == 'string')\n"
        "local sorted = { 3, 1, 2 }\n"
        "table.sort(sorted)\n"
        "assert(sorted[1] == 1 and sorted[3] == 3)\n"
        "return {}\n");

    for (const ScriptDiagnostic& diagnostic : result.diagnostics) {
        UNSCOPED_INFO(diagnostic.line << ": " << diagnostic.message);
    }

    CHECK(result.succeeded());
}
