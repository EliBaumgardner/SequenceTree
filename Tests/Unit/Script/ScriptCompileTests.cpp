#include <catch2/catch_test_macros.hpp>

#include "Core/Script/ScriptCompiler.h"
#include "Support/ScriptFixture.h"

#include <vector>
#include <string>

TEST_CASE("the default script compiles to a main and leaves advance built in", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(defaultTraversalScriptSource());

    REQUIRE(compiled.succeeded());

    CHECK(compiled.script.mainFunction != -1);
    CHECK(compiled.script.advanceFunction == -1);
    CHECK(compiled.script.memberDefaults == std::vector<double> { -1 });
}

TEST_CASE("the class format from the request compiles once its member has a type", "[script]")
{
    const std::string source =
        "class Traversal : defaultTraversal {\n"
        "\n"
        "public:\n"
        "\n"
        "Node selectedNode;\n"
        "\n"
        "void main() {\n"
        "    selectedNode = advance(1);\n"
        "    int pitch      = selectedNode.pitch;\n"
        "    int duration = selectedNode.duration;\n"
        "    int velocity  = selectedNode.velocity;\n"
        "    velocity += 10;\n"
        "    playNote(selectedNode,pitch,duration, velocity);\n"
        "}\n"
        "\n"
        "Node advance(int numSteps) {\n"
        "    for child in children { if child.eligible { return child; } }\n"
        "    return none;\n"
        "}\n"
        "\n"
        "};\n";

    const ScriptCompileResult compiled = compileTraversalScript(source);

    REQUIRE(compiled.succeeded());

    CHECK(compiled.script.mainFunction == 0);
    CHECK(compiled.script.advanceFunction == 1);
}

TEST_CASE("node.traversalId can only be read", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith("void main() { current.traversalId = 2; }"));

    CHECK_FALSE(compiled.succeeded());
}

TEST_CASE("a member typed by name alone is reported with the type it needs", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith("selectedNode;"));

    REQUIRE(compiled.diagnostics.size() == 1);

    CHECK(compiled.diagnostics.front().line == 3);
    CHECK(compiled.diagnostics.front().message.find("Node selectedNode;") != std::string::npos);
}

TEST_CASE("a statement without a semicolon is reported where the next one starts", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "void main() {\n"
        "    int pitch = current.pitch\n"
        "    int duration = 1;\n"
        "}\n"));

    REQUIRE(compiled.diagnostics.size() == 1);

    CHECK(compiled.diagnostics.front().line == 5);
    CHECK(compiled.script.isEmpty());
}

TEST_CASE("a script that is not a class is rejected", "[script]")
{
    CHECK_FALSE(compileTraversalScript("let a = 1; return a;").succeeded());
}

TEST_CASE("a decimal literal too large for a double is reported", "[script]")
{
    const std::string hugeDecimal = std::string(400, '9') + ".0";

    const ScriptCompileResult compiled = compileTraversalScript(classWith("double value() { return " + hugeDecimal + "; }"));

    REQUIRE(compiled.diagnostics.size() == 1);

    CHECK(compiled.diagnostics.front().message.find("too large") != std::string::npos);
}

TEST_CASE("only variables may sit outside the class", "[script]")
{
    CHECK_FALSE(compileTraversalScript("int helper() { return 1; }\n" + classWith("")).succeeded());
    CHECK_FALSE(compileTraversalScript(classWith("") + "void main() { }\n").succeeded());
    CHECK_FALSE(compileTraversalScript("int hits;\n" + classWith("int hits;")).succeeded());
}

TEST_CASE("a variable declared in a block is gone after it", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int value() {\n"
        "    if 1 == 1 { int a = 5; }\n"
        "    return a;\n"
        "}"));

    REQUIRE(compiled.diagnostics.size() == 1);

    CHECK(compiled.diagnostics.front().line == 5);
}

TEST_CASE("malformed scripts are rejected", "[script]")
{
    for (const char* body : { "int value() { x = 1; return x; }",
                              "int value() { break; }",
                              "int value() { continue; }",
                              "int value() { for a in current { } return 0; }",
                              "int value() { int a = current; return a; }",
                              "int value() { Node n = 1; return 0; }",
                              "int value() { current.pitch = 3; return 0; }",
                              "int value() { return current.bogus; }",
                              "int value() { return current + 1; }",
                              "int value() { int a = 1; return a.count; }",
                              "int value() { return 1 $ 2; }",
                              "int value() { return 99999999999; }",
                              "int value() { return 5.5 % 2; }",
                              "int value() { Node n = 1.5; return 0; }",
                              "int value() { double d = current; return 0; }",
                              "int value() { bool b = current; return 0; }",
                              "int value() { Node n = true; return 0; }",
                              "int value() { int true = 1; return 0; }",
                              "int value() { return; }",
                              "void main() { return 1; }",
                              "void main() { playNote(current, 1, 2); }",
                              "int main() { return 0; }",
                              "Node advance() { return none; }",
                              "Node advance(int n) { return advance(1); }",
                              "Node advance(int n) { playNote(current, 1, 2, 3); return none; }",
                              "void playNote() { }",
                              "int value() { return 0; } int value() { return 1; }",
                              "Node ticks = 3;",
                              "void ticks;" }) {
        CAPTURE(body);

        CHECK_FALSE(compileTraversalScript(classWith(body)).succeeded());
    }
}

TEST_CASE("a diagnostic marks the whole offending expression", "[script]")
{
    const ScriptCompileResult compiled = compileTraversalScript(classWith(
        "int value() {\n"
        "    return current.bogus;\n"
        "}"));

    REQUIRE(compiled.diagnostics.size() == 1);

    CHECK(compiled.diagnostics.front().line   == 4);
    CHECK(compiled.diagnostics.front().column == 12);
    CHECK(compiled.diagnostics.front().length == 13);
}

TEST_CASE("a name declared twice in one block is an error, and a nested block may reuse it", "[script]")
{
    const ScriptCompileResult twice     = compileTraversalScript(classWith("int value() { int x = 1; int x = 2; return x; }"));
    const ScriptCompileResult parameter = compileTraversalScript(classWith("int value(int a) { int a = 2; return a; }"));

    REQUIRE(twice.diagnostics.size() == 1);

    CHECK_FALSE(parameter.succeeded());

    CHECK(twice.diagnostics.front().message == "'x' is already declared");
    CHECK(runFirstFunction("int value() { int x = 1; if x == 1 { int x = 5; } return x; }") == 1);
}

TEST_CASE("traversal cannot be a member or an outside variable, and a local of that name hides the built-in", "[script]")
{
    const ScriptCompileResult member = compileTraversalScript(classWith("int traversal;"));
    const ScriptCompileResult global = compileTraversalScript("int traversal;\n" + classWith(""));

    REQUIRE(member.diagnostics.size() == 1);
    REQUIRE(global.diagnostics.size() == 1);

    CHECK(member.diagnostics.front().message.find("'traversal'") != std::string::npos);
    CHECK(global.diagnostics.front().message.find("'traversal'") != std::string::npos);
    CHECK(runFirstFunction("int value() { int traversal = 7; return traversal; }") == 7);
}

TEST_CASE("current, traversal and children say what they are for when misused", "[script]")
{
    const ScriptCompileResult member   = compileTraversalScript(classWith("Node current;"));
    const ScriptCompileResult moved    = compileTraversalScript(classWith("void main() { current = none; }"));
    const ScriptCompileResult bare     = compileTraversalScript(classWith("int value() { return traversal; }"));
    const ScriptCompileResult walked   = compileTraversalScript(classWith("int value() { return children; }"));
    const ScriptCompileResult property = compileTraversalScript(classWith("int value() { return current.children; }"));

    REQUIRE(member.diagnostics.size() == 1);
    REQUIRE(moved.diagnostics.size() == 1);
    REQUIRE(bare.diagnostics.size() == 1);
    REQUIRE(walked.diagnostics.size() == 1);
    REQUIRE(property.diagnostics.size() == 1);

    CHECK(member.diagnostics.front().message == "'current' is the node the walk is on and cannot be a member");
    CHECK(moved.diagnostics.front().message == "'current' is where the walk is; move it by returning a node from advance");
    CHECK(bare.diagnostics.front().message == "'traversal' needs a property, such as 'traversal.random'");
    CHECK(walked.diagnostics.front().message == "'children' can only be walked, as in 'for child in children { }'");
    CHECK(property.diagnostics.front().message == "'children' can only be walked, as in 'for child in node.children { }'");
}

TEST_CASE("advance and playNote are called from main, never from advance", "[script]")
{
    const ScriptCompileResult playing  = compileTraversalScript(classWith("Node advance(int numSteps) { playNote(current, 60, 1, 100); return none; }"));
    const ScriptCompileResult stepping = compileTraversalScript(classWith("Node advance(int numSteps) { return advance(1); }"));

    REQUIRE(playing.diagnostics.size() == 1);
    REQUIRE(stepping.diagnostics.size() == 1);

    CHECK(playing.diagnostics.front().message == "advance only chooses where the walk goes; call 'playNote' from main");
    CHECK(stepping.diagnostics.front().message == "advance only chooses where the walk goes; call 'advance' from main");
}

TEST_CASE("a function body missing its closing brace is reported once, and a variable cut off at the end still reports the class", "[script]")
{
    const std::string head = "class Traversal : defaultTraversal {\npublic:\n";

    const ScriptCompileResult unclosedBody = compileTraversalScript(head + "void main() {\n    int a = 1;\n");
    const ScriptCompileResult cutOffMember = compileTraversalScript(head + "int x");

    REQUIRE(unclosedBody.diagnostics.size() == 1);
    REQUIRE(cutOffMember.diagnostics.size() == 2);

    CHECK(unclosedBody.diagnostics.front().message == "expected '}'");
    CHECK(cutOffMember.diagnostics.back().message.find("close the class") != std::string::npos);
}

TEST_CASE("core functions need their import and must exist", "[script]")
{
    const ScriptCompileResult missingImport = compileTraversalScript(classWith(
        "int value() { return core::random(50, 0.5); }"));

    REQUIRE(missingImport.diagnostics.size() == 1);

    CHECK(missingImport.diagnostics.front().message.find("import core;") != std::string::npos);

    CHECK_FALSE(compileTraversalScript("import maths;\n" + classWith("int value() { return 0; }")).succeeded());
    CHECK_FALSE(compileTraversalScript("import core\n" + classWith("int value() { return 0; }")).succeeded());

    CHECK_FALSE(compileTraversalScript("import core;\n" + classWith(
        "int value() { return core::nothing(1); }")).succeeded());

    CHECK_FALSE(compileTraversalScript("import core;\n" + classWith(
        "int value() { return core::random(50); }")).succeeded());

    CHECK_FALSE(compileTraversalScript("import core;\n" + classWith(
        "int value() { return core::random; }")).succeeded());
}

TEST_CASE("The outline lists the class, its members and its functions with their lines", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(defaultTraversalScriptSource());

    REQUIRE(result.succeeded());
    REQUIRE(result.outline.entries.size() == 2);

    CHECK(result.outline.className == "Traversal");
    CHECK(result.outline.entries[0].kind == ScriptOutlineEntry::Kind::Member);
    CHECK(result.outline.entries[0].name == "selectedNode");
    CHECK(result.outline.entries[0].detail == "Node");
    CHECK(result.outline.entries[0].line == 11);
    CHECK(result.outline.entries[1].kind == ScriptOutlineEntry::Kind::Function);
    CHECK(result.outline.entries[1].name == "main()");
    CHECK(result.outline.entries[1].detail == "void");
    CHECK(result.outline.entries[1].line == 13);
}

TEST_CASE("The outline is kept when a later phase reports an error", "[script]")
{
    const ScriptCompileResult result = compileTraversalScript(classWith("    void main() {\n        undefinedName = 1;\n    }"));

    REQUIRE(result.outline.entries.size() == 1);

    CHECK_FALSE(result.succeeded());

    CHECK(result.outline.className == "Traversal");
    CHECK(result.outline.entries[0].name == "main()");
}
