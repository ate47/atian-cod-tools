#include <includes.hpp>

#include <tests/gsc/gsc_ast_test_utils.hpp>

using namespace gsc_ast_test;

/*
 * Tests of the resolution of the names (symbols of the variables) and of the types of the variables following the flow
 * of the functions (gsc_compiler_ast_resolver.cpp and gsc_compiler_ast_types.cpp).
 */

namespace {
    // parse "function test(<params>) { <stmts> }", the result owns the AST
    const AstBlock& ParseBody(
        AstParseResult& res, const std::string& stmts, const std::string& params = "",
        const AstResolveContext* context = nullptr
    ) {
        res = ParseGscAst("function test(" + params + ") {\n" + stmts + "\n}\n", context);
        INFO("syntax errors: " << res.syntaxErrors);
        REQUIRE(res.syntaxErrors == 0);
        REQUIRE_FALSE(res.HasErrors());
        REQUIRE(res.prog != nullptr);
        const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
        REQUIRE(func.body != nullptr);
        return *func.body;
    }

    const AstAssign& AssignAt(const AstBlock& body, size_t index) {
        REQUIRE(index < body.stmts.size());
        return As<AstAssign>(As<AstExprStmt>(body.stmts[index]).expr);
    }

    // value of the assignment at an index of the block
    const AstExpr& ValueAt(const AstBlock& body, size_t index) {
        const AstAssign& set{ AssignAt(body, index) };
        REQUIRE(set.value != nullptr);
        return *set.value;
    }

    size_t Count(const AstParseResult& res, AstDiagnosticLevel level) {
        size_t count{};
        for (const AstDiagnostic& diag : res.diagnostics) {
            if (diag.level == level) {
                count++;
            }
        }
        return count;
    }

    AstTypeSet Types(std::initializer_list<AstDataType> types) {
        AstTypeSet set{ AstTypeSet::Empty() };
        for (AstDataType type : types) {
            set = set.Union(AstTypeSet::Of(type));
        }
        return set;
    }

    AstSymbolKind KindOf(const AstExpr& expr) {
        const AstIdentifier& idf{ As<AstIdentifier>(expr) };
        REQUIRE(idf.symbol != nullptr);
        return idf.symbol->kind;
    }
} // namespace

/*
 * Type sets
 */

TEST_CASE("type set: operations", "[gsc][ast][variables]") {
    AstTypeSet any{ AstTypeSet::Any() };
    CHECK(any.unknown);
    CHECK(any.Single() == ADT_ANY);
    CHECK(any.ToString() == "any");

    AstTypeSet integer{ AstTypeSet::Of(ADT_INTEGER) };
    CHECK(integer.IsSingle());
    CHECK(integer.Single() == ADT_INTEGER);
    CHECK(integer.Has(ADT_INTEGER));
    CHECK_FALSE(integer.Has(ADT_FLOAT));
    CHECK(integer.ToString() == "integer");

    AstTypeSet both{ integer.Union(AstTypeSet::Of(ADT_UNDEFINED)) };
    CHECK_FALSE(both.IsSingle());
    CHECK(both.Single() == ADT_ANY);
    CHECK(both.ToString() == "undefined | integer");
    CHECK(both.Without(ADT_UNDEFINED) == integer);

    AstTypeSet maybeUndefined{ AstTypeSet::Of(ADT_UNDEFINED).Union(any) };
    CHECK(maybeUndefined.ToString() == "undefined | any");
    CHECK(maybeUndefined.Without(ADT_UNDEFINED) == any);

    CHECK(AstTypeSet::Empty().IsEmpty());
    CHECK(AstTypeSet::Empty().ToString() == "never");
}

/*
 * Resolution of the names
 */

TEST_CASE("names: a local is declared by its first assignment", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    a = 1;\n    b = a;\n    c = d;\n    d = 2;") };

    const AstAssign& first{ AssignAt(body, 0) };
    REQUIRE(As<AstIdentifier>(first.target).symbol != nullptr);
    CHECK(As<AstIdentifier>(first.target).symbol->kind == SYM_LOCAL);
    CHECK(As<AstIdentifier>(first.target).symbol->name == "a");

    // a is read after its assignment: same symbol
    CHECK(As<AstIdentifier>(ValueAt(body, 1)).symbol == As<AstIdentifier>(first.target).symbol);

    // d is read before its first assignment
    CHECK(KindOf(ValueAt(body, 2)) == SYM_UNRESOLVED);
    CHECK(As<AstIdentifier>(AssignAt(body, 3).target).symbol->kind == SYM_LOCAL);
}

TEST_CASE("names: parameters", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    a = p;\n    p = 1;", "p, q = 5") };
    CHECK(KindOf(ValueAt(body, 0)) == SYM_PARAM);
    // assigning a param doesn't create a local
    CHECK(As<AstIdentifier>(AssignAt(body, 1).target).symbol->kind == SYM_PARAM);

    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    REQUIRE(func.scope != nullptr);
    CHECK(func.scope->Find("p") != nullptr);
    CHECK(func.scope->Find("q") != nullptr);
}

TEST_CASE("names: self and the constexpr", "[gsc][ast][variables]") {
    AstParseResult res{ ParseGscAst(
        "#define MY_CONST = 5;\nfunction test() {\n    a = self;\n    b = MY_CONST;\n    c = my_const;\n}\n"
    ) };
    REQUIRE_FALSE(res.HasErrors());
    const AstFunction& func{ As<AstFunction>(res.prog->items[1]) };
    CHECK(KindOf(ValueAt(*func.body, 0)) == SYM_SELF);
    CHECK(KindOf(ValueAt(*func.body, 1)) == SYM_CONSTEXPR);
    // the names are case insensitive for the constexpr
    CHECK(KindOf(ValueAt(*func.body, 2)) == SYM_CONSTEXPR);
    CHECK(As<AstIdentifier>(ValueAt(*func.body, 1)).symbol == As<AstIdentifier>(ValueAt(*func.body, 2)).symbol);
}

TEST_CASE("names: globals of the vm", "[gsc][ast][variables]") {
    AstResolveContext context{};
    context.AddGlobal("level");
    context.AddGlobal("Game");

    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    a = level;\n    b = GAME;\n    c = other;", "", &context) };
    CHECK(KindOf(ValueAt(body, 0)) == SYM_GLOBAL);
    CHECK(KindOf(ValueAt(body, 1)) == SYM_GLOBAL);
    CHECK(KindOf(ValueAt(body, 2)) == SYM_UNRESOLVED);

    // without the context the globals are unknown names
    const AstBlock& noContext{ ParseBody(res, "    a = level;") };
    CHECK(KindOf(ValueAt(noContext, 0)) == SYM_UNRESOLVED);
}

TEST_CASE("names: the unknown names are reported with a complete context", "[gsc][ast][variables]") {
    AstResolveContext context{};
    context.AddGlobal("level");

    AstParseResult res{};
    ParseBody(res, "    a = level;\n    b = unknown_name;", "", &context);
    CHECK(Count(res, AST_DIAG_WARNING) == 0);

    context.complete = true;
    ParseBody(res, "    a = level;\n    b = unknown_name;\n    c = a;", "", &context);
    REQUIRE(Count(res, AST_DIAG_WARNING) == 1);
    CHECK(res.diagnostics[0].loc.line == 3);
}

TEST_CASE("names: foreach, array unpack and operators declare variables", "[gsc][ast][variables]") {
    AstResolveContext context{};
    context.AddUnpackOperator("waittill");

    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    foreach (k, v in arr) {\n"
        "    }\n"
        "    [x, y] = arr;\n"
        "    self waittill(\"event\", w, z);\n"
        "    a = k;\n"
        "    b = v;\n"
        "    c = x;\n"
        "    d = w;\n"
        "    e = z;",
        "arr",
        &context
    ) };
    for (size_t i = 3; i <= 7; i++) {
        INFO("statement " << i);
        CHECK(KindOf(ValueAt(body, i)) == SYM_LOCAL);
    }
}

TEST_CASE("names: an operator without the context doesn't declare variables", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    self waittill(\"event\", w);\n    a = w;") };
    CHECK(KindOf(ValueAt(body, 1)) == SYM_UNRESOLVED);
}

TEST_CASE("names: the lambdas don't capture the variables", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    a = 1;\n    f = (x) { return a + x; };") };

    const AstFunction& lambda{ As<AstFunction>(ValueAt(body, 1)) };
    REQUIRE(lambda.scope != nullptr);
    REQUIRE(lambda.body != nullptr);
    const AstOperator& ret{ As<AstOperator>(lambda.body->stmts[0]) };
    const AstBinary& sum{ As<AstBinary>(ret.value) };
    // a isn't captured, x is the param of the lambda
    CHECK(KindOf(*sum.left) == SYM_UNRESOLVED);
    CHECK(KindOf(*sum.right) == SYM_PARAM);
}

/*
 * Types of the variables
 */

TEST_CASE("flow: a local is undefined before its first assignment", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    a = 1;\n    b = a;") };
    CHECK(ValueAt(body, 1).types == Types({ ADT_INTEGER }));
}

TEST_CASE("flow: an assignment replaces the type of the variable", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    x = undefined;\n    x = 5;\n    y = x;\n    x = \"str\";\n    z = x;") };
    CHECK(ValueAt(body, 2).types == Types({ ADT_INTEGER }));
    CHECK(ValueAt(body, 4).types == Types({ ADT_STRING }));
}

TEST_CASE("flow: the params and the unknown values are any", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    a = p;\n    b = func();\n    c = b;", "p") };
    CHECK(ValueAt(body, 0).types == AstTypeSet::Any());
    CHECK(ValueAt(body, 2).types == AstTypeSet::Any());
}

TEST_CASE("flow: the types are merged after a condition", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    if (p) {\n"
        "        x = 1;\n"
        "    } else {\n"
        "        x = \"s\";\n"
        "    }\n"
        "    y = x;\n"
        "    if (p) {\n"
        "        z = 1;\n"
        "    }\n"
        "    w = z;",
        "p"
    ) };
    CHECK(ValueAt(body, 1).types == Types({ ADT_INTEGER, ADT_STRING }));
    // not assigned in the else path
    CHECK(ValueAt(body, 3).types == Types({ ADT_INTEGER, ADT_UNDEFINED }));
}

TEST_CASE("flow: isdefined narrows the type", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    v = undefined;\n"
        "    if (p) {\n"
        "        v = 1;\n"
        "    }\n"
        "    if (isdefined(v)) {\n"
        "        a = v;\n"
        "    } else {\n"
        "        b = v;\n"
        "    }\n"
        "    c = v;",
        "p"
    ) };

    const AstIf& cond{ As<AstIf>(body.stmts[2]) };
    const AstBlock& onTrue{ As<AstBlock>(cond.onTrue) };
    const AstBlock& onFalse{ As<AstBlock>(cond.onFalse) };
    CHECK(ValueAt(onTrue, 0).types == Types({ ADT_INTEGER }));
    CHECK(ValueAt(onFalse, 0).types == Types({ ADT_UNDEFINED }));
    // merged after the condition
    CHECK(ValueAt(body, 3).types == Types({ ADT_INTEGER, ADT_UNDEFINED }));
}

TEST_CASE("flow: the other conditions narrow the type", "[gsc][ast][variables]") {
    const char* conditions[]{ "isdefined(v)",      "v is defined",     "v is not undefined", "v != undefined", "v",
                              "!(v is undefined)", "isdefined(v) && p" };
    for (const char* condition : conditions) {
        INFO("condition: " << condition);
        AstParseResult res{};
        const AstBlock& body{ ParseBody(
            res,
            std::string{ "    v = undefined;\n    if (p) {\n        v = 1;\n    }\n    if (" } + condition +
                ") {\n        a = v;\n    }",
            "p"
        ) };
        const AstIf& cond{ As<AstIf>(body.stmts[2]) };
        CHECK(ValueAt(As<AstBlock>(cond.onTrue), 0).types == Types({ ADT_INTEGER }));
    }
}

TEST_CASE("flow: an early return narrows the type", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    v = undefined;\n"
        "    if (p) {\n"
        "        v = 1;\n"
        "    }\n"
        "    if (!isdefined(v)) {\n"
        "        return;\n"
        "    }\n"
        "    a = v;",
        "p"
    ) };
    CHECK(ValueAt(body, 3).types == Types({ ADT_INTEGER }));
}

TEST_CASE("flow: the types of a loop", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    i = 0;\n"
        "    while (i < 10) {\n"
        "        i++;\n"
        "    }\n"
        "    a = i;\n"
        "    x = 1;\n"
        "    while (p) {\n"
        "        x = \"s\";\n"
        "    }\n"
        "    b = x;",
        "p"
    ) };
    CHECK(ValueAt(body, 2).types == Types({ ADT_INTEGER }));
    // the loop can be skipped
    CHECK(ValueAt(body, 5).types == Types({ ADT_INTEGER, ADT_STRING }));
}

TEST_CASE("flow: the types at the start of the loop use the end of the previous iteration", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    x = 1;\n"
        "    while (p) {\n"
        "        a = x;\n"
        "        x = \"s\";\n"
        "    }",
        "p"
    ) };
    const AstWhile& loop{ As<AstWhile>(body.stmts[1]) };
    const AstBlock& loopBody{ As<AstBlock>(loop.body) };
    CHECK(ValueAt(loopBody, 0).types == Types({ ADT_INTEGER, ADT_STRING }));
}

TEST_CASE("flow: break and continue", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    x = undefined;\n"
        "    while (1) {\n"
        "        x = 5;\n"
        "        break;\n"
        "    }\n"
        "    a = x;\n"
        "    y = undefined;\n"
        "    for (i = 0; i < 3; i++) {\n"
        "        if (p) {\n"
        "            continue;\n"
        "        }\n"
        "        y = \"s\";\n"
        "    }\n"
        "    b = y;",
        "p"
    ) };
    // the loop can only be left with the break
    CHECK(ValueAt(body, 2).types == Types({ ADT_INTEGER }));
    CHECK(ValueAt(body, 5).types == Types({ ADT_UNDEFINED, ADT_STRING }));
}

TEST_CASE("flow: switch", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    switch (p) {\n"
        "    case 1:\n"
        "        x = 1;\n"
        "        break;\n"
        "    default:\n"
        "        x = \"s\";\n"
        "        break;\n"
        "    }\n"
        "    a = x;\n"
        "    switch (p) {\n"
        "    case 1:\n"
        "        y = 1;\n"
        "        break;\n"
        "    }\n"
        "    b = y;",
        "p"
    ) };
    CHECK(ValueAt(body, 1).types == Types({ ADT_INTEGER, ADT_STRING }));
    // no default
    CHECK(ValueAt(body, 3).types == Types({ ADT_INTEGER, ADT_UNDEFINED }));
}

TEST_CASE("flow: the foreach key is undefined after the loop", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(
        res,
        "    foreach (k, v in arr) {\n"
        "        a = k;\n"
        "    }\n"
        "    b = k;",
        "arr"
    ) };
    const AstForeach& loop{ As<AstForeach>(body.stmts[0]) };
    CHECK(ValueAt(As<AstBlock>(loop.body), 0).types == AstTypeSet::Any());
    CHECK(ValueAt(body, 1).types == Types({ ADT_UNDEFINED }).Union(AstTypeSet::Any()));
}

TEST_CASE("flow: a value assigned in an array access creates the array", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    a[0] = 1;\n    b = a;") };
    CHECK(ValueAt(body, 1).types == Types({ ADT_ARRAY }));
}

TEST_CASE("flow: the jumps disable the analysis of the function", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    x = 1;\n    goto end;\n    x = \"s\";\n    end:\n    a = x;") };
    const AstAssign& last{ As<AstAssign>(As<AstExprStmt>(body.stmts[3]).expr) };
    CHECK(last.value->types == AstTypeSet::Any());
}

TEST_CASE("flow: the lambdas have their own flow", "[gsc][ast][variables]") {
    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    x = 1;\n    f = (p) { y = p; x = 2; return y; };\n    a = x;") };
    CHECK(ValueAt(body, 2).types == Types({ ADT_INTEGER }));
}

TEST_CASE("flow: the operators with the variables set by an operator are unknown", "[gsc][ast][variables]") {
    AstResolveContext context{};
    context.AddUnpackOperator("waittill");

    AstParseResult res{};
    const AstBlock& body{ ParseBody(res, "    self waittill(\"event\", w);\n    a = w;", "", &context) };
    CHECK(ValueAt(body, 1).types == AstTypeSet::Any());
}

TEST_CASE("flow: constexpr values are typed", "[gsc][ast][variables]") {
    AstParseResult res{ ParseGscAst("#define C = \"str\";\nfunction test() {\n    a = C;\n}\n") };
    REQUIRE_FALSE(res.HasErrors());
    const AstFunction& func{ As<AstFunction>(res.prog->items[1]) };
    CHECK(ValueAt(*func.body, 0).types == Types({ ADT_STRING }));
}

/*
 * Diagnostics of the variables
 */

TEST_CASE("diagnostics: always undefined is a warning", "[gsc][ast][variables]") {
    AstParseResult res{};
    ParseBody(res, "    v = undefined;\n    r = v + 1;");
    CHECK(Count(res, AST_DIAG_WARNING) == 1);
    CHECK(Count(res, AST_DIAG_HINT) == 0);
}

TEST_CASE("diagnostics: maybe undefined is a hint", "[gsc][ast][variables]") {
    AstParseResult res{};
    ParseBody(res, "    v = undefined;\n    if (p) {\n        v = 1;\n    }\n    r = v + 1;", "p");
    CHECK(Count(res, AST_DIAG_WARNING) == 0);
    REQUIRE(Count(res, AST_DIAG_HINT) == 1);
    CHECK(res.diagnostics.back().loc.line == 6);
}

TEST_CASE("diagnostics: no hint after the check of the value", "[gsc][ast][variables]") {
    AstParseResult res{};
    ParseBody(
        res,
        "    v = undefined;\n    if (p) {\n        v = 1;\n    }\n    if (isdefined(v)) {\n        r = v + 1;\n    }",
        "p"
    );
    CHECK(Count(res, AST_DIAG_WARNING) == 0);
    CHECK(Count(res, AST_DIAG_HINT) == 0);
}

TEST_CASE("diagnostics: the loop with a value found by a condition", "[gsc][ast][variables]") {
    AstParseResult res{};
    ParseBody(
        res,
        "    v = undefined;\n"
        "    max = 0;\n"
        "    foreach (e in arr) {\n"
        "        if (e.something > max) {\n"
        "            v = e.origin;\n"
        "            max = e.something;\n"
        "        }\n"
        "    }\n"
        "    r = v;\n"
        "    s = v + (1, 2, 3);",
        "arr"
    );
    // v is undefined if nothing was found, so the sum can fail
    CHECK(Count(res, AST_DIAG_WARNING) == 0);
    CHECK(Count(res, AST_DIAG_HINT) == 1);
}

TEST_CASE("diagnostics: no diagnostic in the code after a return", "[gsc][ast][variables]") {
    AstParseResult res{};
    ParseBody(res, "    v = undefined;\n    return;\n    r = v + 1;");
    CHECK(res.diagnostics.empty());
}

TEST_CASE("diagnostics: the diagnostics of a loop are reported once", "[gsc][ast][variables]") {
    AstParseResult res{};
    ParseBody(res, "    v = undefined;\n    while (p) {\n        r = v + 1;\n        v = 1;\n    }", "p");
    // v is undefined at the first iteration, then it is an integer
    CHECK(Count(res, AST_DIAG_HINT) == 1);
    CHECK(Count(res, AST_DIAG_WARNING) == 0);
}
