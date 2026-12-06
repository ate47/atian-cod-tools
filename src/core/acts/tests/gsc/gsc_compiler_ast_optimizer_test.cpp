#include <includes.hpp>

#include <tests/gsc/gsc_ast_test_utils.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>
#include <tools/gsc/gsc_opcodes.hpp>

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

/*
 * Hashes
 */

namespace {
    using tool::gsc::opcode::VmInfo;

    // VM with a hash supporting the addition of data (#, FNV), a hash without it (s) and a hash failing (o)
    VmInfo& HashTestVm() {
        static VmInfo vm{};
        static bool initialized{ [] {
            vm.name = "test";
            vm.RegisterVMHashOPCode('#', tool::gsc::opcode::OPCODE_GetHash, 8, [](const char* str, uint64_t start) {
                return start ? hash::Hash64A(str, start) : hash::Hash64A(str);
            });
            vm.RegisterVMHashOPCode('s', tool::gsc::opcode::OPCODE_GetHash, 8, [](const char* str, uint64_t start) {
                return start ? 0 : hash::HashT89Scr(str);
            });
            vm.RegisterVMHashOPCode('o', tool::gsc::opcode::OPCODE_GetHash, 8, [](const char* str, uint64_t start) {
                return 0;
            });
            return true;
        }() };
        (void)initialized;
        return vm;
    }

    // optimize "value = <expr>;" with the VM, the value is returned
    const AstExpr& OptimizedHashValue(AstParseResult& res, const std::string& expr, std::vector<AstDiagnostic>& diags) {
        ParseExpression(res, expr);
        OptimizeGscAst(*res.prog, diags, &HashTestVm());
        const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
        const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
        REQUIRE(set.value != nullptr);
        return *set.value;
    }

    size_t CountDiagnostics(const std::vector<AstDiagnostic>& diags, AstDiagnosticLevel level) {
        size_t count{};
        for (const AstDiagnostic& diag : diags) {
            if (diag.level == level) {
                count++;
            }
        }
        return count;
    }
} // namespace

TEST_CASE("optimizer: the hashes are computed with the vm", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    std::vector<AstDiagnostic> diags{};
    const AstHashString& hs{ As<AstHashString>(OptimizedHashValue(res, R"(#"abc")", diags)) };
    CHECK(hs.hash == hash::Hash64A("abc"));
    CHECK(diags.empty());
}

TEST_CASE("optimizer: the hash patterns use the value of the pattern", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    std::vector<AstDiagnostic> diags{};
    const AstHashString& hs{ As<AstHashString>(OptimizedHashValue(res, R"(#"hash_123abc")", diags)) };
    uint64_t pattern{};
    REQUIRE(hash::TryHashPattern("hash_123abc", pattern));
    CHECK(hs.hash == pattern);
    CHECK(diags.empty());
}

TEST_CASE("optimizer: a string that can't be hashed is an error", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    std::vector<AstDiagnostic> diags{};
    OptimizedHashValue(res, R"(o"abc")", diags);
    CHECK(CountDiagnostics(diags, AST_DIAG_ERROR) == 1);

    // nothing for an empty string
    AstParseResult emptyRes{};
    std::vector<AstDiagnostic> emptyDiags{};
    OptimizedHashValue(emptyRes, R"(o"")", emptyDiags);
    CHECK(emptyDiags.empty());
}

TEST_CASE("optimizer: hash + string adds the string to the hash", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    std::vector<AstDiagnostic> diags{};
    const AstHashString& hs{ As<AstHashString>(OptimizedHashValue(res, R"(#"abc" + "def")", diags)) };
    CHECK(hs.typeChar == 'x');
    CHECK(hs.value == "abcdef");
    // hash(a + b) = hash(b, hash(a))
    CHECK(hs.hash == hash::Hash64A("abcdef"));
    CHECK(hs.dataType == ADT_XHASH);
    CHECK(diags.empty());

    AstParseResult chain{};
    const AstHashString& chained{ As<AstHashString>(OptimizedHashValue(chain, R"(#"ab" + "c" + "d" + "ef")", diags)) };
    CHECK(chained.value == "abcdef");
    CHECK(chained.hash == hash::Hash64A("abcdef"));
}

TEST_CASE("optimizer: the string added to a hash pattern uses the hash of the pattern", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    std::vector<AstDiagnostic> diags{};
    const AstHashString& hs{ As<AstHashString>(OptimizedHashValue(res, R"(#"hash_123abc" + "x")", diags)) };
    uint64_t pattern{};
    REQUIRE(hash::TryHashPattern("hash_123abc", pattern));
    CHECK(hs.hash == hash::Hash64A("x", pattern));
}

TEST_CASE("optimizer: hash + empty string is the hash", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    std::vector<AstDiagnostic> diags{};
    const AstHashString& hs{ As<AstHashString>(OptimizedHashValue(res, R"(#"abc" + "")", diags)) };
    CHECK(hs.value == "abc");
    CHECK(hs.hash == hash::Hash64A("abc"));
    CHECK(diags.empty());

    // even for a hash that can't be extended
    AstParseResult noAdd{};
    const AstHashString& scr{ As<AstHashString>(OptimizedHashValue(noAdd, R"(s"abc" + "")", diags)) };
    CHECK(scr.typeChar == 's');
    CHECK(scr.hash == hash::HashT89Scr("abc"));
    CHECK(diags.empty());
}

TEST_CASE("optimizer: a hash type without data add is a warning", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    std::vector<AstDiagnostic> diags{};
    const AstExpr& node{ OptimizedHashValue(res, R"(s"abc" + "def")", diags) };
    CHECK(node.Is<AstBinary>());
    REQUIRE(diags.size() == 1);
    CHECK(diags[0].level == AST_DIAG_WARNING);
}

TEST_CASE("optimizer: string + hash adds the hash in hexadecimal", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    std::vector<AstDiagnostic> diags{};
    const AstString& str{ As<AstString>(OptimizedHashValue(res, R"("x" + #"abc")", diags)) };
    CHECK(str.value == std::format("x{:016x}", hash::Hash64A("abc")));
    CHECK(str.value.size() == 17);
    CHECK(diags.empty());

    // the types without data add can be added to a string
    AstParseResult scrRes{};
    const AstString& scr{ As<AstString>(OptimizedHashValue(scrRes, R"("x" + s"abc")", diags)) };
    CHECK(scr.value == std::format("x{:016x}", (uint64_t)hash::HashT89Scr("abc")));

    // the other values are converted before the hash
    AstParseResult chain{};
    const AstString& chained{ As<AstString>(OptimizedHashValue(chain, R"("x" + 5 + #"abc")", diags)) };
    CHECK(chained.value == std::format("x5{:016x}", hash::Hash64A("abc")));
}

TEST_CASE("optimizer: the other operations with the hashes aren't optimized", "[gsc][ast][optimizer]") {
    for (const char* expr : { R"(#"abc" + 1)",
                              R"(1 + #"abc")",
                              R"(#"abc" + #"def")",
                              R"(#"abc" - "def")",
                              R"(#"abc" * 2)",
                              R"(#"abc" + a)" }) {
        INFO("expression: " << expr);
        AstParseResult res{};
        std::vector<AstDiagnostic> diags{};
        const AstExpr& node{ OptimizedHashValue(res, expr, diags) };
        CHECK(node.Is<AstBinary>());
        CHECK(CountDiagnostics(diags, AST_DIAG_WARNING) == 0);
    }
}

TEST_CASE("optimizer: the hashes aren't optimized without the vm", "[gsc][ast][optimizer]") {
    AstParseResult res{};
    const AstExpr& parsed{ ParseExpression(res, R"(#"abc" + "def")") };
    (void)parsed;
    OptimizeGscAst(*res.prog);
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
    CHECK(set.value->Is<AstBinary>());
}

/*
 * constexpr
 */

namespace {
    const AstConstExpr& ConstExprAt(const AstParseResult& res, size_t index) {
        return As<AstConstExpr>(res.prog->items[index]);
    }

    // value of the first assignment of a function
    const AstExpr& FirstAssignedValue(const AstParseResult& res, size_t functionIndex) {
        const AstFunction& func{ As<AstFunction>(res.prog->items[functionIndex]) };
        const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
        REQUIRE(set.value != nullptr);
        return *set.value;
    }
} // namespace

TEST_CASE("constexpr: the value is computed to a single constant", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk(
        "#define A = 1 + 2;\n#define S = \"a\" + \"b\" + 1;\n#define F = 1.5 * 2;\n#define U = undefined ?? 5;\n"
    ) };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    CHECK(diags.empty());
    CHECK(As<AstInteger>(ConstExprAt(res, 0).value).value == 3);
    CHECK(As<AstString>(ConstExprAt(res, 1).value).value == "ab1");
    CHECK(As<AstFloat>(ConstExprAt(res, 2).value).value == 3.0f);
    CHECK(As<AstInteger>(ConstExprAt(res, 3).value).value == 5);
}

TEST_CASE("constexpr: the uses are replaced by the value", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk("#define A = 5;\n#define B = A * 2;\nfunction test() {\n    x = B + A;\n}\n") };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    CHECK(diags.empty());
    // B uses A
    CHECK(As<AstInteger>(ConstExprAt(res, 1).value).value == 10);
    // 10 + 5
    const AstInteger& sum{ As<AstInteger>(FirstAssignedValue(res, 2)) };
    CHECK(sum.value == 15);
    CHECK(sum.loc.line == 4);
}

TEST_CASE("constexpr: a vector of constants is a constant", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk("#define V = (1, 2, 1 + 2);\nfunction test() {\n    x = V;\n}\n") };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    CHECK(diags.empty());

    const AstVector& def{ As<AstVector>(ConstExprAt(res, 0).value) };
    CHECK(As<AstInteger>(def.z).value == 3);

    // the use is a copy of the vector
    const AstVector& use{ As<AstVector>(FirstAssignedValue(res, 1)) };
    CHECK(&use != &def);
    CHECK(As<AstInteger>(use.x).value == 1);
    CHECK(As<AstInteger>(use.y).value == 2);
    CHECK(As<AstInteger>(use.z).value == 3);
    CHECK(use.loc.line == 3);
}

TEST_CASE("constexpr: a redefinition is used by the next uses only", "[gsc][ast][optimizer]") {
    AstParseResult res{
        ParseOk("#define A = 1;\nfunction f() {\n    x = A;\n}\n#define A = 2;\nfunction g() {\n    y = A;\n}\n")
    };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    CHECK(As<AstInteger>(FirstAssignedValue(res, 1)).value == 1);
    CHECK(As<AstInteger>(FirstAssignedValue(res, 3)).value == 2);
}

TEST_CASE("constexpr: the value should be a constant", "[gsc][ast][optimizer]") {
    for (const char* define :
         { "#define F = func();", "#define C = [1, 2];", "#define B = unknown_name + 1;", "#define D = 1 + a;" }) {
        INFO("define: " << define);
        AstParseResult res{ ParseOk(std::string{ define } + "\nfunction test() {\n    x = F;\n}\n") };
        std::vector<AstDiagnostic> diags{};
        OptimizeGscAst(*res.prog, diags);
        REQUIRE(CountDiagnostics(diags, AST_DIAG_ERROR) == 1);
        CHECK(diags[0].loc.line == 1);
    }
}

TEST_CASE("constexpr: the uses of a constexpr that isn't a constant aren't replaced", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk("#define F = func();\nfunction test() {\n    x = F;\n}\n") };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    CHECK(FirstAssignedValue(res, 1).Is<AstIdentifier>());
}

TEST_CASE("constexpr: the left values aren't replaced", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk("#define A = 1;\nfunction test() {\n    A = 2;\n}\n") };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    const AstFunction& func{ As<AstFunction>(res.prog->items[1]) };
    const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
    CHECK(set.target->Is<AstIdentifier>());
}

TEST_CASE("constexpr: the hashes are computed with the vm", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk("#define H = #\"a\" + \"b\";\nfunction test() {\n    x = H;\n}\n") };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags, &HashTestVm());
    CHECK(diags.empty());

    const AstHashString& def{ As<AstHashString>(ConstExprAt(res, 0).value) };
    CHECK(def.value == "ab");
    CHECK(def.hash == hash::Hash64A("ab"));

    const AstHashString& use{ As<AstHashString>(FirstAssignedValue(res, 1)) };
    CHECK(use.value == "ab");
    CHECK(use.hash == hash::Hash64A("ab"));
}

TEST_CASE("constexpr: the constexpr scope only optimizes the constexpr", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk("#define A = 1 + 1;\nfunction test() {\n    x = 2 + 3;\n    y = A;\n}\n") };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags, nullptr, AST_OPTIMIZE_CONSTEXPR);
    CHECK(As<AstInteger>(ConstExprAt(res, 0).value).value == 2);

    const AstFunction& func{ As<AstFunction>(res.prog->items[1]) };
    const AstAssign& first{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
    const AstAssign& second{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[1]).expr) };
    CHECK(first.value->Is<AstBinary>());
    CHECK(second.value->Is<AstIdentifier>());
}

TEST_CASE("constexpr: the constexpr scope reports the values that aren't constants", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk("#define F = func();\n") };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags, nullptr, AST_OPTIMIZE_CONSTEXPR);
    CHECK(CountDiagnostics(diags, AST_DIAG_ERROR) == 1);
}

/*
 * String comparisons
 */

TEST_CASE("optimizer: the strings are compared", "[gsc][ast][optimizer]") {
    CheckInt(R"("abc" == "abc")", 1);
    CheckInt(R"("abc" === "abc")", 1);
    CheckInt(R"("abc" != "abc")", 0);
    CheckInt(R"("abc" !== "abc")", 0);
    CheckInt(R"("abc" == "abd")", 0);
    CheckInt(R"("abc" != "abd")", 1);
    CheckInt(R"("abc" == "ab")", 0);
    CheckInt(R"("a" + "bc" == "abc")", 1);
}

TEST_CASE("optimizer: the strings that only differ by the case aren't compared", "[gsc][ast][optimizer]") {
    // the result depends on the case sensitivity of the VM
    CheckNotOptimized(R"("abc" == "ABC")", AST_BINARY);
    CheckNotOptimized(R"("abc" != "ABC")", AST_BINARY);
    CheckNotOptimized(R"("abc" === "ABC")", AST_BINARY);
}

TEST_CASE("optimizer: the other comparisons with strings aren't optimized", "[gsc][ast][optimizer]") {
    CheckNotOptimized(R"("abc" < "abd")", AST_BINARY);
    CheckNotOptimized(R"("1" == 1)", AST_BINARY);
    CheckNotOptimized(R"("abc" == a)", AST_BINARY);
}

TEST_CASE("constexpr: a comparison of strings is a constant", "[gsc][ast][optimizer]") {
    AstParseResult res{
        ParseOk("#constexpr TEST_CONSTEXPR = \"aaa\" + \"42\";\n#constexpr TEST_BOOL = \"aaa42\" == TEST_CONSTEXPR;\n")
    };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    CHECK(diags.empty());
    CHECK(As<AstString>(ConstExprAt(res, 0).value).value == "aaa42");
    CHECK(As<AstInteger>(ConstExprAt(res, 1).value).value == 1);
}

/*
 * static assert
 */

namespace {
    std::vector<AstDiagnostic> OptimizeSource(const std::string& source, AstOptimizeScope scope = AST_OPTIMIZE_ALL) {
        AstParseResult res{ ParseOk(source) };
        std::vector<AstDiagnostic> diags{};
        OptimizeGscAst(*res.prog, diags, nullptr, scope);
        return diags;
    }
} // namespace

TEST_CASE("static assert: a true condition has no diagnostic", "[gsc][ast][optimizer]") {
    for (const char* source : { "#static_assert(1);",
                                "#static_assert(2 > 1);",
                                "#static_assert(true);",
                                "#static_assert(0.5);",
                                "#static_assert(1 + 1 == 2, \"math\");",
                                "#static_assert(\"a\" == \"a\");" }) {
        INFO("source: " << source);
        CHECK(OptimizeSource(source).empty());
    }
}

TEST_CASE("static assert: the condition can use the constexpr", "[gsc][ast][optimizer]") {
    std::vector<AstDiagnostic> diags{ OptimizeSource(
        "#constexpr A = 2;\n#constexpr B = A * 3;\n#static_assert(B == 6);\n#static_assert(B == A * 3, \"same\");\n"
    ) };
    CHECK(diags.empty());
}

TEST_CASE("static assert: a false condition is an error", "[gsc][ast][optimizer]") {
    for (const char* source : { "#static_assert(0);",
                                "#static_assert(1 == 2);",
                                "#static_assert(false);",
                                "#static_assert(0.0);",
                                "#static_assert(\"a\" == \"b\");" }) {
        INFO("source: " << source);
        std::vector<AstDiagnostic> diags{ OptimizeSource(source) };
        REQUIRE(diags.size() == 1);
        CHECK(diags[0].level == AST_DIAG_ERROR);
        CHECK(diags[0].message == "Static assertion failed");
        CHECK(diags[0].loc.line == 1);
    }
}

TEST_CASE("static assert: the message is reported", "[gsc][ast][optimizer]") {
    std::vector<AstDiagnostic> diags{
        OptimizeSource("#constexpr A = 1;\n#static_assert(A == 2, \"A should be 2\");\n")
    };
    REQUIRE(diags.size() == 1);
    CHECK(diags[0].level == AST_DIAG_ERROR);
    CHECK(diags[0].message == "Static assertion failed: A should be 2");
    CHECK(diags[0].loc.line == 2);
}

TEST_CASE("static assert: the condition should be a constant", "[gsc][ast][optimizer]") {
    for (const char* source : { "#static_assert(func());",
                                "#static_assert(a);",
                                "#static_assert(later);\n#constexpr later = 1;",
                                "#static_assert(\"text\");" }) {
        INFO("source: " << source);
        std::vector<AstDiagnostic> diags{ OptimizeSource(source) };
        REQUIRE(diags.size() == 1);
        CHECK(diags[0].level == AST_DIAG_ERROR);
        CHECK(diags[0].message == "The condition of the static assert isn't a constant number");
    }
}

TEST_CASE("static assert: the constexpr scope checks the static asserts", "[gsc][ast][optimizer]") {
    std::vector<AstDiagnostic> diags{ OptimizeSource(
        "#constexpr A = 1;\n#static_assert(A == 2);\nfunction test() {\n    x = A / 0;\n}\n",
        AST_OPTIMIZE_CONSTEXPR
    ) };
    // only the static assert, the function isn't optimized (no warning for the division)
    REQUIRE(diags.size() == 1);
    CHECK(diags[0].level == AST_DIAG_ERROR);
}

/*
 * constexpr(value)
 */

TEST_CASE("constexpr operator: the value is computed", "[gsc][ast][optimizer]") {
    CheckInt("constexpr(1 + 2 * 3)", 7);
    CheckInt("constexpr(\"a\" + \"b\" == \"ab\")", 1);
    CheckString("constexpr(\"a\" + 1 + 2)", "a12");
    CheckFloat("constexpr(1.5 * 2)", 3.0f);
    CheckInt("constexpr(constexpr(1 + 1) + 1)", 3);

    AstParseResult res{};
    const AstExpr& vec{ OptimizedValue(res, "constexpr((1, 2, 1 + 2))") };
    const AstVector& v{ As<AstVector>(vec) };
    CHECK(As<AstInteger>(v.z).value == 3);
}

TEST_CASE("constexpr operator: the constexpr values are used", "[gsc][ast][optimizer]") {
    AstParseResult res{ ParseOk(
        "#constexpr DEFINED_STUFF = 2;\nfunction test() {\n    if (constexpr(DEFINED_STUFF == 2)) {\n        x = 1;\n  "
        "  }\n}\n"
    ) };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    CHECK(diags.empty());

    // if (1) {}
    const AstFunction& func{ As<AstFunction>(res.prog->items[1]) };
    const AstIf& cond{ As<AstIf>(func.body->stmts[0]) };
    CHECK(As<AstInteger>(cond.cond).value == 1);
    // the constant is located at the operator
    CHECK(cond.cond->loc.line == 3);
    CHECK(cond.cond->loc.column == 8);
}

TEST_CASE("constexpr operator: the value should be a constant", "[gsc][ast][optimizer]") {
    for (const char* expr : { "constexpr(func())", "constexpr(a)", "constexpr([1, 2])", "constexpr(1 + a)" }) {
        INFO("expression: " << expr);
        AstParseResult res{};
        std::vector<AstDiagnostic> diags{};
        ParseExpression(res, expr);
        OptimizeGscAst(*res.prog, diags);
        REQUIRE(CountDiagnostics(diags, AST_DIAG_ERROR) == 1);
        CHECK(diags[0].message == "The value of constexpr() isn't a constant");
    }
}

TEST_CASE("constexpr operator: the results can be collected", "[gsc][ast][optimizer]") {
    AstParseResult res{
        ParseOk("function test() {\n    a = constexpr(1 + 1);\n    b = constexpr(\"x\" + \"y\");\n}\n")
    };
    std::vector<AstDiagnostic> diags{};
    std::vector<AstConstEvalResult> evaluations{};
    OptimizeGscAst(*res.prog, diags, nullptr, AST_OPTIMIZE_ALL, &evaluations);

    REQUIRE(evaluations.size() == 2);
    CHECK(evaluations[0].loc.line == 2);
    CHECK(evaluations[0].loc.column == 8);
    CHECK(As<AstInteger>(evaluations[0].value).value == 2);
    CHECK(evaluations[1].loc.line == 3);
    CHECK(As<AstString>(evaluations[1].value).value == "xy");
}
