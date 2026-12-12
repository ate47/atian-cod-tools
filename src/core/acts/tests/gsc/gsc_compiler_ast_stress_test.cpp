#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/preprocessor.hpp>
#ifdef _MSC_VER
#include <intrin.h>
#endif
#include <random>
#include <tests/gsc/gsc_ast_test_utils.hpp>
#include <tests/test_utils.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>
#include <tools/vscode/acts_vs.hpp>

using namespace gsc_ast_test;
using tool::vscode::DefinitionLink;
using tool::vscode::ErrorMsgHandler;
using tool::vscode::PathToUri;
using tool::vscode::TextDocument;
using tool::vscode::TypeHint;
using tool::vscode::UriToPath;

/*
 * Tests trying to find issues in the AST module: edge cases of the parser, consistency between the passes, comparison
 * of the optimizer with reference computations and robustness with broken sources.
 */

namespace {
    /*
     * Helpers
     */

    // describe an expression with an s-expression, the associativity and the precedence are easy to see
    std::string Shape(const AstExpr* expr) {
        if (!expr) {
            return "null";
        }
        switch (expr->GetType()) {
        case AST_INTEGER:
            return std::to_string(expr->As<AstInteger>()->value);
        case AST_FLOAT:
            return std::format("{}", expr->As<AstFloat>()->value);
        case AST_BOOL:
            return expr->As<AstBool>()->value ? "true" : "false";
        case AST_UNDEFINED:
            return "undefined";
        case AST_STRING:
            return "\"" + expr->As<AstString>()->value + "\"";
        case AST_IDENTIFIER:
            return expr->As<AstIdentifier>()->name;
        case AST_BINARY: {
            const AstBinary* bin{ expr->As<AstBinary>() };
            return std::format(
                "({} {} {})",
                magic_enum::enum_name(bin->op),
                Shape(bin->left.get()),
                Shape(bin->right.get())
            );
        }
        case AST_UNARY: {
            const AstUnary* un{ expr->As<AstUnary>() };
            return std::format("({} {})", un->op, Shape(un->operand.get()));
        }
        case AST_TERNARY: {
            const AstTernary* tern{ expr->As<AstTernary>() };
            return std::format(
                "(? {} {} {})",
                Shape(tern->cond.get()),
                Shape(tern->onTrue.get()),
                Shape(tern->onFalse.get())
            );
        }
        case AST_ASSIGN: {
            const AstAssign* set{ expr->As<AstAssign>() };
            return std::format("({} {} {})", set->op, Shape(set->target.get()), Shape(set->value.get()));
        }
        case AST_INC_DEC: {
            const AstIncDec* inc{ expr->As<AstIncDec>() };
            return std::format(
                "({}{} {})",
                inc->increment ? "++" : "--",
                inc->prefix ? "pre" : "post",
                Shape(inc->target.get())
            );
        }
        case AST_IS: {
            const AstIs* is{ expr->As<AstIs>() };
            return std::format("(is {} {}{})", Shape(is->value.get()), is->negate ? "not " : "", is->typeName);
        }
        case AST_MEMBER: {
            const AstMember* member{ expr->As<AstMember>() };
            if (member->fieldExpr) {
                return std::format("(.() {} {})", Shape(member->object.get()), Shape(member->fieldExpr.get()));
            }
            return std::format("({} {} {})", member->safe ? ".?" : ".", Shape(member->object.get()), member->field);
        }
        case AST_INDEX: {
            const AstIndex* index{ expr->As<AstIndex>() };
            return std::format("([] {} {})", Shape(index->object.get()), Shape(index->index.get()));
        }
        case AST_CALL: {
            const AstCall* call{ expr->As<AstCall>() };
            std::string res{ "(call" };
            if (call->self) {
                res += " self=" + Shape(call->self.get());
            }
            res += " " + call->name;
            for (const ExprPtr& arg : call->args) {
                res += " " + Shape(arg.get());
            }
            return res + ")";
        }
        case AST_CONST_EVAL:
            return std::format("(constexpr {})", Shape(expr->As<AstConstEval>()->value.get()));
        default:
            return expr->ToString();
        }
    }

    // parse "value = <expr>;" and get the shape of the expression, empty if there is a syntax error
    std::string ShapeOf(const std::string& expr) {
        AstParseResult res{ ParseGscAst("function test() {\n    value = " + expr + ";\n}\n") };
        if (res.syntaxErrors || res.HasErrors() || !res.prog || res.prog->items.size() != 1) {
            return "";
        }
        const AstFunction* func{ res.prog->items[0]->As<AstFunction>() };
        if (!func || !func->body || func->body->stmts.size() != 1) {
            return "";
        }
        const AstExprStmt* stmt{ func->body->stmts[0]->As<AstExprStmt>() };
        const AstAssign* set{ stmt && stmt->expr ? stmt->expr->As<AstAssign>() : nullptr };
        return set ? Shape(set->value.get()) : "";
    }

    // a program using all the kinds of nodes
    const char* RICH_PROGRAM{ "#include scripts/shared/util;\n"
                              "#using_animtree(\"generic\");\n"
                              "#precache(\"fx\", \"fx/test\");\n"
                              "#namespace test;\n"
                              "#file myfile;\n"
                              "#constexpr CONST = 1;\n"
                              "#static_assert(CONST == 1);\n"
                              "/#\n"
                              "function devfunc() {}\n"
                              "#/\n"
                              "class cls {\n"
                              "    var a = 1;\n"
                              "    function method(x = 2) { return x; }\n"
                              "}\n"
                              "function foo(p, q = 1) {\n"
                              "    /# devvar = 1; #/\n"
                              "    x = 1;\n"
                              "    f = 1.5;\n"
                              "    b = true;\n"
                              "    u = undefined;\n"
                              "    s = \"str\";\n"
                              "    i = &\"istr\";\n"
                              "    h = #\"hash\";\n"
                              "    t = $generic;\n"
                              "    r = %anim;\n"
                              "    v = (1, 2, 3);\n"
                              "    arr = [1, 2];\n"
                              "    st = { #k: 1 };\n"
                              "    o = new cls();\n"
                              "    fr = &foo;\n"
                              "    un = !b;\n"
                              "    inc = x++;\n"
                              "    bin = x + 1;\n"
                              "    tern = b ? 1 : 2;\n"
                              "    isdef = x is defined;\n"
                              "    call = foo(1);\n"
                              "    m = st.k;\n"
                              "    idx = arr[0];\n"
                              "    ce = constexpr(CONST + 1);\n"
                              "    if (b) { }\n"
                              "    while (b) { break; }\n"
                              "    do { } while (b);\n"
                              "    for (j = 0; j < 3; j++) { }\n"
                              "    foreach (k, vv in arr) { }\n"
                              "    switch (x) {\n"
                              "    case 1:\n"
                              "        break;\n"
                              "    default:\n"
                              "    }\n"
                              "    nop;\n"
                              "    devop(0x10);\n"
                              "    [a1, a2] = arr;\n"
                              "    return x;\n"
                              "}\n" };

    size_t CountDiags(const std::vector<AstDiagnostic>& diags, AstDiagnosticLevel level) {
        size_t count{};
        for (const AstDiagnostic& diag : diags) {
            if (diag.level == level) {
                count++;
            }
        }
        return count;
    }

    std::string JoinFirst(const std::vector<std::string>& lines, size_t max = 25) {
        std::string res{};
        for (size_t i = 0; i < lines.size() && i < max; i++) {
            res += "\n  " + lines[i];
        }
        if (lines.size() > max) {
            res += std::format("\n  ... and {} more", lines.size() - max);
        }
        return res;
    }

    // directory of the repository, empty if it isn't found
    std::filesystem::path FindRepositoryRoot() {
        std::filesystem::path dir{ std::filesystem::path{ __FILE__ }.parent_path() };
        for (int i = 0; i < 8 && dir.has_parent_path(); i++) {
            std::error_code error{};
            if (std::filesystem::is_directory(dir / "test" / "gsc-compiler", error)) {
                return dir;
            }
            dir = dir.parent_path();
        }
        return {};
    }

    // preprocess a source like the language server, the files inserted are searched in the directory
    std::string Preprocess(const std::string& source, const std::filesystem::path& dir) {
        core::preprocessor::PreProcessorOption opt{};
        opt.cwd = dir;
        std::string str{ source };
        opt.ApplyPreProcessor(str, [](core::logs::loglevel, size_t, const std::string&) {});
        return str;
    }

    // run all the passes on a source, nothing should crash
    void RunAllPasses(const std::string& source) {
        AstParseResult res{ ParseGscAst(source) };
        if (res.prog) {
            std::vector<AstDiagnostic> diags{};
            ComputeAstTypes(*res.prog, diags);
            OptimizeGscAst(*res.prog, diags);
            // twice, the optimized tree can be optimized again
            OptimizeGscAst(*res.prog, diags);
        }
    }

    // text of all the nodes (in order), used to compare 2 trees
    std::vector<std::string> DumpTree(AstNode& node) {
        CollectVisitor visitor{ Collect(node) };
        return visitor.nodes;
    }
} // namespace

/*
 * Parser
 */

TEST_CASE("stress: the precedence and the associativity of the operators", "[gsc][ast][stress]") {
    struct Case {
        const char* expr;
        const char* shape;
    };
    const Case cases[]{
        // arithmetic
        { "1 + 2 * 3", "(+ 1 (* 2 3))" },
        { "1 * 2 + 3", "(+ (* 1 2) 3)" },
        { "1 - 2 - 3", "(- (- 1 2) 3)" },
        { "8 / 4 / 2", "(/ (/ 8 4) 2)" },
        { "1 + 2 % 3", "(+ 1 (% 2 3))" },
        { "(1 + 2) * 3", "(* (+ 1 2) 3)" },
        // shifts
        { "1 + 2 << 3", "(<< (+ 1 2) 3)" },
        { "a << b << c", "(<< (<< a b) c)" },
        { "a << 1 + 2", "(<< a (+ 1 2))" },
        // comparisons
        { "a < b < c", "(< (< a b) c)" },
        { "a == b < c", "(== a (< b c))" },
        { "a < b == c < d", "(== (< a b) (< c d))" },
        { "a == b == c", "(== (== a b) c)" },
        // bitwise
        { "a | b ^ c & d", "(| a (^ b (& c d)))" },
        { "a & b == c", "(& a (== b c))" },
        { "a | b == c", "(| a (== b c))" },
        { "a & b << 1", "(& a (<< b 1))" },
        // logical
        { "a || b && c", "(|| a (&& b c))" },
        { "a && b || c", "(|| (&& a b) c)" },
        { "a && b == c", "(&& a (== b c))" },
        { "a || b | c", "(|| a (| b c))" },
        // unary
        { "!a == b", "(== (! a) b)" },
        { "!a && b", "(&& (! a) b)" },
        { "~a + 1", "(+ (~ a) 1)" },
        { "!(a && b)", "(! (&& a b))" },
        // the operand of ! can't be another unary operator in the grammar
        { "!(!a)", "(! (! a))" },
        // ternary
        { "a ? b : c ? d : e", "(? a b (? c d e))" },
        { "a + b ? c : d", "(? (+ a b) c d)" },
        { "a ? b : c + d", "(? a b (+ c d))" },
        { "a || b ? c : d", "(? (|| a b) c d)" },
        // assignment
        { "a = b = c", "(= a (= b c))" },
        { "a = b + c", "(= a (+ b c))" },
        { "a += b = c", "(+= a (= b c))" },
        { "a = b ? c : d", "(= a (? b c d))" },
        // postfix
        { "a.b.c", "(. (. a b) c)" },
        { "a[0].b", "(. ([] a 0) b)" },
        { "a.b[0]", "([] (. a b) 0)" },
        { "a[0][1]", "([] ([] a 0) 1)" },
        { "a?.b.c", "(. (.? a b) c)" },
        { "a.(b)", "(.() a b)" },
        { "a++ + b", "(+ (++post a) b)" },
        { "++a + b", "(+ (++pre a) b)" },
        // is
        { "a is defined && b", "(&& (is a defined) b)" },
        { "a == b is defined", "(== a (is b defined))" },
        // calls
        { "f(1, 2) + 3", "(+ (call f 1 2) 3)" },
        { "self f(1)", "(call self=self f 1)" },
        { "a.b f(1)", "(call self=(. a b) f 1)" },
        { "f(a + b, c ? d : e)", "(call f (+ a b) (? c d e))" },
        // constexpr
        { "constexpr(1 + 2) * 3", "(* (constexpr (+ 1 2)) 3)" },
        { "constexpr(a) + constexpr(b)", "(+ (constexpr a) (constexpr b))" },
    };

    std::vector<std::string> failures{};
    for (const Case& test : cases) {
        std::string shape{ ShapeOf(test.expr) };
        if (shape != test.shape) {
            failures.push_back(
                std::format(
                    "'{}' -> '{}' (expected '{}')",
                    test.expr,
                    shape.empty() ? "<syntax error>" : shape,
                    test.shape
                )
            );
        }
    }
    INFO(JoinFirst(failures));
    CHECK(failures.empty());
}

TEST_CASE("stress: the associativity of ??", "[gsc][ast][stress]") {
    // the operator is parsed, the associativity is the one of the grammar (no semantic difference for the values)
    std::string shape{ ShapeOf("a ?? b ?? c") };
    INFO("shape: " << shape);
    CHECK((shape == "(?? (?? a b) c)" || shape == "(?? a (?? b c))"));
    CHECK(ShapeOf("a ?? b + c") == "(?? a (+ b c))");
}

TEST_CASE("stress: the numbers", "[gsc][ast][stress]") {
    struct Case {
        const char* text;
        int64_t value;
    };
    const Case cases[]{
        { "0", 0 },
        { "1", 1 },
        { "007", 7 },
        { "0xff", 255 },
        { "0XFF", 255 },
        { "0xFfFf", 65535 },
        { "-0xff", -255 },
        { "0b0", 0 },
        { "0b1111", 15 },
        { "-0b11", -3 },
        { "9223372036854775807", INT64_MAX },
        { "-9223372036854775807", -INT64_MAX },
        { "0x7fffffffffffffff", INT64_MAX },
        { "2147483648", 2147483648LL },
        // the bit patterns can use the 64 bits
        { "0xFFFFFFFFFFFFFFFF", -1 },
        { "0x8000000000000000", INT64_MIN },
        { "0b1111111111111111111111111111111111111111111111111111111111111111", -1 },
        { "4294967296", 4294967296LL },
    };

    std::vector<std::string> failures{};
    for (const Case& test : cases) {
        AstParseResult res{ ParseGscAst(std::format("function test() {{\n    value = {};\n}}\n", test.text)) };
        const AstFunction* func{ res.prog && !res.prog->items.empty() ? res.prog->items[0]->As<AstFunction>()
                                                                      : nullptr };
        const AstExprStmt* stmt{ func && func->body && !func->body->stmts.empty()
                                     ? func->body->stmts[0]->As<AstExprStmt>()
                                     : nullptr };
        const AstAssign* set{ stmt && stmt->expr ? stmt->expr->As<AstAssign>() : nullptr };
        const AstInteger* num{ set && set->value ? set->value->As<AstInteger>() : nullptr };
        if (!num) {
            failures.push_back(std::format("'{}' isn't an integer", test.text));
        } else if (num->value != test.value) {
            failures.push_back(std::format("'{}' = {} (expected {})", test.text, num->value, test.value));
        }
    }
    INFO(JoinFirst(failures));
    CHECK(failures.empty());
}

TEST_CASE("stress: the smallest integer", "[gsc][ast][stress]") {
    // the digits of the number are bigger than the max value of the integers, but the negative value is valid
    AstParseResult res{ ParseGscAst("function test() {\n    value = -9223372036854775808;\n}\n") };
    REQUIRE(res.prog != nullptr);
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
    CHECK(As<AstInteger>(set.value).value == INT64_MIN);
}

TEST_CASE("stress: the numbers that are too large are errors", "[gsc][ast][stress]") {
    for (const char* number : { "9223372036854775808",
                                "-9223372036854775809",
                                "18446744073709551616",
                                "0x10000000000000000",
                                "0b10000000000000000000000000000000000000000000000000000000000000000",
                                "99999999999999999999999" }) {
        INFO("number: " << number);
        AstParseResult res{ ParseGscAst(std::format("function test() {{\n    value = {};\n}}\n", number)) };
        REQUIRE(res.prog != nullptr);
        CHECK(res.HasErrors());
    }
}

TEST_CASE("stress: the numbers bigger than the integers", "[gsc][ast][stress]") {
    // the value can't be stored, it shouldn't be silently replaced by another value
    AstParseResult res{ ParseGscAst("function test() {\n    value = 99999999999999999999999;\n}\n") };
    REQUIRE(res.prog != nullptr);
    CHECK((res.HasErrors() || CountDiags(res.diagnostics, AST_DIAG_WARNING) > 0));
}

TEST_CASE("stress: the strings", "[gsc][ast][stress]") {
    struct Case {
        std::string source;
        std::string value;
    };
    const Case cases[]{
        { "\"\"", "" },
        { "\"a\\nb\"", "a\nb" },
        { "\"tab\\there\"", "tab\there" },
        { "\"carriage\\rreturn\"", "carriage\rreturn" },
        { "\"back\\\\slash\"", "back\\slash" },
        { "\"quote\\\"inside\"", "quote\"inside" },
        { "\"#not a directive\"", "#not a directive" },
        { "\"// not a comment\"", "// not a comment" },
        { "\"/* not a comment */\"", "/* not a comment */" },
        { "\"é\"", "é" },
    };
    std::vector<std::string> failures{};
    for (const Case& test : cases) {
        AstParseResult res{ ParseGscAst("function test() {\n    value = " + test.source + ";\n}\n") };
        const AstFunction* func{ res.prog && !res.prog->items.empty() ? res.prog->items[0]->As<AstFunction>()
                                                                      : nullptr };
        const AstExprStmt* stmt{ func && func->body && !func->body->stmts.empty()
                                     ? func->body->stmts[0]->As<AstExprStmt>()
                                     : nullptr };
        const AstAssign* set{ stmt && stmt->expr ? stmt->expr->As<AstAssign>() : nullptr };
        const AstString* str{ set && set->value ? set->value->As<AstString>() : nullptr };
        if (!str) {
            failures.push_back(std::format("{} isn't a string", test.source));
        } else if (str->value != test.value) {
            failures.push_back(std::format("{} = '{}' (expected '{}')", test.source, str->value, test.value));
        }
    }
    INFO(JoinFirst(failures));
    CHECK(failures.empty());
}

/*
 * Consistency of the tree
 */

TEST_CASE("stress: all the kinds of nodes are built", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(RICH_PROGRAM) };
    CollectVisitor visitor{ Collect(*res.prog) };

    std::vector<std::string> missing{};
    for (AstType type : magic_enum::enum_values<AstType>()) {
        if (type == AST_ERROR_EXPR || type == AST_ERROR_STMT) {
            continue;
        }
        if (visitor.Count(type) == 0) {
            missing.push_back(std::string{ magic_enum::enum_name(type) });
        }
    }
    INFO("missing node types:" << JoinFirst(missing));
    CHECK(missing.empty());
}

TEST_CASE("stress: all the nodes can be described", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(RICH_PROGRAM) };
    CollectVisitor visitor{ Collect(*res.prog) };

    std::vector<std::string> failures{};
    for (const std::string& node : visitor.nodes) {
        if (node.empty() || node.find('\n') != std::string::npos || !node.starts_with("Ast")) {
            failures.push_back("bad description: '" + node + "'");
        }
    }
    INFO(JoinFirst(failures));
    CHECK(failures.empty());
}

namespace {
    // check that the locations are valid and that the children are inside their parent
    class LocationChecker : public AbstractAstNodeVisitor {
        std::vector<AstNode*> m_parents{};
        // the nodes of a syntax error can be outside of the range of their parent (the tokens skipped by the error
        // recovery of the parser), the nesting is only checked for the valid code
        bool m_checkNesting;

      public:
        std::vector<std::string> failures{};

        explicit LocationChecker(bool checkNesting = true) : m_checkNesting(checkNesting) {}

        using AbstractAstNodeVisitor::Visit;

        void Visit(AstNode& node) override {
            const Location& loc{ node.loc };
            if (!node.Is<AstProg>()) {
                if (!loc.line) {
                    failures.push_back(node.ToString() + ": no location");
                } else if (std::tie(loc.endLine, loc.endColumn) < std::tie(loc.line, loc.column)) {
                    failures.push_back(node.ToString() + ": the end is before the start");
                } else if (m_checkNesting && !m_parents.empty() && m_parents.back()->loc.line) {
                    const Location& parent{ m_parents.back()->loc };
                    bool inside{ std::tie(parent.line, parent.column) <= std::tie(loc.line, loc.column) &&
                                 std::tie(loc.endLine, loc.endColumn) <= std::tie(parent.endLine, parent.endColumn) };
                    if (!inside) {
                        failures.push_back(
                            std::format(
                                "{} [{}:{}-{}:{}] isn't inside {} [{}:{}-{}:{}]",
                                node.ToString(),
                                loc.line,
                                loc.column,
                                loc.endLine,
                                loc.endColumn,
                                m_parents.back()->ToString(),
                                parent.line,
                                parent.column,
                                parent.endLine,
                                parent.endColumn
                            )
                        );
                    }
                }
            }
            m_parents.push_back(&node);
            node.VisitChildren(*this);
            m_parents.pop_back();
        }
    };
} // namespace

TEST_CASE("stress: the locations of the nodes are valid and nested", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(RICH_PROGRAM) };
    LocationChecker checker{};
    res.prog->VisitChildren(checker);
    INFO(JoinFirst(checker.failures));
    CHECK(checker.failures.empty());
}

TEST_CASE("stress: the locations of the nodes with operators and calls", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(
        "function f(a, b) {\n"
        "    x = a + b * 2 - (a ? b : 1);\n"
        "    y = self thread g(1, 2);\n"
        "    z = a.b[0].c?.d;\n"
        "    w = [[a]](1);\n"
        "    v = [[a]]->m(2);\n"
        "    u = ns::g(3);\n"
        "    t = !a && ~b || -1 < 2;\n"
        "    s = a is not undefined;\n"
        "    r = { #k: a, j: b };\n"
        "    q = [1, a, 3,];\n"
        "    p = (a, b, 3.5);\n"
        "    o = new cls(a);\n"
        "    n = function(c) { return c; };\n"
        "}\n"
    ) };
    LocationChecker checker{};
    res.prog->VisitChildren(checker);
    INFO(JoinFirst(checker.failures));
    CHECK(checker.failures.empty());
}

TEST_CASE("stress: the types of the nodes are set after the parsing", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(RICH_PROGRAM) };
    CollectVisitor visitor{ Collect(*res.prog) };

    // the types of the nodes of a typed program: the dataType is the one of the types
    class TypeChecker : public AbstractAstNodeVisitor {
      public:
        std::vector<std::string> failures{};

        using AbstractAstNodeVisitor::Visit;

        void Visit(AstNode& node) override {
            if (node.dataType != node.types.Single()) {
                failures.push_back(node.ToString() + ": dataType isn't the single type of the types");
            }
            node.VisitChildren(*this);
        }
    };
    TypeChecker checker{};
    res.prog->VisitChildren(checker);
    INFO(JoinFirst(checker.failures));
    CHECK(checker.failures.empty());
}

/*
 * Passes
 */

TEST_CASE("stress: the types of the operators and the optimizer are consistent", "[gsc][ast][stress]") {
    const char* literals[]{ "0", "1", "-3", "1.5", "0.0", "\"a\"", "\"A\"", "undefined", "(1, 2, 3)", "true" };
    const char* ops[]{ "+",   "-",   "*", "/",  "%", "|",  "^",   "&",   "<<", ">>", "==", "!=",
                       "===", "!==", "<", "<=", ">", ">=", "<==", ">==", "&&", "||", "??" };

    std::vector<std::string> failures{};
    for (const char* left : literals) {
        for (const char* right : literals) {
            for (const char* op : ops) {
                std::string expr{ std::format("({}) {} ({})", left, op, right) };
                AstParseResult res{ ParseGscAst("function test() {\n    value = " + expr + ";\n}\n") };
                if (res.syntaxErrors || !res.prog) {
                    failures.push_back(expr + ": syntax error");
                    continue;
                }
                const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
                const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
                AstDataType type{ set.value->dataType };
                size_t warnings{ CountDiags(res.diagnostics, AST_DIAG_WARNING) };

                std::vector<AstDiagnostic> diags{};
                OptimizeGscAst(*res.prog, diags);
                const AstExpr* folded{ set.value.get() };

                AstDataType foldedType{ ADT_ANY };
                if (folded->Is<AstInteger>()) {
                    foldedType = ADT_INTEGER;
                } else if (folded->Is<AstFloat>()) {
                    foldedType = ADT_FLOAT;
                } else if (folded->Is<AstString>()) {
                    foldedType = ADT_STRING;
                } else if (folded->Is<AstUndefined>()) {
                    foldedType = ADT_UNDEFINED;
                } else if (folded->Is<AstVector>()) {
                    foldedType = ADT_VECTOR3;
                } else {
                    continue; // not folded
                }

                if (type != ADT_ANY && type != foldedType) {
                    failures.push_back(
                        std::format(
                            "{}: the type is {} but the folded value is {}",
                            expr,
                            TypeName(type),
                            TypeName(foldedType)
                        )
                    );
                }
                if (warnings) {
                    failures.push_back(std::format("{}: folded, but the types reported {} warning(s)", expr, warnings));
                }
            }
        }
    }
    INFO(JoinFirst(failures, 40));
    CHECK(failures.empty());
}

namespace {
    const int64_t INT_VALUES[]{ 0,
                                1,
                                -1,
                                2,
                                3,
                                7,
                                31,
                                32,
                                63,
                                64,
                                255,
                                2147483647,
                                2147483648LL,
                                4294967296LL,
                                4611686018427387904LL,
                                INT64_MAX,
                                -INT64_MAX };

    // optimize a function with an assignment for each pair of values, the values assigned are returned
    std::vector<const AstExpr*> OptimizePairs(AstParseResult& res, const std::string& op) {
        std::string source{ "function test() {\n" };
        for (int64_t a : INT_VALUES) {
            for (int64_t b : INT_VALUES) {
                source += std::format("    x = ({}) {} ({});\n", a, op, b);
            }
        }
        source += "}\n";
        res = ParseGscAst(source);
        REQUIRE(res.prog != nullptr);
        REQUIRE_FALSE(res.HasErrors());
        std::vector<AstDiagnostic> diags{};
        OptimizeGscAst(*res.prog, diags);

        const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
        std::vector<const AstExpr*> values{};
        for (const StmtPtr& stmt : func.body->stmts) {
            values.push_back(As<AstAssign>(As<AstExprStmt>(stmt).expr).value.get());
        }
        return values;
    }
} // namespace

TEST_CASE("stress: the integer operations are the same as the reference", "[gsc][ast][stress]") {
    struct Op {
        const char* text;
        // compute the reference, return false if the value can't be represented
        bool (*compute)(int64_t, int64_t, int64_t&);
        // the optimizer should fold the operation when the reference is valid
        bool mustFold;
    };
    const Op ops[]{
        { "+",
          [](int64_t a, int64_t b, int64_t& r) {
              uint64_t u{ (uint64_t)a + (uint64_t)b };
              r = (int64_t)u;
              return ((a ^ r) & (b ^ r)) >= 0;
          },
          true },
        { "-",
          [](int64_t a, int64_t b, int64_t& r) {
              uint64_t u{ (uint64_t)a - (uint64_t)b };
              r = (int64_t)u;
              return ((a ^ b) & (a ^ r)) >= 0;
          },
          true },
        { "*",
          [](int64_t a, int64_t b, int64_t& r) {
              int64_t high;
#ifdef _MSC_VER
              r = _mul128(a, b, &high);
#else
              __int128 product{ (__int128)a * b };
              r = (int64_t)product;
              high = (int64_t)(product >> 64);
#endif
              return high == (r >> 63);
          },
          true },
        { "%",
          [](int64_t a, int64_t b, int64_t& r) {
              if (b == 0) {
                  return false;
              }
              r = a % b;
              return true;
          },
          false },
        { "|",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a | b;
              return true;
          },
          true },
        { "^",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a ^ b;
              return true;
          },
          true },
        { "&",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a & b;
              return true;
          },
          true },
        { "<<",
          [](int64_t a, int64_t b, int64_t& r) {
              if (a < 0 || b < 0 || b >= 64) {
                  return false;
              }
              uint64_t u{ (uint64_t)a << b };
              r = (int64_t)u;
              return (u >> b) == (uint64_t)a && r >= 0;
          },
          false },
        { ">>",
          [](int64_t a, int64_t b, int64_t& r) {
              if (a < 0 || b < 0 || b >= 64) {
                  return false;
              }
              r = a >> b;
              return true;
          },
          false },
        { "==",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a == b;
              return true;
          },
          true },
        { "!=",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a != b;
              return true;
          },
          true },
        { "<",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a < b;
              return true;
          },
          true },
        { "<=",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a <= b;
              return true;
          },
          true },
        { ">",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a > b;
              return true;
          },
          true },
        { ">=",
          [](int64_t a, int64_t b, int64_t& r) {
              r = a >= b;
              return true;
          },
          true },
    };

    for (const Op& op : ops) {
        INFO("operator " << op.text);
        AstParseResult res{};
        std::vector<const AstExpr*> values{ OptimizePairs(res, op.text) };

        std::vector<std::string> failures{};
        size_t index{};
        for (int64_t a : INT_VALUES) {
            for (int64_t b : INT_VALUES) {
                const AstInteger* num{ values[index++]->As<AstInteger>() };
                int64_t expected{};
                bool valid{ op.compute(a, b, expected) };

                if (num && !valid) {
                    failures.push_back(
                        std::format("{} {} {} = {} (not representable, shouldn't be folded)", a, op.text, b, num->value)
                    );
                } else if (num && num->value != expected) {
                    failures.push_back(std::format("{} {} {} = {} (expected {})", a, op.text, b, num->value, expected));
                } else if (!num && valid && op.mustFold) {
                    failures.push_back(std::format("{} {} {} isn't folded (expected {})", a, op.text, b, expected));
                }
            }
        }
        INFO(JoinFirst(failures));
        CHECK(failures.empty());
    }
}

TEST_CASE("stress: the float operations are the same as the reference", "[gsc][ast][stress]") {
    const float values[]{ 0.0f, 1.5f, -2.25f, 3.0f, 100.0f };
    const char* ops[]{ "+", "-", "*", "/", "<", "<=", ">", ">=", "==", "!=" };

    std::vector<std::string> failures{};
    for (const char* op : ops) {
        std::string source{ "function test() {\n" };
        for (float a : values) {
            for (float b : values) {
                source += std::format("    x = ({:.2f}) {} ({:.2f});\n", a, op, b);
            }
        }
        source += "}\n";
        AstParseResult res{ ParseGscAst(source) };
        REQUIRE(res.prog != nullptr);
        std::vector<AstDiagnostic> diags{};
        OptimizeGscAst(*res.prog, diags);
        const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };

        size_t index{};
        for (float a : values) {
            for (float b : values) {
                const AstExpr* value{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[index++]).expr).value.get() };
                std::string opText{ op };
                bool compare{ opText != "+" && opText != "-" && opText != "*" && opText != "/" };
                if (opText == "/" && b == 0) {
                    if (!value->Is<AstBinary>()) {
                        failures.push_back(std::format("{} / {} was folded", a, b));
                    }
                    continue;
                }
                if (compare) {
                    bool expected{ opText == "<"    ? a < b
                                   : opText == "<=" ? a <= b
                                   : opText == ">"  ? a > b
                                   : opText == ">=" ? a >= b
                                   : opText == "==" ? a == b
                                                    : a != b };
                    const AstInteger* num{ value->As<AstInteger>() };
                    if (!num || num->value != (expected ? 1 : 0)) {
                        failures.push_back(std::format("{} {} {} isn't {}", a, op, b, expected));
                    }
                    continue;
                }
                float expected{ opText == "+" ? a + b : opText == "-" ? a - b : opText == "*" ? a * b : a / b };
                const AstFloat* num{ value->As<AstFloat>() };
                if (!num || num->value != expected) {
                    failures.push_back(std::format("{} {} {} isn't {}", a, op, b, expected));
                }
            }
        }
    }
    INFO(JoinFirst(failures));
    CHECK(failures.empty());
}

TEST_CASE("stress: the optimizer is idempotent", "[gsc][ast][stress]") {
    const char* sources[]{
        RICH_PROGRAM,
        "#constexpr A = 2;\n#constexpr B = A * 3 + 1;\n#static_assert(B == 7);\nfunction f(p) {\n    x = B + A * 2;\n  "
        "  y = \"a\" + B + \"b\";\n"
        "    if (constexpr(B == 7)) { z = (1 + 2, 3 * 4, B); }\n    w = p ?? (1 + 1);\n    v = undefined ?? (2 * "
        "3);\n}\n",
        "function f(p) {\n    a = 1 + 2 + 3 + p + 4 + 5;\n    b = p ? 1 + 1 : 2 + 2;\n    c = [1 + 1, 2 + 2];\n"
        "    d = { #k: 1 + 1 };\n    e = f(1 + 1, 2 * 2);\n    g = !0 + ~1;\n}\n",
    };
    for (const char* source : sources) {
        AstParseResult res{ ParseOk(source) };
        std::vector<AstDiagnostic> diags{};
        OptimizeGscAst(*res.prog, diags);
        std::vector<std::string> first{ DumpTree(*res.prog) };

        std::vector<AstDiagnostic> secondDiags{};
        size_t second{ OptimizeGscAst(*res.prog, secondDiags) };
        std::vector<std::string> after{ DumpTree(*res.prog) };

        CHECK(second == 0);
        CHECK(first == after);
        // the same diagnostics are reported again
        CHECK(secondDiags.size() == diags.size());
    }
}

TEST_CASE("stress: the optimizer keeps the expressions with side effects", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(
        "function f(p) {\n    a = 0 && f(1);\n    b = 1 || f(2);\n    c = 1 ?? f(3);\n    d = p ? f(4) : f(5);\n"
        "    e = f(1 + 1);\n    g = 1 ? f(6) : f(7);\n}\n"
    ) };
    std::vector<AstDiagnostic> diags{};
    OptimizeGscAst(*res.prog, diags);
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };

    std::vector<std::string> values{};
    for (const StmtPtr& stmt : func.body->stmts) {
        values.push_back(Shape(As<AstAssign>(As<AstExprStmt>(stmt).expr).value.get()));
    }
    REQUIRE(values.size() == 6);
    // the logical operators and the ternary with a call aren't removed (a ?? b removes b: it isn't evaluated)
    CHECK(values[0] == "(&& 0 (call f 1))");
    CHECK(values[1] == "(|| 1 (call f 2))");
    CHECK(values[2] == "1");
    CHECK(values[3] == "(? p (call f 4) (call f 5))");
    CHECK(values[4] == "(call f 2)");
    // the condition is a constant, only the used branch is kept
    CHECK(values[5] == "(call f 6)");
}

TEST_CASE("stress: the types are the same if they are computed twice", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(RICH_PROGRAM) };
    std::vector<std::string> first{};
    {
        class Collector : public AbstractAstNodeVisitor {
          public:
            std::vector<std::string>& out;
            Collector(std::vector<std::string>& out) : out(out) {}
            using AbstractAstNodeVisitor::Visit;
            void Visit(AstNode& node) override {
                out.push_back(node.types.ToString());
                node.VisitChildren(*this);
            }
        };
        Collector collector{ first };
        res.prog->VisitChildren(collector);
    }

    std::vector<AstDiagnostic> diags{};
    ComputeAstTypes(*res.prog, diags);
    std::vector<std::string> second{};
    {
        class Collector : public AbstractAstNodeVisitor {
          public:
            std::vector<std::string>& out;
            Collector(std::vector<std::string>& out) : out(out) {}
            using AbstractAstNodeVisitor::Visit;
            void Visit(AstNode& node) override {
                out.push_back(node.types.ToString());
                node.VisitChildren(*this);
            }
        };
        Collector collector{ second };
        res.prog->VisitChildren(collector);
    }
    CHECK(first == second);
}

TEST_CASE("stress: the names can be resolved again with another context", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk("function test() {\n    a = level;\n    b = LeVeL.x;\n    c = unknown;\n}\n") };
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    const AstAssign& first{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
    CHECK(As<AstIdentifier>(first.value).symbol->kind == SYM_UNRESOLVED);

    AstResolveContext context{};
    context.AddGlobal("level");
    context.complete = true;
    std::vector<AstDiagnostic> diags{};
    ResolveAstNames(*res.prog, &context, diags);
    ComputeAstTypes(*res.prog, diags);

    // the pointers of the first resolution aren't used: the symbols are the new ones
    const AstFunction& again{ As<AstFunction>(res.prog->items[0]) };
    const AstAssign& setA{ As<AstAssign>(As<AstExprStmt>(again.body->stmts[0]).expr) };
    CHECK(As<AstIdentifier>(setA.value).symbol->kind == SYM_GLOBAL);
    const AstAssign& setB{ As<AstAssign>(As<AstExprStmt>(again.body->stmts[1]).expr) };
    CHECK(As<AstIdentifier>(As<AstMember>(setB.value).object).symbol->kind == SYM_GLOBAL);

    // only the unknown name is reported
    REQUIRE(CountDiags(diags, AST_DIAG_WARNING) == 1);
    CHECK(diags[0].message == "Unknown variable: unknown");
}

TEST_CASE("stress: the scopes of the functions and of the lambdas", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(
        "function f(x) {\n"
        "    y = 1;\n"
        "    g = (x, y) { z = x + y; return z; };\n"
        "    w = x + y;\n"
        "}\n"
        "function h() {\n"
        "    y = 2;\n"
        "}\n"
    ) };
    const AstFunction& f{ As<AstFunction>(res.prog->items[0]) };
    const AstFunction& h{ As<AstFunction>(res.prog->items[1]) };

    // the scopes aren't shared: y is a local of f and a local of h
    REQUIRE(f.scope != nullptr);
    REQUIRE(h.scope != nullptr);
    const AstSymbol* fy{ f.scope->Find("y") };
    const AstSymbol* hy{ h.scope->Find("y") };
    REQUIRE(fy != nullptr);
    REQUIRE(hy != nullptr);
    CHECK(fy != hy);
    CHECK(fy->kind == SYM_LOCAL);

    // the lambda has its own x and y (no capture), the params
    const AstAssign& lambdaSet{ As<AstAssign>(As<AstExprStmt>(f.body->stmts[1]).expr) };
    const AstFunction& lambda{ As<AstFunction>(lambdaSet.value) };
    REQUIRE(lambda.scope != nullptr);
    CHECK(lambda.scope->Find("x") != f.scope->Find("x"));
    CHECK(lambda.scope->Find("x")->kind == SYM_PARAM);
    CHECK(lambda.scope->Find("y")->kind == SYM_PARAM);
    // the local of the lambda isn't in the function
    CHECK(lambda.scope->Find("z") != nullptr);
    CHECK(f.scope->Find("z") == nullptr);
}

TEST_CASE("stress: the symbols of the params", "[gsc][ast][stress]") {
    // two params with the same name, a param assigned, a param with a default value using another param
    AstParseResult res{ ParseGscAst("function f(a, a, b = a) {\n    a = 1;\n    c = b;\n}\n") };
    REQUIRE(res.prog != nullptr);
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    REQUIRE(func.scope != nullptr);
    CHECK(func.scope->Find("a")->kind == SYM_PARAM);
    CHECK(func.scope->Find("b")->kind == SYM_PARAM);
    CHECK(func.scope->Find("c")->kind == SYM_LOCAL);
}

TEST_CASE("stress: a local with the name of a constexpr is the constexpr", "[gsc][ast][stress]") {
    // the compiler refuses the assignment, the passes shouldn't crash
    AstParseResult res{ ParseGscAst("#constexpr A = 1;\nfunction f() {\n    a = 2;\n    a++;\n    b = [a, A];\n}\n") };
    REQUIRE(res.prog != nullptr);
    const AstFunction& func{ As<AstFunction>(res.prog->items[1]) };
    const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
    CHECK(As<AstIdentifier>(set.target).symbol->kind == SYM_CONSTEXPR);

    std::vector<AstDiagnostic> diags{};
    CHECK_NOTHROW(OptimizeGscAst(*res.prog, diags));
}

/*
 * Flow of the types
 */

namespace {
    // parse a function and get the types of the value assigned by the statement of the last level of the body
    struct FlowResult {
        AstParseResult res{};
        const AstBlock* body{};

        AstTypeSet TypesAt(size_t index) const {
            const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(body->stmts[index]).expr) };
            return set.value->types;
        }
    };

    std::unique_ptr<FlowResult> Flow(const std::string& stmts, const std::string& params = "p, q") {
        std::unique_ptr<FlowResult> flow{ std::make_unique<FlowResult>() };
        flow->res = ParseGscAst("function test(" + params + ") {\n" + stmts + "\n}\n");
        INFO("syntax errors: " << flow->res.syntaxErrors);
        REQUIRE(flow->res.syntaxErrors == 0);
        REQUIRE(flow->res.prog != nullptr);
        const AstFunction& func{ As<AstFunction>(flow->res.prog->items[0]) };
        flow->body = func.body.get();
        return flow;
    }

    AstTypeSet T(std::initializer_list<AstDataType> list) {
        AstTypeSet set{ AstTypeSet::Empty() };
        for (AstDataType type : list) {
            set = set.Union(AstTypeSet::Of(type));
        }
        return set;
    }
} // namespace

TEST_CASE("stress flow: nested loops and breaks", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow(
        "x = undefined;\n"
        "while (p) {\n"
        "    while (q) {\n"
        "        x = 1;\n"
        "        break;\n"
        "    }\n"
        "    break;\n"
        "}\n"
        "y = x;"
    ) };
    CHECK(flow->TypesAt(2) == T({ ADT_UNDEFINED, ADT_INTEGER }));
}

TEST_CASE("stress flow: switch fallthrough", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow(
        "x = undefined;\n"
        "switch (p) {\n"
        "case 1:\n"
        "    x = 1;\n"
        "case 2:\n"
        "    y = x;\n"
        "    break;\n"
        "default:\n"
        "    z = x;\n"
        "}"
    ) };
    const AstSwitch& sw{ As<AstSwitch>(flow->body->stmts[1]) };
    // case 2: jumped to (undefined) or the fallthrough of the case 1 (integer)
    const AstAssign& inCase2{ As<AstAssign>(As<AstExprStmt>(sw.cases[1].stmts[0]).expr) };
    CHECK(inCase2.value->types == T({ ADT_UNDEFINED, ADT_INTEGER }));
    // default: only the jump
    const AstAssign& inDefault{ As<AstAssign>(As<AstExprStmt>(sw.cases[2].stmts[0]).expr) };
    CHECK(inDefault.value->types == T({ ADT_UNDEFINED }));
}

TEST_CASE("stress flow: continue in a for loop reaches the step", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow(
        "x = undefined;\n"
        "for (i = 0; i < 3; i++) {\n"
        "    if (p) {\n"
        "        continue;\n"
        "    }\n"
        "    x = 1;\n"
        "}\n"
        "y = x;"
    ) };
    CHECK(flow->TypesAt(2) == T({ ADT_UNDEFINED, ADT_INTEGER }));
}

TEST_CASE("stress flow: do while executes the body at least once", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow(
        "x = undefined;\n"
        "do {\n"
        "    x = 1;\n"
        "} while (p);\n"
        "y = x;"
    ) };
    CHECK(flow->TypesAt(2) == T({ ADT_INTEGER }));
}

TEST_CASE("stress flow: the code after an infinite loop is dead", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk("function test() {\n    while (1) {\n    }\n    r = undefined + 1;\n}\n") };
    // the code can't be reached, no diagnostic
    CHECK(CountDiags(res.diagnostics, AST_DIAG_WARNING) == 0);
    CHECK(CountDiags(res.diagnostics, AST_DIAG_HINT) == 0);
}

TEST_CASE("stress flow: the code after returns in all the branches is dead", "[gsc][ast][stress]") {
    AstParseResult res{ ParseOk(
        "function test(p) {\n    if (p) {\n        return 1;\n    } else {\n        return 2;\n    }\n    r = "
        "undefined + 1;\n}\n"
    ) };
    CHECK(CountDiags(res.diagnostics, AST_DIAG_WARNING) == 0);
}

TEST_CASE("stress flow: dev blocks are optional", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow("x = undefined;\n/# x = 1; #/\ny = x;") };
    CHECK(flow->TypesAt(2) == T({ ADT_UNDEFINED, ADT_INTEGER }));
}

TEST_CASE("stress flow: assignments in the conditions", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow("if ((a = 5) == 5) {\n    b = a;\n}\nc = a;") };
    const AstIf& cond{ As<AstIf>(flow->body->stmts[0]) };
    const AstAssign& inIf{ As<AstAssign>(As<AstExprStmt>(As<AstBlock>(cond.onTrue).stmts[0]).expr) };
    CHECK(inIf.value->types == T({ ADT_INTEGER }));
    // after the condition
    CHECK(flow->TypesAt(1) == T({ ADT_INTEGER }));
}

TEST_CASE("stress flow: operators on the variables", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow(
        "x = 1;\nx += 2.5;\ny = x;\ni = 0;\ni++;\nj = i;\ns = \"a\";\ns += 1;\nt = s;\nu = 1;\nu = u << 2;\nv = u;"
    ) };
    CHECK(flow->TypesAt(2) == T({ ADT_FLOAT }));
    CHECK(flow->TypesAt(5) == T({ ADT_INTEGER }));
    CHECK(flow->TypesAt(8) == T({ ADT_STRING }));
    CHECK(flow->TypesAt(11) == T({ ADT_INTEGER }));
}

TEST_CASE("stress flow: narrowing with || and &&", "[gsc][ast][stress]") {
    // v can't be undefined after the early return of the || condition
    std::unique_ptr<FlowResult> flow{ Flow(
        "v = undefined;\n"
        "if (p) {\n"
        "    v = 1;\n"
        "}\n"
        "if (!isdefined(v) || q) {\n"
        "    return;\n"
        "}\n"
        "w = v;"
    ) };
    CHECK(flow->TypesAt(3) == T({ ADT_INTEGER }));

    // inside the && the left condition is true
    std::unique_ptr<FlowResult> both{
        Flow("v = undefined;\nif (p) {\n    v = 1;\n}\nif (isdefined(v) && q) {\n    w = v;\n}")
    };
    const AstIf& cond{ As<AstIf>(both->body->stmts[2]) };
    const AstAssign& inIf{ As<AstAssign>(As<AstExprStmt>(As<AstBlock>(cond.onTrue).stmts[0]).expr) };
    CHECK(inIf.value->types == T({ ADT_INTEGER }));
}

TEST_CASE("stress flow: the variable of a loop after the loop", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow("foreach (v in p) {\n}\nr = v;\nfor (i = 0; i < 3; i++) {\n}\ns = i;") };
    // the value isn't defined if the loop is skipped
    CHECK(flow->TypesAt(1).Has(ADT_UNDEFINED));
    CHECK(flow->TypesAt(1).unknown);
    // the counter is always defined
    CHECK(flow->TypesAt(3) == T({ ADT_INTEGER }));
}

TEST_CASE("stress flow: the lambdas don't change the variables", "[gsc][ast][stress]") {
    std::unique_ptr<FlowResult> flow{ Flow("x = 1;\nf = (a) { x = \"s\"; };\ny = x;") };
    CHECK(flow->TypesAt(2) == T({ ADT_INTEGER }));
}

TEST_CASE("stress flow: many variables and branches", "[gsc][ast][stress]") {
    // the analysis of the loops is repeated for the nested loops, it should stay fast
    std::string stmts{ "a = 0;\nb = 0;\nc = 0;\nd = 0;\n" };
    for (int i = 0; i < 6; i++) {
        stmts += "while (p) {\n    a = b;\n    b = c;\n    c = d;\n    d = \"s\";\n";
    }
    for (int i = 0; i < 6; i++) {
        stmts += "}\n";
    }
    stmts += "r = a;";
    std::unique_ptr<FlowResult> flow{ Flow(stmts) };
    CHECK(flow->TypesAt(flow->body->stmts.size() - 1) == T({ ADT_INTEGER, ADT_STRING }));
}

/*
 * Type sets
 */

TEST_CASE("stress: the algebra of the type sets", "[gsc][ast][stress]") {
    std::vector<AstTypeSet> sets{};
    for (AstDataType type : magic_enum::enum_values<AstDataType>()) {
        sets.push_back(AstTypeSet::Of(type));
    }
    sets.push_back(AstTypeSet::Empty());
    sets.push_back(T({ ADT_INTEGER, ADT_FLOAT }));
    sets.push_back(T({ ADT_UNDEFINED, ADT_STRING }).Union(AstTypeSet::Any()));

    for (const AstTypeSet& a : sets) {
        CHECK(a.Union(a) == a);
        CHECK(a.Union(AstTypeSet::Empty()) == a);
        for (const AstTypeSet& b : sets) {
            CHECK(a.Union(b) == b.Union(a));
            // the union has all the types
            a.ForEach([&](AstDataType type) { CHECK(a.Union(b).Has(type)); });
            b.ForEach([&](AstDataType type) { CHECK(a.Union(b).Has(type)); });
            for (const AstTypeSet& c : sets) {
                CHECK(a.Union(b).Union(c) == a.Union(b.Union(c)));
            }
        }
    }

    for (AstDataType type : magic_enum::enum_values<AstDataType>()) {
        AstTypeSet set{ AstTypeSet::Of(type) };
        CHECK(set.Has(type));
        CHECK(set.IsSingle());
        CHECK(set.Single() == type);
        CHECK(set.Without(type).IsEmpty());
        CHECK_FALSE(set.ToString().empty());
        CHECK(set.ToString() == TypeName(type));
    }
}

TEST_CASE("stress: the description of the type sets", "[gsc][ast][stress]") {
    CHECK(AstTypeSet::Empty().ToString() == "never");
    CHECK(AstTypeSet::Any().ToString() == "any");
    CHECK(T({ ADT_STRING, ADT_INTEGER }).ToString() == "string | integer");
    CHECK(T({ ADT_INTEGER }).Union(AstTypeSet::Any()).ToString() == "integer | any");
    CHECK(T({ ADT_UNDEFINED }).Union(AstTypeSet::Any()).Single() == ADT_ANY);
}

TEST_CASE("stress: the order of the locations", "[gsc][ast][stress]") {
    Location a{ 1, 1, 1, 2 };
    Location b{ 1, 1, 1, 3 };
    Location c{ 1, 2, 1, 3 };
    Location d{ 2, 0, 2, 1 };
    CHECK(a < b);
    CHECK(b < c);
    CHECK(c < d);
    CHECK_FALSE(b < a);
    CHECK(a == a);
    CHECK_FALSE(a == b);
    // strict weak order
    CHECK_FALSE(a < a);
}

/*
 * Language server
 */

namespace {
    std::vector<std::string> SetTextMessages(TextDocument& doc, const std::string& text) {
        std::vector<std::string> messages{};
        ErrorMsgHandler handler = [&messages](
                                      core::logs::loglevel lvl,
                                      size_t startLine,
                                      size_t startChar,
                                      size_t endLine,
                                      size_t endChar,
                                      const std::string& message
                                  ) -> void {
            messages.push_back(std::format("{}:{}-{}:{} {}", startLine, startChar, endLine, endChar, message));
        };
        doc.SetText(text, handler);
        return messages;
    }
} // namespace

TEST_CASE("stress vscode: a document with the windows new lines", "[gsc][ast][stress]") {
    TextDocument doc{};
    std::vector<std::string> messages{
        SetTextMessages(doc, "function f() {\r\n    a = 1;\r\n    b = a;\r\n    c = 1 / 0;\r\n}\r\n")
    };
    // the warning of the division, on the line 4
    REQUIRE(messages.size() == 1);
    CHECK(messages[0].starts_with("4:"));

    std::vector<TypeHint> hints{ doc.GetTypeHints(0, 100) };
    REQUIRE(hints.size() == 3);
    CHECK(hints[0].line == 1);
    CHECK(hints[0].character == 5);

    std::vector<DefinitionLink> links{ doc.GetDefinitions(2, 8) };
    REQUIRE(links.size() == 1);
    CHECK(links[0].targetLine == 1);
    CHECK(links[0].targetStartCharacter == 4);
}

TEST_CASE("stress vscode: the directives with the windows new lines and tabs", "[gsc][ast][stress]") {
    TextDocument doc{};
    doc.text = "#insert typing.gsh;\r\n\t#using\tscripts\\a\\b;\r\n#include   scripts/c ;\r\n";
    std::vector<tool::vscode::IncludeDirective> directives{ doc.FindIncludeDirectives() };
    REQUIRE(directives.size() == 3);
    CHECK(directives[0].path == "typing.gsh");
    CHECK(directives[1].path == "scripts\\a\\b");
    CHECK(directives[2].path == "scripts/c");
}

TEST_CASE("stress vscode: the uris with special characters", "[gsc][ast][stress]") {
    CHECK(
        UriToPath("file:///C%3A/caf%C3%A9/a%20b.gsc").generic_u8string() ==
        std::filesystem::path{ u8"C:/caf\u00e9/a b.gsc" }.generic_u8string()
    );

    std::filesystem::path path{ u8"c:/dir/dossier \u00e9/fichier #1 (copie).gsc" };
    std::string uri{ PathToUri(path) };
    CHECK(uri.find(' ') == std::string::npos);
    CHECK(uri.find('#') == std::string::npos);
    CHECK(UriToPath(uri).generic_u8string() == path.generic_u8string());
}

TEST_CASE("stress vscode: the document can be changed many times", "[gsc][ast][stress]") {
    TextDocument doc{};
    for (int i = 0; i < 30; i++) {
        std::string text{ "#constexpr A = " + std::to_string(i) + ";\nfunction f() {\n    x = A + " +
                          std::to_string(i) + ";\n}\n" };
        std::vector<std::string> messages{ SetTextMessages(doc, text) };
        CHECK(messages.empty());
        REQUIRE(doc.constexprValues.contains("a"));
        CHECK(doc.constexprValues["a"] == std::to_string(i));
    }
    // the values of the previous text are removed
    SetTextMessages(doc, "function f() {}\n");
    CHECK(doc.constexprValues.empty());
}

/*
 * Robustness
 */

TEST_CASE("stress: the broken sources don't crash the passes", "[gsc][ast][stress]") {
    const char* sources[]{
        "function",
        "function f(",
        "function f() {",
        "function f() { a = ; }",
        "function f() { if () {} }",
        "function f() { if (a) }",
        "function f() { while (a) }",
        "function f() { for (;) {} }",
        "function f() { foreach (in x) {} }",
        "function f() { foreach (a b in x) {} }",
        "function f() { switch (x) { case: } }",
        "function f() { switch (x) { default default: } }",
        "function f() { [a, b] = ; }",
        "function f() { x = constexpr(); }",
        "function f() { x = constexpr(1; }",
        "function f() { x = (1, 2; }",
        "function f() { x = [1, 2; }",
        "function f() { x = { #a: }; }",
        "function f() { x = new ; }",
        "function f() { x = a ? b; }",
        "function f() { x = a ?? ; }",
        "function f() { x = 1 +; }",
        "function f() { x = !; }",
        "function f() { x = a.; }",
        "function f() { x = a[; }",
        "function f() { x = f(1,; }",
        "function f() { x = [[a]](; }",
        "function f() { goto; }",
        "function f() { wait; }",
        "function f() { LABEL: }",
        "function f(a, ) {}",
        "function f(a = ) {}",
        "function f(...,a) {}",
        "function f() => {}",
        "function detour () {}",
        "function event_handler[] f() {}",
        "#constexpr;",
        "#constexpr A;",
        "#constexpr A = ;",
        "#constexpr A = func();",
        "#static_assert(",
        "#static_assert();",
        "#static_assert(1,);",
        "#static_assert(1, 2);",
        "#insert",
        "#include;",
        "#using_animtree(;",
        "#precache(\"a\");",
        "#namespace;",
        "#file;",
        "class {",
        "class a : {",
        "class a { var; }",
        "class a { function }",
        "}}}}",
        "((((",
        "\"unterminated",
        "/* unterminated",
        "/# function f() {}",
        "#/",
        "a b c d",
        "",
        "   \n\n\t",
        "function f() { x = #\"\"; }",
        "function f() { x = #unknown\"a\"; }",
        "function f() { x = #\"a\" + #\"b\"; }",
        "function f() { x = 99999999999999999999999999; }",
        "function f() { x = 0xFFFFFFFFFFFFFFFFFFFF; }",
    };
    for (const char* source : sources) {
        INFO("source: " << source);
        CHECK_NOTHROW(RunAllPasses(source));

        TextDocument doc{};
        CHECK_NOTHROW(SetTextMessages(doc, source));
        CHECK_NOTHROW(doc.GetTypeHints(0, 100));
        CHECK_NOTHROW(doc.GetDefinitions(0, 3));
    }
}

TEST_CASE("stress: the broken sources report an error", "[gsc][ast][stress]") {
    const char* sources[]{
        "function f(",
        "function f() { a = ; }",
        "function f() { if () {} }",
        "function f() { x = 1 +; }",
        "function f() { x = f(1,; }",
        "#constexpr A = ;",
        "#static_assert(",
        "class {",
        "}}}}",
        "((((",
    };
    for (const char* source : sources) {
        INFO("source: " << source);
        AstParseResult res{ ParseGscAst(source) };
        CHECK(res.HasErrors());
    }
}

TEST_CASE("stress: the repository scripts don't crash the passes", "[gsc][ast][stress]") {
    std::filesystem::path root{ FindRepositoryRoot() };
    if (root.empty()) {
        SKIP("the scripts of the repository aren't available");
    }

    size_t files{};
    size_t withErrors{};
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::recursive_directory_iterator(root / "test" / "gsc-compiler")) {
        std::string ext{ entry.path().extension().string() };
        if (!entry.is_regular_file() || (ext != ".gsc" && ext != ".csc")) {
            continue;
        }
        std::string content{};
        if (!utils::ReadFile(entry.path(), content)) {
            continue;
        }
        INFO("file: " << entry.path().string());
        std::string source{ Preprocess(content, entry.path().parent_path()) };

        AstParseResult res{ ParseGscAst(source) };
        REQUIRE(res.prog != nullptr);
        files++;
        withErrors += res.HasErrors() ? 1 : 0;

        std::vector<AstDiagnostic> diags{};
        CHECK_NOTHROW(OptimizeGscAst(*res.prog, diags));

        // the location of the nodes are valid even for the real scripts
        LocationChecker checker{ !res.HasErrors() };
        res.prog->VisitChildren(checker);
        INFO(JoinFirst(checker.failures, 10));
        CHECK(checker.failures.empty());
    }
    INFO(files << " files, " << withErrors << " with syntax errors");
    CHECK(files > 10);
}

TEST_CASE("stress: mutated scripts don't crash the passes", "[gsc][ast][stress]") {
    std::filesystem::path root{ FindRepositoryRoot() };
    std::vector<std::string> corpus{ RICH_PROGRAM };
    if (!root.empty()) {
        for (const std::filesystem::directory_entry& entry :
             std::filesystem::recursive_directory_iterator(root / "test" / "gsc-compiler")) {
            std::string ext{ entry.path().extension().string() };
            std::error_code error{};
            if (!entry.is_regular_file() || (ext != ".gsc" && ext != ".csc") ||
                std::filesystem::file_size(entry.path(), error) > 6000) {
                continue;
            }
            std::string content{};
            if (utils::ReadFile(entry.path(), content)) {
                corpus.push_back(Preprocess(content, entry.path().parent_path()));
            }
        }
    }

    // deterministic mutations
    std::mt19937 random{ 20260101 };
    const std::string chars{ "(){}[];,.+-*/<>=!?:\"'#@$%&|^~ \n" };
    size_t runs{};
    for (const std::string& source : corpus) {
        for (int i = 0; i < 12 && !source.empty(); i++) {
            std::string mutated{ source };
            size_t pos{ random() % mutated.size() };
            switch (random() % 5) {
            case 0: // delete a span
                mutated.erase(pos, 1 + random() % 20);
                break;
            case 1: // replace a char
                mutated[pos] = chars[random() % chars.size()];
                break;
            case 2: // insert a char
                mutated.insert(mutated.begin() + pos, chars[random() % chars.size()]);
                break;
            case 3: // truncate
                mutated.resize(pos);
                break;
            default: // duplicate a span
                mutated.insert(pos, mutated.substr(pos, 1 + random() % 30));
                break;
            }
            INFO("mutation " << i << " of a script of " << source.size() << " chars at " << pos);
            CHECK_NOTHROW(RunAllPasses(mutated));
            runs++;
        }
    }
    INFO(runs << " mutations");
    CHECK(runs > 50);
}
