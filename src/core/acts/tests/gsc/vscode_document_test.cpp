#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tests/test_utils.hpp>
#include <tools/vscode/acts_vs.hpp>

using namespace tool::vscode;
using namespace tool::gsc::ast;

namespace {
    struct ReportedDiagnostic {
        core::logs::loglevel lvl;
        size_t startLine;
        size_t startChar;
        size_t endLine;
        size_t endChar;
        std::string message;
    };

    std::vector<ReportedDiagnostic> SetDocumentText(TextDocument& doc, const std::string& text) {
        std::vector<ReportedDiagnostic> reported{};
        ErrorMsgHandler handler = [&reported](
                                      core::logs::loglevel lvl,
                                      size_t startLine,
                                      size_t startChar,
                                      size_t endLine,
                                      size_t endChar,
                                      const std::string& message
                                  ) -> void {
            reported.push_back({ lvl, startLine, startChar, endLine, endChar, message });
        };
        doc.SetText(text, handler);
        return reported;
    }
} // namespace

TEST_CASE("vscode document: a valid text has no diagnostics", "[gsc][vscode]") {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> reported{ SetDocumentText(doc, "function test() {\n    a = 1 + 2;\n}\n") };
    CHECK(reported.empty());
    CHECK(doc.ast.prog != nullptr);
}

TEST_CASE("vscode document: syntax errors are reported with a range", "[gsc][vscode]") {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> reported{ SetDocumentText(doc, "function test() {\n    a = ;\n}\n") };
    REQUIRE_FALSE(reported.empty());
    CHECK(reported[0].lvl == core::logs::LVL_ERROR);
    CHECK(reported[0].startLine == 2);
    CHECK(reported[0].endLine >= reported[0].startLine);
    CHECK((reported[0].endLine > reported[0].startLine || reported[0].endChar > reported[0].startChar));
}

TEST_CASE("vscode document: type warnings are reported", "[gsc][vscode]") {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> reported{ SetDocumentText(doc, "function test() {\n    a = 1.5 | 2;\n}\n") };
    REQUIRE(reported.size() == 1);
    CHECK(reported[0].lvl == core::logs::LVL_WARNING);
    CHECK(reported[0].startLine == 2);
}

TEST_CASE("vscode document: find the smallest node at a position", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "function test() {\n    a = 1 + 2;\n}\n");

    // line 1 (0-based): "    a = 1 + 2;"
    AstNode* integer{ doc.FindNodeAt(1, 8) };
    REQUIRE(integer != nullptr);
    CHECK(integer->Is<AstInteger>());
    CHECK(integer->dataType == ADT_INTEGER);

    AstNode* idf{ doc.FindNodeAt(1, 4) };
    REQUIRE(idf != nullptr);
    CHECK(idf->Is<AstIdentifier>());
    // the assigned variable has the type of the value
    CHECK(idf->dataType == ADT_INTEGER);

    // the operator is part of the binary node only
    AstNode* op{ doc.FindNodeAt(1, 10) };
    REQUIRE(op != nullptr);
    CHECK(op->Is<AstBinary>());
    CHECK(op->dataType == ADT_INTEGER);
}

TEST_CASE("vscode document: no node outside of the code", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "function test() {\n    a = 1 + 2;\n}\n");
    CHECK(doc.FindNodeAt(50, 0) == nullptr);
}

TEST_CASE("vscode document: type hints after the assigned variables", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(
        doc,
        "function test(p) {\n"
        "    a = 42;\n"
        "    b = \"str\";\n"
        "    a = 43;\n"
        "    a = \"now a string\";\n"
        "    c = p;\n"
        "    d = func();\n"
        "    a += 1;\n"
        "    e = (1, 2, 3);\n"
        "}\n"
    );

    std::vector<TypeHint> hints{ doc.GetTypeHints(0, 100) };
    REQUIRE(hints.size() == 4);

    // a = 42; -> the hint is after the name
    CHECK(hints[0].line == 1);
    CHECK(hints[0].character == 5);
    CHECK(hints[0].label == ": integer");

    CHECK(hints[1].line == 2);
    CHECK(hints[1].label == ": string");

    // a = 43; has the same type as the last hint, a = "now a string"; changes it
    CHECK(hints[2].line == 4);
    CHECK(hints[2].label == ": string");

    // nothing for the unknown types (p, func()) and the compound assignments
    CHECK(hints[3].line == 8);
    CHECK(hints[3].label == ": vector3");
}

TEST_CASE("vscode document: the type hints are limited to the range", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "function test() {\n    a = 1;\n    b = 2;\n    c = 3;\n}\n");

    std::vector<TypeHint> hints{ doc.GetTypeHints(2, 2) };
    REQUIRE(hints.size() == 1);
    CHECK(hints[0].line == 2);
}

TEST_CASE("vscode document: no type hint for the union with an unknown type", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "function test(p) {\n    a = 1;\n    if (p) {\n        a = func();\n    }\n    b = a;\n}\n");

    std::vector<TypeHint> hints{ doc.GetTypeHints(0, 100) };
    // only a = 1;, b has the type of a: integer | any
    REQUIRE(hints.size() == 1);
    CHECK(hints[0].line == 1);
}

TEST_CASE("vscode document: the hover on a constexpr shows its value", "[gsc][vscode]") {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> reported{
        SetDocumentText(doc, "#constexpr ANSWER = 40 + 2;\nfunction test() {\n    x = ANSWER;\n}\n")
    };
    CHECK(reported.empty());

    // on the use, the node of the function isn't modified
    AstNode* use{ doc.FindNodeAt(2, 9) };
    REQUIRE(use != nullptr);
    CHECK(use->Is<AstIdentifier>());
    CHECK(doc.GetHoverText(*use).find("constexpr `ANSWER` = `42`") != std::string::npos);

    // on the definition
    AstNode* def{ doc.FindNodeAt(0, 9) };
    REQUIRE(def != nullptr);
    CHECK(doc.GetHoverText(*def).find("constexpr `ANSWER` = `42`") != std::string::npos);

    // the other nodes don't have a value
    AstNode* target{ doc.FindNodeAt(2, 4) };
    REQUIRE(target != nullptr);
    CHECK(doc.GetHoverText(*target).find("constexpr") == std::string::npos);
}

TEST_CASE("vscode document: the constants are described with the syntax of the language", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(
        doc,
        "#constexpr S = \"a\" + \"b\\n\";\n"
        "#constexpr F = 1.5 * 2;\n"
        "#constexpr V = (1, 2, 3);\n"
        "#constexpr H = #\"hash\";\n"
        "#constexpr R = &my_func;\n"
        "function test() {\n"
        "    a = S;\n"
        "    b = F;\n"
        "    c = V;\n"
        "    d = H;\n"
        "    e = R;\n"
        "}\n"
    );

    struct Expected {
        size_t line;
        const char* text;
    };
    for (const Expected& expected : {
             Expected{ 6, "constexpr `S` = `\"ab\\n\"`" },
             Expected{ 7, "constexpr `F` = `3`" },
             Expected{ 8, "constexpr `V` = `(1, 2, 3)`" },
             Expected{ 9, "constexpr `H` = `#\"hash\"`" },
             Expected{ 10, "constexpr `R` = `&my_func`" },
         }) {
        INFO("line " << expected.line << ": " << expected.text);
        AstNode* use{ doc.FindNodeAt(expected.line, 8) };
        REQUIRE(use != nullptr);
        CHECK(doc.GetHoverText(*use).find(expected.text) != std::string::npos);
    }
}

TEST_CASE("vscode document: a constexpr that isn't a constant is an error", "[gsc][vscode]") {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> reported{
        SetDocumentText(doc, "#constexpr F = func();\nfunction test() {\n    x = F;\n}\n")
    };
    REQUIRE(reported.size() == 1);
    CHECK(reported[0].lvl == core::logs::LVL_ERROR);
    CHECK(reported[0].startLine == 1);
}

TEST_CASE("vscode document: type hints with a constexpr", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "#constexpr TEST_CONSTEXPR = \"aaa\" + \"42\";\n() {\n    u = TEST_CONSTEXPR;\n}\n");

    std::vector<TypeHint> hints{ doc.GetTypeHints(0, 100) };
    for (const TypeHint& hint : hints) {
        INFO("hint " << hint.line << ":" << hint.character << " " << hint.label);
    }
    REQUIRE(hints.size() == 2);

    // #constexpr TEST_CONSTEXPR: string = ...
    CHECK(hints[0].line == 0);
    CHECK(hints[0].character == 25);
    CHECK(hints[0].label == ": string");

    // u: string = TEST_CONSTEXPR;
    CHECK(hints[1].line == 2);
    CHECK(hints[1].character == 5);
    CHECK(hints[1].label == ": string");
}

TEST_CASE("vscode document: the static asserts are reported", "[gsc][vscode]") {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> ok{ SetDocumentText(doc, "#constexpr A = 2;\n#static_assert(A == 2);\n") };
    CHECK(ok.empty());

    std::vector<ReportedDiagnostic> failed{
        SetDocumentText(doc, "#constexpr A = 2;\n#static_assert(A == 3, \"A is wrong\");\n")
    };
    REQUIRE(failed.size() == 1);
    CHECK(failed[0].lvl == core::logs::LVL_ERROR);
    CHECK(failed[0].startLine == 2);
    CHECK(failed[0].message == "Static assertion failed: A is wrong");
}

/*
 * Files of the directives
 */

TEST_CASE("vscode uri: conversion between the paths and the file uris", "[gsc][vscode]") {
    CHECK(UriToPath("file:///c%3A/Users/test/my%20file.gsc").generic_string() == "c:/Users/test/my file.gsc");
    CHECK(UriToPath("file:///c:/dir/file.gsc").generic_string() == "c:/dir/file.gsc");
    CHECK(UriToPath("http://example.com/file.gsc").empty());
    CHECK(UriToPath("untitled:Untitled-1").empty());
    CHECK(UriToPath("").empty());

    CHECK(PathToUri("c:/Users/test/my file.gsc") == "file:///c%3A/Users/test/my%20file.gsc");

    // round trip
    std::filesystem::path path{ "c:/dir/sub dir/file#1.gsc" };
    CHECK(UriToPath(PathToUri(path)).generic_string() == path.generic_string());
}

TEST_CASE("vscode source roots: the roots of a vm are added after the common roots", "[gsc][vscode]") {
    SourceRoots roots{};
    roots.common.push_back("c:/workspace");
    roots.perVm["bo4"].push_back("c:/bo4-source");
    roots.perVm["mw4"].push_back("c:/mw4-source");

    std::vector<std::filesystem::path> bo4{ roots.Get("bo4") };
    REQUIRE(bo4.size() == 2);
    CHECK(bo4[0].generic_string() == "c:/workspace");
    CHECK(bo4[1].generic_string() == "c:/bo4-source");

    CHECK(roots.Get("mw4").size() == 2);
    // unknown vm
    CHECK(roots.Get("").size() == 1);
    CHECK(roots.Get("t10").size() == 1);
}

TEST_CASE("vscode document: the include directives are found", "[gsc][vscode]") {
    TextDocument doc{};
    doc.text = "#insert typing.gsh;\n"
               "  #using scripts\\core_common\\system_shared;\n"
               "#include scripts/shared/util;\n"
               "#using_animtree(\"generic\");\n"
               "#namespace test;\n"
               "// #using commented\n"
               "function f() {}\n";

    std::vector<IncludeDirective> directives{ doc.FindIncludeDirectives() };
    REQUIRE(directives.size() == 3);

    CHECK(directives[0].insert);
    CHECK(directives[0].path == "typing.gsh");
    CHECK(directives[0].line == 0);
    CHECK(directives[0].startCharacter == 8);
    CHECK(directives[0].endCharacter == 18);

    CHECK_FALSE(directives[1].insert);
    CHECK(directives[1].path == "scripts\\core_common\\system_shared");
    CHECK(directives[1].line == 1);
    CHECK(directives[1].startCharacter == 9);
    CHECK(directives[1].endCharacter == 9 + directives[1].path.size());

    CHECK_FALSE(directives[2].insert);
    CHECK(directives[2].path == "scripts/shared/util");
    CHECK(directives[2].line == 2);
}

TEST_CASE("vscode document: #using without the extension uses the type of the document", "[gsc][vscode]") {
    acts_test::TempDir dir{ "vscode_using" };
    dir.Write("scripts/core/sys.gsc", "");
    dir.Write("scripts/core/sys.csc", "");
    dir.Write("scripts/core/only_csc.csc", "");

    TextDocument gscDoc{};
    gscDoc.uri = PathToUri(dir / "main.gsc");
    gscDoc.roots = { dir.Path() };

    TextDocument cscDoc{};
    cscDoc.uri = PathToUri(dir / "main.csc");
    cscDoc.roots = { dir.Path() };

    IncludeDirective sys{ false, "scripts\\core\\sys", 0, 0, 0 };
    std::optional<std::filesystem::path> inGsc{ gscDoc.ResolveInclude(sys) };
    REQUIRE(inGsc.has_value());
    CHECK(inGsc->filename() == "sys.gsc");

    std::optional<std::filesystem::path> inCsc{ cscDoc.ResolveInclude(sys) };
    REQUIRE(inCsc.has_value());
    CHECK(inCsc->filename() == "sys.csc");

    // a .gsc document doesn't use the .csc files
    IncludeDirective onlyCsc{ false, "scripts/core/only_csc", 0, 0, 0 };
    CHECK_FALSE(gscDoc.ResolveInclude(onlyCsc).has_value());
    CHECK(cscDoc.ResolveInclude(onlyCsc).has_value());

    // with an extension, the path is exact
    IncludeDirective exact{ false, "scripts/core/sys.csc", 0, 0, 0 };
    std::optional<std::filesystem::path> exactInGsc{ gscDoc.ResolveInclude(exact) };
    REQUIRE(exactInGsc.has_value());
    CHECK(exactInGsc->filename() == "sys.csc");

    // the #include is the same as #using, the path isn't found if it doesn't exist
    CHECK_FALSE(gscDoc.ResolveInclude({ false, "scripts/core/missing", 0, 0, 0 }).has_value());
}

TEST_CASE("vscode document: #insert uses the exact path", "[gsc][vscode]") {
    acts_test::TempDir dir{ "vscode_insert" };
    dir.Write("scripts/shared/shared.gsh", "");
    dir.Write("scripts/shared/shared.gsc", "");

    TextDocument doc{};
    doc.uri = PathToUri(dir / "main.gsc");
    doc.roots = { dir.Path() };

    std::optional<std::filesystem::path> header{ doc.ResolveInclude({ true, "scripts\\shared\\shared.gsh", 0, 0, 0 }) };
    REQUIRE(header.has_value());
    CHECK(header->filename() == "shared.gsh");

    // no extension added
    CHECK_FALSE(doc.ResolveInclude({ true, "scripts/shared/shared", 0, 0, 0 }).has_value());
}

TEST_CASE("vscode document: the roots are searched before the directory of the document", "[gsc][vscode]") {
    acts_test::TempDir dir{ "vscode_roots" };
    dir.Write("a/x.gsc", "");
    dir.Write("b/x.gsc", "");
    dir.Write("b/y.gsc", "");
    dir.Write("local/x.gsc", "");
    dir.Write("local/z.gsc", "");

    TextDocument doc{};
    doc.uri = PathToUri(dir / "local/main.gsc");
    doc.roots = { dir / "a", dir / "b" };

    // first root
    std::optional<std::filesystem::path> x{ doc.ResolveInclude({ false, "x", 0, 0, 0 }) };
    REQUIRE(x.has_value());
    CHECK(x->parent_path().filename() == "a");

    // next root
    std::optional<std::filesystem::path> y{ doc.ResolveInclude({ false, "y", 0, 0, 0 }) };
    REQUIRE(y.has_value());
    CHECK(y->parent_path().filename() == "b");

    // directory of the document
    std::optional<std::filesystem::path> z{ doc.ResolveInclude({ false, "z", 0, 0, 0 }) };
    REQUIRE(z.has_value());
    CHECK(z->parent_path().filename() == "local");

    // without roots
    doc.roots.clear();
    std::optional<std::filesystem::path> local{ doc.ResolveInclude({ false, "x", 0, 0, 0 }) };
    REQUIRE(local.has_value());
    CHECK(local->parent_path().filename() == "local");
}

TEST_CASE("vscode document: the definitions are the files of the paths", "[gsc][vscode]") {
    acts_test::TempDir dir{ "vscode_definitions" };
    dir.Write("scripts/core/sys.gsc", "");
    dir.Write("typing.gsh", "");

    TextDocument doc{};
    doc.uri = PathToUri(dir / "main.gsc");
    doc.roots = { dir.Path() };
    doc.text = "#using scripts\\core\\sys;\n#insert typing.gsh;\nfunction f() {}\n";

    // on the path
    std::vector<DefinitionLink> links{ doc.GetDefinitions(0, 12) };
    REQUIRE(links.size() == 1);
    CHECK(links[0].startCharacter == 7);
    CHECK(links[0].endCharacter == 7 + std::string{ "scripts\\core\\sys" }.size());
    CHECK(links[0].target.filename() == "sys.gsc");

    // the limits of the path
    CHECK(doc.GetDefinitions(0, 7).size() == 1);
    CHECK(doc.GetDefinitions(0, links[0].endCharacter).size() == 1);

    std::vector<DefinitionLink> insert{ doc.GetDefinitions(1, 10) };
    REQUIRE(insert.size() == 1);
    CHECK(insert[0].target.filename() == "typing.gsh");

    // on the keyword, on another line, or outside of the text
    CHECK(doc.GetDefinitions(0, 2).empty());
    CHECK(doc.GetDefinitions(2, 3).empty());
    CHECK(doc.GetDefinitions(50, 0).empty());

    // file not found
    doc.text = "#using scripts\\core\\missing;\n";
    CHECK(doc.GetDefinitions(0, 12).empty());
}

TEST_CASE("vscode document: the #insert are applied in the directory of the document", "[gsc][vscode]") {
    acts_test::TempDir dir{ "vscode_insert_file" };
    dir.Write("typing.gsh", "#constexpr TEST_INSERT = 5;\n#define TEST_INSERT_DEFINE 5");

    const char* source{ "#insert typing.gsh;\n"
                        "#static_assert(TEST_INSERT == 5, \"#constexpr value not inserted\" );\n"
                        "#static_assert(TEST_INSERT_DEFINE == 5, \"#define value not inserted\" );\n" };

    // directory of the document
    TextDocument doc{};
    doc.uri = PathToUri(dir / "typing.gsc");
    std::vector<ReportedDiagnostic> reported{ SetDocumentText(doc, source) };
    CHECK(reported.empty());

    // root of the editor
    TextDocument rooted{};
    rooted.uri = PathToUri(dir / "sub/typing.gsc");
    rooted.roots = { dir.Path() };
    reported = SetDocumentText(rooted, source);
    CHECK(reported.empty());

    // the inserted values are checked
    TextDocument wrong{};
    wrong.uri = PathToUri(dir / "typing.gsc");
    reported = SetDocumentText(wrong, "#insert typing.gsh;\n#static_assert(TEST_INSERT == 6, \"wrong value\");\n");
    REQUIRE(reported.size() == 1);
    CHECK(reported[0].message == "Static assertion failed: wrong value");

    // missing file
    TextDocument missing{};
    missing.uri = PathToUri(dir / "typing.gsc");
    reported = SetDocumentText(missing, "#insert missing.gsh;\n");
    CHECK_FALSE(reported.empty());
}

TEST_CASE("vscode document: no type hint for the constexpr of an inserted file", "[gsc][vscode]") {
    acts_test::TempDir dir{ "vscode_insert_hints" };
    dir.Write("typing.gsh", "#constexpr TEST_INSERT = 5;\n#define TEST_INSERT_DEFINE 5");

    TextDocument doc{};
    doc.uri = PathToUri(dir / "typing.gsc");
    SetDocumentText(doc, "#insert typing.gsh;\nfunction f() {\n    x = TEST_INSERT;\n}\n");

    // the inserted constexpr is located in the line of the #insert, nothing should be shown after the directive
    std::vector<TypeHint> hints{ doc.GetTypeHints(0, 100) };
    for (const TypeHint& hint : hints) {
        INFO("hint " << hint.line << ":" << hint.character << " " << hint.label);
    }
    REQUIRE(hints.size() == 1);
    CHECK(hints[0].line == 2);
    CHECK(hints[0].label == ": integer");
}

TEST_CASE("vscode document: the definition of a variable or of a parameter", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "function f(p) {\n    a = 1;\n    b = a + p;\n}\n");

    // the use of a: the first assignment
    std::vector<DefinitionLink> variable{ doc.GetDefinitions(2, 8) };
    REQUIRE(variable.size() == 1);
    CHECK(variable[0].line == 2);
    CHECK(variable[0].startCharacter == 8);
    CHECK(variable[0].endCharacter == 9);
    CHECK(variable[0].target.empty());
    CHECK(variable[0].targetLine == 1);
    CHECK(variable[0].targetStartCharacter == 4);
    CHECK(variable[0].targetEndCharacter == 5);

    // the use of the param
    std::vector<DefinitionLink> param{ doc.GetDefinitions(2, 12) };
    REQUIRE(param.size() == 1);
    CHECK(param[0].target.empty());
    CHECK(param[0].targetLine == 0);
    CHECK(param[0].targetStartCharacter == 11);
    CHECK(param[0].targetEndCharacter == 12);

    // on the operator, the keyword, or after the text
    CHECK(doc.GetDefinitions(2, 10).empty());
    CHECK(doc.GetDefinitions(0, 2).empty());
    CHECK(doc.GetDefinitions(50, 0).empty());
}

TEST_CASE("vscode document: the definition of a foreach variable", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "function f(arr) {\n    foreach (k, v in arr) {\n        x = k + v;\n    }\n}\n");

    std::vector<DefinitionLink> key{ doc.GetDefinitions(2, 12) };
    REQUIRE(key.size() == 1);
    CHECK(key[0].targetLine == 1);
    CHECK(key[0].targetStartCharacter == 13);
}

TEST_CASE("vscode document: the definition of a constexpr of the document", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "#constexpr MY_CONST = 5;\nfunction f() {\n    x = MY_CONST;\n}\n");

    std::vector<DefinitionLink> links{ doc.GetDefinitions(2, 10) };
    REQUIRE(links.size() == 1);
    CHECK(links[0].line == 2);
    CHECK(links[0].startCharacter == 8);
    CHECK(links[0].endCharacter == 16);
    CHECK(links[0].target.empty());
    CHECK(links[0].targetLine == 0);
    CHECK(links[0].targetStartCharacter == 11);
    CHECK(links[0].targetEndCharacter == 19);
}

TEST_CASE("vscode document: the definition of a constexpr of an inserted file", "[gsc][vscode]") {
    acts_test::TempDir dir{ "vscode_definition_insert" };
    dir.Write("typing.gsh", "#constexpr TEST_INSERT = 5;\n#define TEST_INSERT_DEFINE 5");
    dir.Write("nested.gsh", "#insert deep.gsh;\n");
    dir.Write("deep.gsh", "\n#constexpr DEEP = 1;\n");

    TextDocument doc{};
    doc.uri = PathToUri(dir / "typing.gsc");
    SetDocumentText(
        doc,
        "#insert typing.gsh;\n#insert nested.gsh;\nfunction f() {\n    x = TEST_INSERT;\n    y = DEEP;\n}\n"
    );

    // the file is the inserted one, not the line of the #insert
    std::vector<DefinitionLink> direct{ doc.GetDefinitions(3, 10) };
    REQUIRE(direct.size() == 1);
    CHECK(direct[0].line == 3);
    CHECK(direct[0].target.filename() == "typing.gsh");
    CHECK(direct[0].targetLine == 0);
    CHECK(direct[0].targetStartCharacter == 11);
    CHECK(direct[0].targetEndCharacter == 22);

    // inserted by an inserted file
    std::vector<DefinitionLink> nested{ doc.GetDefinitions(4, 9) };
    REQUIRE(nested.size() == 1);
    CHECK(nested[0].target.filename() == "deep.gsh");
    CHECK(nested[0].targetLine == 1);
    CHECK(nested[0].targetStartCharacter == 11);
    CHECK(nested[0].targetEndCharacter == 15);

    // the path of the #insert is still a link to the file
    std::vector<DefinitionLink> path{ doc.GetDefinitions(0, 10) };
    REQUIRE(path.size() == 1);
    CHECK(path[0].target.filename() == "typing.gsh");
}

TEST_CASE("vscode document: no definition for the names without declaration", "[gsc][vscode]") {
    TextDocument doc{};
    SetDocumentText(doc, "function f() {\n    x = self;\n    y = level;\n    z = unknown_name;\n}\n");

    CHECK(doc.GetDefinitions(1, 8).empty()); // self
    CHECK(doc.GetDefinitions(2, 8).empty()); // global (unknown without the context of the vm)
    CHECK(doc.GetDefinitions(3, 8).empty()); // not declared
}

TEST_CASE(
    "vscode document: the names of the static asserts and of the constexpr values keep their definition",
    "[gsc][vscode]"
) {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> reported{
        SetDocumentText(doc, "#constexpr A = 2;\n#constexpr B = A * 3;\n#static_assert(B == 6);\n")
    };
    CHECK(reported.empty());

    // A in the value of B
    std::vector<DefinitionLink> inConstexpr{ doc.GetDefinitions(1, 15) };
    REQUIRE(inConstexpr.size() == 1);
    CHECK(inConstexpr[0].targetLine == 0);
    CHECK(inConstexpr[0].targetStartCharacter == 11);
    CHECK(inConstexpr[0].targetEndCharacter == 12);

    // B in the static assert
    std::vector<DefinitionLink> inAssert{ doc.GetDefinitions(2, 15) };
    REQUIRE(inAssert.size() == 1);
    CHECK(inAssert[0].targetLine == 1);
    CHECK(inAssert[0].targetStartCharacter == 11);

    // and the hover has the computed value
    AstNode* node{ doc.FindNodeAt(2, 15) };
    REQUIRE(node != nullptr);
    CHECK(node->Is<AstIdentifier>());
    CHECK(doc.GetHoverText(*node).find("constexpr `B` = `6`") != std::string::npos);
}

TEST_CASE("vscode document: the hover on constexpr() shows the computed value", "[gsc][vscode]") {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> reported{ SetDocumentText(
        doc,
        "#constexpr A = 2;\nfunction f() {\n    if (constexpr(A == 2)) {\n        x = 1;\n    }\n}\n"
    ) };
    CHECK(reported.empty());

    // on the operator
    AstNode* node{ doc.FindNodeAt(2, 10) };
    REQUIRE(node != nullptr);
    CHECK(node->Is<AstConstEval>());
    CHECK(doc.GetHoverText(*node).find("constexpr value: `1`") != std::string::npos);

    // the node of the document isn't replaced
    AstNode* use{ doc.FindNodeAt(2, 18) };
    REQUIRE(use != nullptr);
    CHECK(use->Is<AstIdentifier>());
}

TEST_CASE("vscode document: the errors of the optimizer are reported", "[gsc][vscode]") {
    TextDocument doc{};
    std::vector<ReportedDiagnostic> reported{
        SetDocumentText(doc, "function f() {\n    x = constexpr(func());\n    y = 1 / 0;\n}\n")
    };

    size_t errors{};
    size_t warnings{};
    for (const ReportedDiagnostic& diag : reported) {
        INFO("diagnostic " << diag.startLine << ": " << diag.message);
        if (diag.lvl == core::logs::LVL_ERROR) {
            errors++;
            CHECK(diag.message == "The value of constexpr() isn't a constant");
            CHECK(diag.startLine == 2);
        } else if (diag.lvl == core::logs::LVL_WARNING) {
            warnings++;
            CHECK(diag.message.find("Division by zero") != std::string::npos);
            CHECK(diag.startLine == 3);
        }
    }
    CHECK(errors == 1);
    CHECK(warnings == 1);
}
