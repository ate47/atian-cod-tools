#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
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
