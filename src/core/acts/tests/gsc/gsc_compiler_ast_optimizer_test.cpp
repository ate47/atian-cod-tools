#include <includes.hpp>

#include <tests/gsc/gsc_ast_test_utils.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>

using namespace gsc_ast_test;

/*
 * Tests of the constant optimizations of the AST (gsc_compiler_ast_optimizer.cpp).
 */

namespace {
    // same as OptimizeGscAst(prog, diagnostics), the warnings are ignored
    size_t OptimizeGscAst(AstProg& prog) {
        std::vector<AstDiagnostic> diagnostics{};
        return OptimizeGscAst(prog, diagnostics);
    }

    // optimize "value = <expr>;" and return the value
    const AstExpr& OptimizedValue(AstParseResult& res, const std::string& expr, size_t* count = nullptr) {
        const AstExpr& parsed{ ParseExpression(res, expr) };
        (void)parsed; // the parsed node can be replaced by the optimizer, don't use it
        size_t optimized{ OptimizeGscAst(*res.prog) };
        if (count) {
            *count = optimized;
        }
        const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
        const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
        REQUIRE(set.value != nullptr);
        return *set.value;
    }

    void CheckInt(const std::string& expr, int64_t value) {
        INFO("expression: " << expr);
        AstParseResult res{};
        const AstExpr& node{ OptimizedValue(res, expr) };
        const AstInteger* num{ node.As<AstInteger>() };
        REQUIRE(num != nullptr);
        CHECK(num->value == value);
        CHECK(num->dataType == ADT_INTEGER);
    }

    void CheckFloat(const std::string& expr, float value) {
        INFO("expression: " << expr);
        AstParseResult res{};
        const AstExpr& node{ OptimizedValue(res, expr) };
        const AstFloat* num{ node.As<AstFloat>() };
        REQUIRE(num != nullptr);
        CHECK(num->value == value);
        CHECK(num->dataType == ADT_FLOAT);
    }

    void CheckString(const std::string& expr, const std::string& value) {
        INFO("expression: " << expr);
        AstParseResult res{};
        const AstExpr& node{ OptimizedValue(res, expr) };
        const AstString* str{ node.As<AstString>() };
        REQUIRE(str != nullptr);
        CHECK(str->value == value);
        CHECK(str->dataType == ADT_STRING);
    }

    void CheckNotOptimized(const std::string& expr, AstType type) {
        INFO("expression: " << expr);
        AstParseResult res{};
        size_t count{ 99 };
        const AstExpr& node{ OptimizedValue(res, expr, &count) };
        CHECK(node.GetType() == type);
        CHECK(count == 0);
    }
} // namespace

TEST_CASE("optimizer: integer operations", "[gsc][ast][optimizer]") {
    CheckInt("5 + 5", 10);
    CheckInt("5 - 7", -2);
    CheckInt("6 * 7", 42);
    CheckInt("7 % 3", 1);
    CheckInt("6 | 1", 7);
    CheckInt("6 ^ 3", 5);
    CheckInt("6 & 3", 2);
    CheckInt("1 << 4", 16);
    CheckInt("32 >> 2", 8);
    // the integers are signed 64 bits
    CheckInt("2147483647 + 1", 2147483648);
    CheckInt("4294967296 + 1", 4294967297);
    CheckInt("1 << 32", 4294967296);
    CheckInt("1 << 62", 4611686018427387904);
    CheckInt("3037000499 * 3037000499", 9223372030926249001);
    CheckInt("9223372036854775806 + 1", 9223372036854775807);
}

TEST_CASE("optimizer: nested operations", "[gsc][ast][optimizer]") {
    CheckInt("1 + 2 * 3", 7);
    CheckInt("(1 + 2) * (3 + 4)", 21);

    AstParseResult res{};
    size_t count{};
    OptimizedValue(res, "(1 + 2) + 3", &count);
    CHECK(count == 2);
}

TEST_CASE("optimizer: the operations that can be different on the vm aren't optimized", "[gsc][ast][optimizer]") {
    // overflows of the signed 64 bits integers
    CheckNotOptimized("9223372036854775807 + 1", AST_BINARY);
    CheckNotOptimized("-9223372036854775807 - 2", AST_BINARY);
    CheckNotOptimized("4611686018427387904 * 2", AST_BINARY);
    CheckNotOptimized("3037000500 * 3037000500", AST_BINARY);
    CheckNotOptimized("1 << 63", AST_BINARY);
    // integer division, the result can be a float
    CheckNotOptimized("7 / 2", AST_BINARY);
    // negative modulo, division by 0
    CheckNotOptimized("-7 % 3", AST_BINARY);
    CheckNotOptimized("7 % 0", AST_BINARY);
    CheckNotOptimized("1 / 0.0", AST_BINARY);
    // negative shifts
    CheckNotOptimized("1 << 64", AST_BINARY);
    // unknown values
    CheckNotOptimized("a + 5", AST_BINARY);
    CheckNotOptimized("5 + a", AST_BINARY);
    CheckNotOptimized("!a", AST_UNARY);
}

TEST_CASE("optimizer: float operations", "[gsc][ast][optimizer]") {
    CheckFloat("1.5 + 2", 3.5f);
    CheckFloat("2 * 1.5", 3.0f);
    CheckFloat("1.5 - 0.5", 1.0f);
    CheckFloat("3.0 / 2", 1.5f);
}

TEST_CASE("optimizer: comparisons", "[gsc][ast][optimizer]") {
    CheckInt("1 < 2", 1);
    CheckInt("2 < 1", 0);
    CheckInt("2 <= 2", 1);
    CheckInt("3 > 2", 1);
    CheckInt("3 >= 4", 0);
    CheckInt("2 == 2", 1);
    CheckInt("2 != 2", 0);
    CheckInt("1.5 < 2", 1);
}

TEST_CASE("optimizer: unary operations", "[gsc][ast][optimizer]") {
    CheckInt("!0", 1);
    CheckInt("!5", 0);
    CheckInt("~0", -1);
    CheckInt("~5", -6);
}

TEST_CASE("optimizer: strings", "[gsc][ast][optimizer]") {
    CheckString("\"test\" + 5", "test5");
    CheckString("5 + \"test\"", "5test");
    CheckString("\"a\" + \"b\"", "ab");
    CheckString("\"a\" + \"b\" + 1 + 2", "ab12");
    CheckString("\"\" + (2 + 4)", "6");
    CheckString("\"x\" + -5", "x-5");

    // the float format depends on the vm
    CheckNotOptimized("\"a\" + 1.5", AST_BINARY);
    CheckNotOptimized("\"a\" + b", AST_BINARY);
    // other operators
    CheckNotOptimized("\"a\" - 1", AST_BINARY);
}

TEST_CASE("optimizer: hashes aren't modified", "[gsc][ast][optimizer]") {
    CheckNotOptimized("#\"a\" + 1", AST_BINARY);
    CheckNotOptimized("#\"a\" + \"b\"", AST_BINARY);
    CheckNotOptimized("\"a\" + #\"b\"", AST_BINARY);
    CheckNotOptimized("#name + 1", AST_BINARY);
}

TEST_CASE("optimizer: strings longer than the limit aren't created", "[gsc][ast][optimizer]") {
    std::string longString(200, 'a');
    CheckNotOptimized("\"" + longString + "\" + \"" + longString + "\"", AST_BINARY);
}

TEST_CASE("optimizer: ?? operator", "[gsc][ast][optimizer]") {
    CheckInt("undefined ?? 5", 5);
    CheckInt("5 ?? a", 5);
    CheckString("\"a\" ?? b", "a");
    CheckNotOptimized("a ?? 5", AST_BINARY);
}

TEST_CASE("optimizer: ternary with a constant condition", "[gsc][ast][optimizer]") {
    CheckInt("1 ? 2 : 3", 2);
    CheckInt("0 ? 2 : 3", 3);
    CheckInt("(1 + 1) ? 2 : 3", 2);
    CheckNotOptimized("a ? 2 : 3", AST_TERNARY);

    // the branches are optimized
    AstParseResult res{};
    const AstExpr& node{ OptimizedValue(res, "a ? 1 + 1 : 2 + 2") };
    const AstTernary& tern{ As<AstTernary>(node) };
    CHECK(As<AstInteger>(tern.onTrue).value == 2);
    CHECK(As<AstInteger>(tern.onFalse).value == 4);
}

TEST_CASE("optimizer: the location of the new node is the location of the operation", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    const AstExpr& node{ OptimizedValue(res, "5 + 5") };
    REQUIRE(node.Is<AstInteger>());
    CHECK(node.loc.line == 2);
    CHECK(node.loc.column == 12);
    CHECK(node.loc.endColumn == 17);
}

TEST_CASE("optimizer: the expressions are optimized everywhere", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk(
        "#define C = 1 + 1;\n"
        "function test(a = 1 + 1) {\n"
        "    if (1 + 1 == 2) {\n"
        "        b = [1 + 1, k: 2 + 2];\n"
        "        func(2 + 3, 4 + 5);\n"
        "        wait 1 + 2;\n"
        "    }\n"
        "}\n"
    ) };

    size_t count{ OptimizeGscAst(*res.prog) };
    // C, a, the condition (2 expressions), the array (2), the call (2), the wait
    CHECK(count == 9);

    CHECK(As<AstInteger>(As<AstConstExpr>(res.prog->items[0]).value).value == 2);

    const AstFunction& func{ As<AstFunction>(res.prog->items[1]) };
    CHECK(As<AstInteger>(func.params[0].defaultValue).value == 2);

    const AstIf& ifs{ As<AstIf>(func.body->stmts[0]) };
    CHECK(As<AstInteger>(ifs.cond).value == 1);

    const AstBlock& block{ As<AstBlock>(ifs.onTrue) };
    const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(block.stmts[0]).expr) };
    const AstArray& arr{ As<AstArray>(set.value) };
    CHECK(As<AstInteger>(arr.items[0].value).value == 2);
    CHECK(As<AstInteger>(arr.items[1].value).value == 4);

    const AstCall& call{ As<AstCall>(As<AstExprStmt>(block.stmts[1]).expr) };
    CHECK(As<AstInteger>(call.args[0]).value == 5);
    CHECK(As<AstInteger>(call.args[1]).value == 9);

    const AstOperator& wait{ As<AstOperator>(block.stmts[2]) };
    CHECK(As<AstInteger>(wait.value).value == 3);
}

TEST_CASE("optimizer: the left values are kept", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "a[1 + 1] = 2 + 3;") };
    OptimizeGscAst(*res.prog);

    const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(body.stmts[0]).expr) };
    const AstIndex& index{ As<AstIndex>(set.target) };
    CHECK(index.object->Is<AstIdentifier>());
    CHECK(As<AstInteger>(index.index).value == 2);
    CHECK(As<AstInteger>(set.value).value == 5);
}

TEST_CASE("optimizer: syntax errors don't break the optimizer", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseGscAst("function f() {\n    a = ;\n    b = 1 + 2;\n}\n") };
    REQUIRE(res.prog != nullptr);
    CHECK(res.HasErrors());
    CHECK(OptimizeGscAst(*res.prog) <= 1);
}

namespace {
    // optimize a statement and return the warnings
    std::vector<AstDiagnostic> OptimizeStatementWarnings(const std::string& stmt) {
        AstParseResult res{};
        ParseStatements(res, stmt);
        std::vector<AstDiagnostic> diagnostics{};
        OptimizeGscAst(*res.prog, diagnostics);
        return diagnostics;
    }
} // namespace

TEST_CASE("optimizer: division and modulo by zero are reported", "[gsc][ast][optimizer]") {
    for (const char* stmt : { "a = 5 / 0;",
                              "a = 5 % 0;",
                              "a = b / 0;",
                              "a = b % 0;",
                              "a = 5 / 0.0;",
                              "a /= 0;",
                              "a %= 0;",
                              "a = 5 / (1 - 1);" }) {
        INFO("statement: " << stmt);
        std::vector<AstDiagnostic> diagnostics{ OptimizeStatementWarnings(stmt) };
        REQUIRE(diagnostics.size() == 1);
        CHECK(diagnostics[0].level == AST_DIAG_WARNING);
        CHECK(diagnostics[0].loc.line == 2);
    }
}

TEST_CASE("optimizer: operations by zero aren't replaced", "[gsc][ast][optimizer]") {
    CheckNotOptimized("5 / 0", AST_BINARY);
    CheckNotOptimized("5 % 0", AST_BINARY);
}

TEST_CASE("optimizer: shifts out of range are reported", "[gsc][ast][optimizer]") {
    for (const char* stmt : { "a = b << 64;", "a = b >> 70;", "a = b << -1;", "a <<= 64;", "a >>= -2;" }) {
        INFO("statement: " << stmt);
        std::vector<AstDiagnostic> diagnostics{ OptimizeStatementWarnings(stmt) };
        REQUIRE(diagnostics.size() == 1);
        CHECK(diagnostics[0].level == AST_DIAG_WARNING);
    }
}

TEST_CASE("optimizer: valid operations have no warnings", "[gsc][ast][optimizer]") {
    for (const char* stmt : { "a = 5 / 2;",
                              "a = b / 2.5;",
                              "a = b % 3;",
                              "a = b << 63;",
                              "a = b >> 0;",
                              "a /= 2;",
                              "a <<= 1;",
                              "a = 0 / 5;" }) {
        INFO("statement: " << stmt);
        CHECK(OptimizeStatementWarnings(stmt).empty());
    }
}

TEST_CASE("optimizer: the warning is located on the operator", "[gsc][ast][optimizer]") {
    // line 2: "a = b / 0;" -> the / is at the column 6
    std::vector<AstDiagnostic> diagnostics{ OptimizeStatementWarnings("a = b / 0;") };
    REQUIRE(diagnostics.size() == 1);
    CHECK(diagnostics[0].loc.line == 2);
    CHECK(diagnostics[0].loc.column == 6);
}
