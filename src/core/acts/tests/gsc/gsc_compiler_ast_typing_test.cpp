#include <includes.hpp>

#include <tests/gsc/gsc_ast_test_utils.hpp>

using namespace gsc_ast_test;

/*
 * Tests of the types computed on the AST nodes (gsc_compiler_ast_types.cpp).
 */

namespace {
    struct TypingCase {
        const char* expr;
        AstDataType type;
        size_t warnings;
    };

    size_t CountWarnings(const AstParseResult& res) {
        size_t count{};
        for (const AstDiagnostic& diag : res.diagnostics) {
            if (diag.level == AST_DIAG_WARNING) {
                count++;
            }
        }
        return count;
    }

    // check the type of the expression and the number of warnings
    void CheckTypingCases(const std::vector<TypingCase>& cases) {
        for (const TypingCase& c : cases) {
            INFO("expression: " << c.expr);
            AstParseResult res{};
            const AstExpr& expr{ ParseExpression(res, c.expr) };
            CHECK(expr.dataType == c.type);
            CHECK(CountWarnings(res) == c.warnings);
        }
    }

    // parse a function using the statements and return the expression of the first statement
    const AstExpr& ParseFirstStatementExpr(AstParseResult& res, const std::string& source) {
        res = ParseOk(source);
        REQUIRE(res.prog->items.size() >= 1);
        const AstFunction& func{ As<AstFunction>(res.prog->items.back()) };
        REQUIRE(func.body != nullptr);
        REQUIRE(func.body->stmts.size() >= 1);
        const AstExprStmt& stmt{ As<AstExprStmt>(func.body->stmts[0]) };
        REQUIRE(stmt.expr != nullptr);
        return *stmt.expr;
    }
} // namespace

TEST_CASE("typing: the default type is any", "[gsc][ast][typing]") {
    AstProg prog{};
    AstIdentifier idf{};
    CHECK(prog.dataType == ADT_ANY);
    CHECK(idf.dataType == ADT_ANY);
    CHECK(ADT_ANY == 0);
}

TEST_CASE("typing: constants have the type of their data", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "1", ADT_INTEGER, 0 },
            { "1.5", ADT_FLOAT, 0 },
            { "true", ADT_INTEGER, 0 },
            { "false", ADT_INTEGER, 0 },
            { "undefined", ADT_UNDEFINED, 0 },
            { "\"str\"", ADT_STRING, 0 },
            { "&\"str\"", ADT_LOCALIZED_STRING, 0 },
            { "#\"str\"", ADT_XHASH, 0 },
            { "#name", ADT_XHASH_SCR, 0 },
            { "%anim", ADT_ANIMATION, 0 },
            { "(1, 2, 3)", ADT_VECTOR3, 0 },
            { "[1, 2]", ADT_ARRAY, 0 },
            { "&func", ADT_FUNCTION, 0 },
        }
    );
}

TEST_CASE("typing: function references and lambdas are functions", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "&custom_function", ADT_FUNCTION, 0 },
            { "&nsp::nsp_function", ADT_FUNCTION, 0 },
            { "(x, y) { return x + y; }", ADT_FUNCTION, 0 },
            // function or undefined, not a function only
            { "@nsp<scripts/path>::nsp_function", ADT_ANY, 0 },
        }
    );
}

TEST_CASE("typing: function declarations aren't functions", "[gsc][ast][typing]") {
    AstParseResult res{ ParseOk("function test() {\n    value = (x) { return x; };\n}\n") };
    REQUIRE(res.prog->items.size() == 1);
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    CHECK(func.dataType == ADT_ANY);
}

TEST_CASE("typing: unknown values are any", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "a", ADT_ANY, 0 },
            { "a.b", ADT_ANY, 0 },
            { "a[0]", ADT_ANY, 0 },
            { "func()", ADT_ANY, 0 },
        }
    );
}

TEST_CASE("typing: constexpr identifiers use the type of their value", "[gsc][ast][typing]") {
    AstParseResult res{};
    const AstExpr& expr{ ParseFirstStatementExpr(res, "#define C = 1.5;\nfunction test() {\n    C + 1;\n}\n") };
    CHECK(expr.dataType == ADT_FLOAT);
    CHECK(CountWarnings(res) == 0);
}

TEST_CASE("typing: comparisons, boolean operators and is give a bool (int)", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "a == 1", ADT_INTEGER, 0 },
            { "a != 1", ADT_INTEGER, 0 },
            { "a === 1", ADT_INTEGER, 0 },
            { "a !== 1", ADT_INTEGER, 0 },
            { "a < 1", ADT_INTEGER, 0 },
            { "a <= 1", ADT_INTEGER, 0 },
            { "a > 1", ADT_INTEGER, 0 },
            { "a >= 1", ADT_INTEGER, 0 },
            { "a <== 1", ADT_INTEGER, 0 },
            { "a >== 1", ADT_INTEGER, 0 },
            { "a && b", ADT_INTEGER, 0 },
            { "a || b", ADT_INTEGER, 0 },
            { "!a", ADT_INTEGER, 0 },
            { "a is undefined", ADT_INTEGER, 0 },
            { "a is not true", ADT_INTEGER, 0 },
        }
    );
}

TEST_CASE("typing: bitwise operators", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "1 | 2", ADT_INTEGER, 0 },
            { "1 ^ 2", ADT_INTEGER, 0 },
            { "1 & 2", ADT_INTEGER, 0 },
            { "1 << 2", ADT_INTEGER, 0 },
            { "1 >> 2", ADT_INTEGER, 0 },
            { "a | 1", ADT_ANY, 0 },
            { "1 & a", ADT_ANY, 0 },
            { "1.5 | 2", ADT_ANY, 1 },
            { "1 << \"a\"", ADT_ANY, 1 },
            { "~1", ADT_INTEGER, 0 },
            { "~a", ADT_ANY, 0 },
            { "~1.5", ADT_ANY, 1 },
        }
    );
}

TEST_CASE("typing: arithmetic operators", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "1 - 2", ADT_INTEGER, 0 },
            { "1 * 2", ADT_INTEGER, 0 },
            { "4 / 2", ADT_INTEGER, 0 },
            { "5 % 2", ADT_INTEGER, 0 },
            { "1 * 2.5", ADT_FLOAT, 0 },
            { "2.5 / 2", ADT_FLOAT, 0 },
            { "a - 1", ADT_ANY, 0 },
            { "1.5 * a", ADT_ANY, 0 },
            { "\"a\" - 1", ADT_ANY, 1 },
            { "undefined * 2", ADT_ANY, 1 },
            { "#\"a\" / 2", ADT_ANY, 1 },
        }
    );
}

TEST_CASE("typing: vector arithmetic", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "(1, 2, 3) + (1, 2, 3)", ADT_VECTOR3, 0 },
            { "(1, 2, 3) - (1, 2, 3)", ADT_VECTOR3, 0 },
            { "(1, 2, 3) * (1, 2, 3)", ADT_VECTOR3, 0 },
            { "(1, 2, 3) / (1, 2, 3)", ADT_VECTOR3, 0 },
            { "(1, 2, 3) % (1, 2, 3)", ADT_VECTOR3, 0 },
            { "(1, 2, 3) * 2", ADT_VECTOR3, 0 },
            { "(1, 2, 3) / 2.5", ADT_VECTOR3, 0 },
            { "(1, 2, 3) + 1", ADT_VECTOR3, 0 },
            // the rules aren't commutative
            { "2 * (1, 2, 3)", ADT_ANY, 1 },
            { "(1, 2, 3) - a", ADT_ANY, 0 },
            { "(1, 2, 3) * \"a\"", ADT_ANY, 1 },
            { "(1, 2, 3) - undefined", ADT_ANY, 1 },
        }
    );
}

TEST_CASE("typing: addition", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            // numbers
            { "1 + 2", ADT_INTEGER, 0 },
            { "1 + 1.5", ADT_FLOAT, 0 },
            { "1.5 + 1", ADT_FLOAT, 0 },
            { "1.5 + 1.5", ADT_FLOAT, 0 },
            { "a + 1", ADT_ANY, 0 },
            { "1 + a", ADT_ANY, 0 },
            // strings, with everything defined and known
            { "\"a\" + \"b\"", ADT_STRING, 0 },
            { "\"a\" + 1", ADT_STRING, 0 },
            { "1 + \"a\"", ADT_STRING, 0 },
            { "5 + \"\"", ADT_STRING, 0 },
            { "[1] + \"a\"", ADT_STRING, 0 },
            { "\"a\" + [1]", ADT_STRING, 0 },
            { "\"\" + (2 + 4)", ADT_STRING, 0 },
            { "\"a\" + 1.5", ADT_STRING, 0 },
            { "\"a\" + a", ADT_ANY, 0 },
            { "a + \"a\"", ADT_ANY, 0 },
            { "\"a\" + undefined", ADT_ANY, 1 },
            { "undefined + \"a\"", ADT_ANY, 1 },
            // hashes
            { "#\"a\" + 1", ADT_XHASH, 0 },
            { "#\"a\" + \"b\"", ADT_XHASH, 0 },
            { "#\"\" + (\"\" + (2 + 4))", ADT_XHASH, 0 },
            { "\"a\" + #\"a\"", ADT_STRING, 0 },
            { "1 + #\"a\"", ADT_ANY, 1 },
            { "#name + 1", ADT_XHASH, 0 },
            { "#\"a\" + a", ADT_ANY, 0 },
            { "#\"a\" + undefined", ADT_ANY, 1 },
            // others
            { "undefined + undefined", ADT_ANY, 1 },
            { "(1, 2, 3) + \"a\"", ADT_STRING, 0 },
            { "[1] + 1", ADT_ANY, 1 },
        }
    );
}

TEST_CASE("typing: ?? operator", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            // undefined on the left: the right value is used
            { "undefined ?? 1", ADT_INTEGER, 0 },
            { "undefined ?? \"a\"", ADT_STRING, 0 },
            { "undefined ?? a", ADT_ANY, 0 },
            // defined on the left: its type is used
            { "1 ?? \"a\"", ADT_INTEGER, 0 },
            { "1.5 ?? 2", ADT_FLOAT, 0 },
            // unknown on the left
            { "a ?? 1", ADT_ANY, 0 },
        }
    );
}

TEST_CASE("typing: ternary", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "a ? 1 : 2", ADT_INTEGER, 0 },
            { "a ? \"a\" : \"b\"", ADT_STRING, 0 },
            { "a ? 1 : \"a\"", ADT_ANY, 0 },
            { "a ? 1 : b", ADT_ANY, 0 },
            // the condition should be an int or any
            { "1 ? 1 : 2", ADT_INTEGER, 0 },
            { "(a == 1) ? 1 : 2", ADT_INTEGER, 0 },
            { "\"a\" ? 1 : 2", ADT_INTEGER, 1 },
            { "1.5 ? 1 : 2", ADT_INTEGER, 1 },
            { "undefined ? 1 : 2", ADT_INTEGER, 1 },
        }
    );
}

TEST_CASE("typing: increment and decrement keep the type of the operand", "[gsc][ast][typing]") {
    AstParseResult res{};

    SECTION("any") {
        const AstExpr& expr{ ParseFirstStatementExpr(res, "function test(a) {\n    a++;\n}\n") };
        CHECK(expr.dataType == ADT_ANY);
        CHECK(CountWarnings(res) == 0);
    }

    SECTION("int") {
        const AstExpr& expr{ ParseFirstStatementExpr(res, "#define C = 1;\nfunction test() {\n    ++C;\n}\n") };
        CHECK(expr.dataType == ADT_INTEGER);
        CHECK(CountWarnings(res) == 0);
    }

    SECTION("float") {
        const AstExpr& expr{ ParseFirstStatementExpr(res, "#define C = 1.5;\nfunction test() {\n    C--;\n}\n") };
        CHECK(expr.dataType == ADT_FLOAT);
        CHECK(CountWarnings(res) == 0);
    }

    SECTION("other types warn") {
        const AstExpr& expr{ ParseFirstStatementExpr(res, "#define S = \"str\";\nfunction test() {\n    S++;\n}\n") };
        CHECK(expr.dataType == ADT_ANY);
        CHECK(CountWarnings(res) == 1);
    }
}

TEST_CASE("typing: compound assignments use the operator type", "[gsc][ast][typing]") {
    AstParseResult res{};

    SECTION("any target") {
        const AstExpr& expr{ ParseFirstStatementExpr(res, "function test(a) {\n    a += 1;\n}\n") };
        CHECK(expr.dataType == ADT_ANY);
        CHECK(CountWarnings(res) == 0);
    }

    SECTION("float target") {
        const AstExpr& expr{ ParseFirstStatementExpr(res, "#define C = 1.5;\nfunction test() {\n    C *= 2;\n}\n") };
        CHECK(expr.dataType == ADT_FLOAT);
        CHECK(CountWarnings(res) == 0);
    }

    SECTION("bitwise with a float warns") {
        const AstExpr& expr{ ParseFirstStatementExpr(res, "#define C = 1.5;\nfunction test() {\n    C |= 2;\n}\n") };
        CHECK(expr.dataType == ADT_ANY);
        CHECK(CountWarnings(res) == 1);
    }
}

TEST_CASE("typing: the warnings are located on the operator", "[gsc][ast][typing]") {
    AstParseResult res{};
    ParseExpression(res, "1.5 | 2");
    REQUIRE(res.diagnostics.size() == 1);
    CHECK(res.diagnostics[0].level == AST_DIAG_WARNING);
    CHECK(res.diagnostics[0].loc.line == 2);
    // value = 1.5 | 2; -> the | is at the column 16
    CHECK(res.diagnostics[0].loc.column == 16);
    CHECK_FALSE(res.HasErrors());
}

TEST_CASE("typing: constexpr(value) has the type of the value", "[gsc][ast][typing]") {
    CheckTypingCases(
        {
            { "constexpr(1 + 2)", ADT_INTEGER, 0 },
            { "constexpr(\"a\")", ADT_STRING, 0 },
            { "constexpr(a)", ADT_ANY, 0 },
        }
    );
}

namespace {
    // parse a function with a body and return the number of warnings and hints
    struct DiagnosticCounts {
        size_t warnings;
        size_t hints;
    };

    DiagnosticCounts CountBodyDiagnostics(const std::string& stmts, const std::string& params = "p") {
        AstParseResult res{ ParseOk("function test(" + params + ") {\n" + stmts + "\n}\n") };
        DiagnosticCounts counts{};
        for (const AstDiagnostic& diag : res.diagnostics) {
            if (diag.level == AST_DIAG_WARNING) {
                counts.warnings++;
            } else if (diag.level == AST_DIAG_HINT) {
                counts.hints++;
            }
        }
        return counts;
    }
} // namespace

TEST_CASE("typing: the condition of the statements should be an integer", "[gsc][ast][typing]") {
    // the bool is an integer
    for (const char* stmt : { "if (1) {}",
                              "if (p == 1) {}",
                              "if (p) {}",
                              "if (isdefined(p)) {}",
                              "while (p < 3) {}",
                              "while (1) { break; }",
                              "do { } while (p);",
                              "for (i = 0; i < 3; i++) {}",
                              "for (;;) { break; }",
                              "if (constexpr(1 == 1)) {}" }) {
        INFO("statement: " << stmt);
        DiagnosticCounts counts{ CountBodyDiagnostics(stmt) };
        CHECK(counts.warnings == 0);
        CHECK(counts.hints == 0);
    }
}

TEST_CASE("typing: the condition of the statements with another type is a warning", "[gsc][ast][typing]") {
    for (const char* stmt : { "if (\"text\") {}",
                              "if (undefined) {}",
                              "if (1.5) {}",
                              "if ((1, 2, 3)) {}",
                              "while (\"text\") { break; }",
                              "do { } while (undefined);",
                              "for (i = 0; \"text\"; i++) { break; }",
                              "if (constexpr(\"a\" + \"b\")) {}" }) {
        INFO("statement: " << stmt);
        DiagnosticCounts counts{ CountBodyDiagnostics(stmt) };
        CHECK(counts.warnings == 1);
    }
}

TEST_CASE("typing: the condition that can have another type is a hint", "[gsc][ast][typing]") {
    DiagnosticCounts counts{ CountBodyDiagnostics("v = undefined;\nif (p) {\n    v = 1;\n}\nif (v) {}") };
    CHECK(counts.warnings == 0);
    CHECK(counts.hints == 1);

    // narrowed by isdefined
    counts = CountBodyDiagnostics("v = undefined;\nif (p) {\n    v = 1;\n}\nif (isdefined(v) && v) {}");
    CHECK(counts.warnings == 0);
    CHECK(counts.hints == 0);
}

TEST_CASE("typing: the params of the operators have the types of the VM", "[gsc][ast][typing]") {
    AstResolveContext context{};
    const AstTypeSet str{ AstTypeSet::Of(ADT_STRING).Union(AstTypeSet::Of(ADT_XHASH)) };
    context.AddOperatorSignature("notify", { { str, AstTypeSet::Of(ADT_STRUCT) } });
    context.AddOperatorSignature("endon", { {}, str });
    context.AddOperatorSignature("flat_args", { { AstTypeSet::Of(ADT_ARRAY), AstTypeSet::Of(ADT_INTEGER) } });

    struct OperatorCase {
        const char* stmt;
        size_t warnings;
    };
    const OperatorCase cases[]{
        { "self notify(\"demo_event\", { #info: 42 });", 0 },
        { "self endon(\"death\", \"disconnected\");", 0 },
        { "self endon(#\"death\");", 0 },
        { "self NOTIFY(\"demo_event\");", 0 },
        { "a = flat_args(array(), 2);", 0 },
        { "a = flat_args(a, a.size);", 0 },
        { "self notify(#\"demo_event\", { #info: 42 }, 1, \"a\");", 0 },
        { "self notify(42);", 1 },
        { "self notify(\"demo_event\", 42);", 1 },
        { "self endon(\"death\", 1);", 1 },
        { "a = flat_args(1, \"2\");", 2 },
        // not the operator
        { "nsp::notify(42);", 0 },
    };

    for (const OperatorCase& c : cases) {
        INFO("statement: " << c.stmt);
        AstParseResult res{ ParseGscAst(std::format("function test(a) {{\n{}\n}}", c.stmt), &context) };
        REQUIRE(res.syntaxErrors == 0);
        CHECK(CountWarnings(res) == c.warnings);
    }
}
