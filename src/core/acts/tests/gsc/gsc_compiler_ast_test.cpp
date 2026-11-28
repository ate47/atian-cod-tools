#include <includes.hpp>

#include <tests/gsc/gsc_ast_test_utils.hpp>

using namespace gsc_ast_test;

TEST_CASE("AST: top level elements and function header", "[gsc][ast]") {
    const std::string source{ R"(
#include scripts/shared/util_shared;
#namespace mytest;

function private autoexec(5) foo(a, &b, c = 5) {
    level.x = a + b * 2;
    if (a == 1) {
        return;
    } else {
        wait 0.5;
    }
}
)" };

    AstParseResult result{ ParseOk(source) };
    const std::vector<NodePtr>& items{ result.prog->items };
    REQUIRE(items.size() == 3);

    SECTION("include and namespace") {
        CHECK(As<AstInclude>(items[0]).path == "scripts/shared/util_shared");
        CHECK(As<AstNamespace>(items[1]).name == "mytest");
    }

    const AstFunction& func{ As<AstFunction>(items[2]) };

    SECTION("function modifiers") {
        CHECK(func.name == "foo");
        CHECK(func.isPrivate);
        CHECK(func.isAutoexec);
        CHECK_FALSE(func.isEventHandler);
        CHECK_FALSE(func.isDetour);
        CHECK(As<AstInteger>(func.autoexecOrder).value == 5);
    }

    SECTION("function params") {
        REQUIRE(func.params.size() == 3);

        CHECK(func.params[0].name == "a");
        CHECK(func.params[0].modifier == 0);
        CHECK_FALSE(func.params[0].defaultValue);

        CHECK(func.params[1].name == "b");
        CHECK(func.params[1].modifier == '&');

        CHECK(func.params[2].name == "c");
        CHECK(As<AstInteger>(func.params[2].defaultValue).value == 5);
    }

    SECTION("location") {
        // the source starts with a new line
        CHECK(func.loc.line == 5);
        CHECK(func.loc.column == 0);
        CHECK(func.loc.endLine == 12);
        CHECK(func.nameLoc.line == 5);
    }

    REQUIRE(func.body != nullptr);
    REQUIRE(func.body->stmts.size() == 2);

    SECTION("assign statement with operator precedence") {
        // level.x = a + b * 2;
        const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[0]).expr) };
        CHECK(set.op == "=");

        const AstMember& target{ As<AstMember>(set.target) };
        CHECK(As<AstIdentifier>(target.object).name == "level");
        CHECK(target.field == "x");
        CHECK_FALSE(target.safe);

        // a + (b * 2)
        const AstBinary& add{ As<AstBinary>(set.value) };
        CHECK(add.op == BINOP_ADD);
        CHECK(As<AstIdentifier>(add.left).name == "a");

        const AstBinary& mul{ As<AstBinary>(add.right) };
        CHECK(mul.op == BINOP_MUL);
        CHECK(As<AstIdentifier>(mul.left).name == "b");
        CHECK(As<AstInteger>(mul.right).value == 2);

        CHECK(add.ToString() == "AstBinary(+)");
        CHECK(mul.ToString() == "AstBinary(*)");
    }

    SECTION("if / else statement") {
        const AstIf& ifs{ As<AstIf>(func.body->stmts[1]) };

        const AstBinary& cond{ As<AstBinary>(ifs.cond) };
        CHECK(cond.op == BINOP_EQ);
        CHECK(As<AstIdentifier>(cond.left).name == "a");
        CHECK(As<AstInteger>(cond.right).value == 1);

        // return;
        const AstBlock& onTrue{ As<AstBlock>(ifs.onTrue) };
        REQUIRE(onTrue.stmts.size() == 1);
        const AstOperator& ret{ As<AstOperator>(onTrue.stmts[0]) };
        CHECK(ret.op == OPERATOR_RETURN);
        CHECK_FALSE(ret.value);

        // wait 0.5;
        const AstBlock& onFalse{ As<AstBlock>(ifs.onFalse) };
        REQUIRE(onFalse.stmts.size() == 1);
        const AstOperator& wait{ As<AstOperator>(onFalse.stmts[0]) };
        CHECK(wait.op == OPERATOR_WAIT);
        CHECK(As<AstFloat>(wait.value).value == 0.5f);
    }
}

TEST_CASE("AST: calls, arrays and loops", "[gsc][ast]") {
    const std::string source{ R"(
function test() {
    level thread helper::run(1, "two");
    arr = [1, 2, key: 3];
    foreach (k, v in arr) {
        println(k);
    }
    for (i = 0; i < 10; i++) {
        continue;
    }
}
)" };

    AstParseResult result{ ParseOk(source) };
    REQUIRE(result.prog->items.size() == 1);
    const AstFunction& func{ As<AstFunction>(result.prog->items[0]) };
    REQUIRE(func.body != nullptr);
    REQUIRE(func.body->stmts.size() == 4);

    SECTION("threaded call with a namespace") {
        const AstCall& call{ As<AstCall>(As<AstExprStmt>(func.body->stmts[0]).expr) };
        CHECK(As<AstIdentifier>(call.self).name == "level");
        CHECK(call.modifier == CALLMOD_THREAD);
        CHECK(call.targetKind == CALLTARGET_NAME);
        CHECK(call.nsp == "helper");
        CHECK_FALSE(call.nspIsPath);
        CHECK(call.name == "run");
        REQUIRE(call.args.size() == 2);
        CHECK(As<AstInteger>(call.args[0]).value == 1);
        CHECK(As<AstString>(call.args[1]).value == "two");
    }

    SECTION("array definition") {
        const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(func.body->stmts[1]).expr) };
        CHECK(As<AstIdentifier>(set.target).name == "arr");

        const AstArray& arr{ As<AstArray>(set.value) };
        REQUIRE(arr.items.size() == 3);

        CHECK_FALSE(arr.items[0].key);
        CHECK(As<AstInteger>(arr.items[0].value).value == 1);
        CHECK_FALSE(arr.items[1].key);
        CHECK(As<AstInteger>(arr.items[1].value).value == 2);
        CHECK(As<AstIdentifier>(arr.items[2].key).name == "key");
        CHECK(As<AstInteger>(arr.items[2].value).value == 3);
    }

    SECTION("foreach") {
        const AstForeach& fe{ As<AstForeach>(func.body->stmts[2]) };
        CHECK(fe.key == "k");
        CHECK(fe.value == "v");
        CHECK(As<AstIdentifier>(fe.iterable).name == "arr");

        const AstBlock& body{ As<AstBlock>(fe.body) };
        REQUIRE(body.stmts.size() == 1);
        const AstCall& call{ As<AstCall>(As<AstExprStmt>(body.stmts[0]).expr) };
        CHECK_FALSE(call.self);
        CHECK(call.nsp.empty());
        CHECK(call.name == "println");
        REQUIRE(call.args.size() == 1);
        CHECK(As<AstIdentifier>(call.args[0]).name == "k");
    }

    SECTION("for") {
        const AstFor& fr{ As<AstFor>(func.body->stmts[3]) };

        const AstAssign& init{ As<AstAssign>(fr.init) };
        CHECK(As<AstIdentifier>(init.target).name == "i");
        CHECK(As<AstInteger>(init.value).value == 0);

        CHECK(As<AstBinary>(fr.cond).op == BINOP_LT);

        const AstIncDec& step{ As<AstIncDec>(fr.step) };
        CHECK(step.increment);
        CHECK_FALSE(step.prefix);

        const AstBlock& body{ As<AstBlock>(fr.body) };
        REQUIRE(body.stmts.size() == 1);
        CHECK(As<AstOperator>(body.stmts[0]).op == OPERATOR_CONTINUE);
    }
}

TEST_CASE("AST: syntax errors are replaced by error nodes", "[gsc][ast]") {
    // the namespace is missing its name
    const std::string source{ R"(
#namespace;
function ok() {
}
)" };

    AstParseResult result{ ParseGscAst(source) };

    CHECK(result.syntaxErrors > 0);
    CHECK(result.HasErrors());
    REQUIRE(result.prog != nullptr);

    // the AST is still usable
    REQUIRE(result.prog->items.size() == 2);
    CHECK(result.prog->items[0]->Is<AstErrorStatement>());
    CHECK(As<AstFunction>(result.prog->items[1]).name == "ok");
}

TEST_CASE("AST: binary operators names", "[gsc][ast]") {
    CHECK(magic_enum::enum_name(BINOP_ADD) == "+");
    CHECK(magic_enum::enum_name(BINOP_COALESCE) == "??");
    CHECK(magic_enum::enum_name(BINOP_LE_SUPER_EQ) == "<==");

    std::optional<AstBinaryOp> op{ magic_enum::enum_cast<AstBinaryOp>("!==") };
    REQUIRE(op.has_value());
    CHECK(*op == BINOP_SUPER_NE);

    CHECK_FALSE(magic_enum::enum_cast<AstBinaryOp>("+=").has_value());
}
