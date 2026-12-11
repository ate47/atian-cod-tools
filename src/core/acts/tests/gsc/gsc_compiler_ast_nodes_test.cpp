#include <includes.hpp>

#include <tests/gsc/gsc_ast_test_utils.hpp>

using namespace gsc_ast_test;

/*
 * One (or more) test per AST node class, the tests are in the order of the classes in gsc_compiler_ast.hpp:
 * top level, statements, expressions, error nodes, then the visitor functions.
 */

/*
 * Top level
 */

TEST_CASE("AstProg / AstDevMarker: the items keep the source order", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk("/#\nfunction a() {}\n#/\nfunction b() {}\n") };
    const std::vector<NodePtr>& items{ res.prog->items };

    REQUIRE(items.size() == 4);
    CHECK(As<AstDevMarker>(items[0]).begin);
    CHECK(As<AstFunction>(items[1]).name == "a");
    CHECK_FALSE(As<AstDevMarker>(items[2]).begin);
    CHECK(As<AstFunction>(items[3]).name == "b");

    CHECK(res.prog->ToString() == "AstProg(4 items)");
    CHECK(items[0]->ToString() == "AstDevMarker(/#)");
    CHECK(items[2]->ToString() == "AstDevMarker(#/)");
}

TEST_CASE("AstInclude", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk("#include scripts/shared/util;\n#using scripts/zm/other;\n") };
    REQUIRE(res.prog->items.size() == 2);
    CHECK(As<AstInclude>(res.prog->items[0]).path == "scripts/shared/util");
    CHECK(As<AstInclude>(res.prog->items[1]).path == "scripts/zm/other");
}

TEST_CASE("AstUsingAnimtree", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk(R"(#using_animtree("generic");)") };
    REQUIRE(res.prog->items.size() == 1);
    const AstUsingAnimtree& tree{ As<AstUsingAnimtree>(res.prog->items[0]) };
    CHECK(tree.name == "generic");
    CHECK(tree.ToString() == "AstUsingAnimtree(\"generic\")");
}

TEST_CASE("AstPrecache", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk(R"(#precache("fx", "fx/test");)") };
    REQUIRE(res.prog->items.size() == 1);
    const AstPrecache& prec{ As<AstPrecache>(res.prog->items[0]) };
    CHECK(prec.type == "fx");
    CHECK(prec.value == "fx/test");
}

TEST_CASE("AstNamespace / AstFileNamespace", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk("#namespace my_namespace;\n#file myfile;\n") };
    REQUIRE(res.prog->items.size() == 2);
    CHECK(As<AstNamespace>(res.prog->items[0]).name == "my_namespace");
    CHECK(As<AstFileNamespace>(res.prog->items[1]).name == "myfile");
}

TEST_CASE("AstConstExpr", "[gsc][ast][nodes]") {
    // the preprocessor is in charge of that, so when we see a #define here, we assume
    // it is the constexpr one (serious compiler compatibility)
    AstParseResult res{ ParseOk("#define MY_CONST = 42;\n#constexpr MY_TEXT = \"hello\";\n") };
    REQUIRE(res.prog->items.size() == 2);

    const AstConstExpr& number{ As<AstConstExpr>(res.prog->items[0]) };
    CHECK(number.name == "MY_CONST");
    CHECK(As<AstInteger>(number.value).value == 42);

    const AstConstExpr& text{ As<AstConstExpr>(res.prog->items[1]) };
    CHECK(text.name == "MY_TEXT");
    CHECK(As<AstString>(text.value).value == "hello");
}

TEST_CASE("AstClassDef", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk(R"(
class myclass : parent1, parent2 {
    var a;
    var b = 5;

    function method(x) {
        return x;
    }
}
)") };
    REQUIRE(res.prog->items.size() == 1);
    const AstClassDef& cls{ As<AstClassDef>(res.prog->items[0]) };

    CHECK(cls.name == "myclass");
    REQUIRE(cls.parents.size() == 2);
    CHECK(cls.parents[0] == "parent1");
    CHECK(cls.parents[1] == "parent2");

    REQUIRE(cls.vars.size() == 2);
    CHECK(cls.vars[0].name == "a");
    CHECK_FALSE(cls.vars[0].defaultValue);
    CHECK(cls.vars[1].name == "b");
    CHECK(As<AstInteger>(cls.vars[1].defaultValue).value == 5);

    REQUIRE(cls.functions.size() == 1);
    CHECK(cls.functions[0]->name == "method");
    CHECK(cls.functions[0]->params.size() == 1);
}

TEST_CASE("AstFunction: event handler", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk("function event_handler[my_event] on_event(a) {}\n") };
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    CHECK(func.name == "on_event");
    CHECK(func.isEventHandler);
    CHECK(func.eventName == "my_event");
    CHECK_FALSE(func.isAutoexec);
}

TEST_CASE("AstFunction: detours", "[gsc][ast][nodes]") {
    SECTION("function detour") {
        AstParseResult res{ ParseOk("function detour mynsp<scripts/shared/util>::target(a) {}\n") };
        const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
        CHECK(func.isDetour);
        CHECK(func.detourNsp == "mynsp");
        CHECK(func.detourScript == "scripts/shared/util");
        CHECK(func.detourFunc == "target");
    }
    SECTION("builtin detour") {
        AstParseResult res{ ParseOk("function detour target(a) {}\n") };
        const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
        CHECK(func.isDetour);
        CHECK(func.detourNsp.empty());
        CHECK(func.detourScript.empty());
        CHECK(func.detourFunc == "target");
    }
}

TEST_CASE("AstFunction: arrow, varargs and pointer params", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk("function foo(*p, a = 1, ...) => {}\n") };
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    CHECK(func.arrow);
    REQUIRE(func.params.size() == 3);
    CHECK(func.params[0].name == "p");
    CHECK(func.params[0].modifier == '*');
    CHECK(func.params[1].name == "a");
    CHECK(As<AstInteger>(func.params[1].defaultValue).value == 1);
    CHECK(func.params[2].vararg);
    CHECK(func.params[2].name.empty());
}

TEST_CASE("AstFunction: anonymous function expression", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstFunction& func{ As<AstFunction>(ParseExpression(res, "function(a) { return a; }")) };
    CHECK(func.name.empty());
    CHECK(func.params.size() == 1);
    REQUIRE(func.body != nullptr);
    CHECK(func.body->stmts.size() == 1);
    CHECK(func.ToString().starts_with("AstFunction(<anonymous>"));
}

/*
 * Statements
 */

TEST_CASE("AstBlock: nested blocks", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "{ a = 1; { b = 2; } }") };
    REQUIRE(body.stmts.size() == 1);
    const AstBlock& block{ As<AstBlock>(body.stmts[0]) };
    REQUIRE(block.stmts.size() == 2);
    CHECK(block.stmts[0]->Is<AstExprStmt>());
    CHECK(As<AstBlock>(block.stmts[1]).stmts.size() == 1);
    CHECK(block.ToString() == "AstBlock(2 statements)");
}

TEST_CASE("AstDevBlock", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "/# a = 1; b = 2; #/") };
    REQUIRE(body.stmts.size() == 1);
    CHECK(As<AstDevBlock>(body.stmts[0]).stmts.size() == 2);
}

TEST_CASE("AstIf: without else", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "if (a) { b = 1; }") };
    REQUIRE(body.stmts.size() == 1);
    const AstIf& ifs{ As<AstIf>(body.stmts[0]) };
    CHECK(As<AstIdentifier>(ifs.cond).name == "a");
    CHECK(ifs.onTrue != nullptr);
    CHECK(ifs.onFalse == nullptr);
}

TEST_CASE("AstWhile", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "while (a < 10) { a++; }") };
    REQUIRE(body.stmts.size() == 1);
    const AstWhile& wh{ As<AstWhile>(body.stmts[0]) };
    CHECK(As<AstBinary>(wh.cond).op == BINOP_LT);
    CHECK(As<AstBlock>(wh.body).stmts.size() == 1);
}

TEST_CASE("AstDoWhile", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "do { a++; } while (a < 10);") };
    REQUIRE(body.stmts.size() == 1);
    const AstDoWhile& dw{ As<AstDoWhile>(body.stmts[0]) };
    CHECK(As<AstBlock>(dw.body).stmts.size() == 1);
    CHECK(As<AstBinary>(dw.cond).op == BINOP_LT);
}

TEST_CASE("AstFor: empty parts", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "for (;;) { break; }") };
    REQUIRE(body.stmts.size() == 1);
    const AstFor& fr{ As<AstFor>(body.stmts[0]) };
    CHECK_FALSE(fr.init);
    CHECK_FALSE(fr.cond);
    CHECK_FALSE(fr.step);
    CHECK(fr.body != nullptr);
}

TEST_CASE("AstForeach: only the value", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "foreach (v in arr) { a = v; }") };
    REQUIRE(body.stmts.size() == 1);
    const AstForeach& fe{ As<AstForeach>(body.stmts[0]) };
    CHECK(fe.key.empty());
    CHECK(fe.value == "v");
    CHECK(As<AstIdentifier>(fe.iterable).name == "arr");
    CHECK(fe.ToString() == "AstForeach(v)");
}

TEST_CASE("AstSwitch", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, R"(
switch (a) {
    case 1:
        b = 1;
        break;
    case "x":
    default:
        b = 2;
}
)") };
    REQUIRE(body.stmts.size() == 1);
    const AstSwitch& sw{ As<AstSwitch>(body.stmts[0]) };
    CHECK(As<AstIdentifier>(sw.value).name == "a");

    REQUIRE(sw.cases.size() == 3);

    CHECK_FALSE(sw.cases[0].isDefault);
    CHECK(As<AstInteger>(sw.cases[0].value).value == 1);
    CHECK(sw.cases[0].stmts.size() == 2);

    CHECK_FALSE(sw.cases[1].isDefault);
    CHECK(As<AstString>(sw.cases[1].value).value == "x");
    CHECK(sw.cases[1].stmts.empty());

    CHECK(sw.cases[2].isDefault);
    CHECK_FALSE(sw.cases[2].value);
    CHECK(sw.cases[2].stmts.size() == 1);

    CHECK(sw.ToString() == "AstSwitch(3 cases)");
}

TEST_CASE("AstExprStmt", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "foo();") };
    REQUIRE(body.stmts.size() == 1);
    const AstExprStmt& stmt{ As<AstExprStmt>(body.stmts[0]) };
    CHECK(As<AstCall>(stmt.expr).name == "foo");
    CHECK(stmt.label.empty());
}

TEST_CASE("AstOperator: break, continue, return with a value, labels and gotos", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, R"(
LABEL: a = 1;
goto LABEL;
jumpdev LABEL;
while (a) { break; }
while (a) { continue; }
return a;
)") };
    REQUIRE(body.stmts.size() == 6);

    // label before a statement
    CHECK(body.stmts[0]->label == "LABEL");
    CHECK(body.stmts[0]->Is<AstExprStmt>());

    const AstOperator& gt{ As<AstOperator>(body.stmts[1]) };
    CHECK(gt.op == OPERATOR_GOTO);
    CHECK(gt.hasTarget);
    CHECK(gt.target == "LABEL");
    CHECK(gt.ToString() == "AstOperator(goto LABEL)");

    const AstOperator& jd{ As<AstOperator>(body.stmts[2]) };
    CHECK(jd.op == OPERATOR_JUMPDEV);
    CHECK(jd.target == "LABEL");

    const AstWhile& brk{ As<AstWhile>(body.stmts[3]) };
    CHECK(As<AstOperator>(As<AstBlock>(brk.body).stmts[0]).op == OPERATOR_BREAK);

    const AstWhile& cnt{ As<AstWhile>(body.stmts[4]) };
    CHECK(As<AstOperator>(As<AstBlock>(cnt.body).stmts[0]).op == OPERATOR_CONTINUE);

    const AstOperator& ret{ As<AstOperator>(body.stmts[5]) };
    CHECK(ret.op == OPERATOR_RETURN);
    CHECK(As<AstIdentifier>(ret.value).name == "a");
}

TEST_CASE("AstNop", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "nop;\nnop(3);") };
    REQUIRE(body.stmts.size() == 2);
    CHECK_FALSE(As<AstNop>(body.stmts[0]).count);
    CHECK(As<AstInteger>(As<AstNop>(body.stmts[1]).count).value == 3);
}

TEST_CASE("AstDevOp", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "devop(0x1ff);") };
    REQUIRE(body.stmts.size() == 1);
    CHECK(As<AstInteger>(As<AstDevOp>(body.stmts[0]).value).value == 0x1ff);
}

TEST_CASE("AstArrayUnpack", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "[a, b, c] = arr;") };
    REQUIRE(body.stmts.size() == 1);
    const AstArrayUnpack& unpack{ As<AstArrayUnpack>(body.stmts[0]) };
    REQUIRE(unpack.names.size() == 3);
    CHECK(unpack.names[0].name == "a");
    CHECK(unpack.names[1].name == "b");
    CHECK(unpack.names[2].name == "c");
    CHECK(As<AstIdentifier>(unpack.value).name == "arr");
    CHECK(unpack.ToString() == "AstArrayUnpack(a, b, c)");
}

/*
 * Expressions
 */

TEST_CASE("AstIdentifier: location", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstIdentifier& idf{ As<AstIdentifier>(ParseExpression(res, "foo")) };
    CHECK(idf.name == "foo");
    // "    value = foo;" on the second line
    CHECK(idf.loc.line == 2);
    CHECK(idf.loc.column == 12);
    CHECK(idf.loc.endLine == 2);
    CHECK(idf.loc.endColumn == 15);
}

TEST_CASE("AstInteger: number formats", "[gsc][ast][nodes]") {
    struct IntTest {
        const char* text;
        int64_t value;
    };
    const IntTest tests[]{
        { "0", 0 }, { "42", 42 }, { "-5", -5 }, { "0x1F", 31 }, { "-0x10", -16 }, { "017", 15 }, { "0b101", 5 },
    };

    for (const IntTest& test : tests) {
        INFO("number " << test.text);
        AstParseResult res{};
        CHECK(As<AstInteger>(ParseExpression(res, test.text)).value == test.value);
    }
}

TEST_CASE("AstFloat", "[gsc][ast][nodes]") {
    AstParseResult res{};
    CHECK(As<AstFloat>(ParseExpression(res, "1.5")).value == 1.5f);
    CHECK(As<AstFloat>(ParseExpression(res, "-0.25")).value == -0.25f);
    CHECK(As<AstFloat>(ParseExpression(res, "1e3")).value == 1000.f);
}

TEST_CASE("AstBool / AstUndefined", "[gsc][ast][nodes]") {
    AstParseResult res{};
    CHECK(As<AstBool>(ParseExpression(res, "true")).value);
    CHECK_FALSE(As<AstBool>(ParseExpression(res, "false")).value);
    CHECK(ParseExpression(res, "undefined").Is<AstUndefined>());
}

TEST_CASE("AstString: escape sequences", "[gsc][ast][nodes]") {
    AstParseResult res{};
    // the sources are built outside of the macros, the raw strings with quotes and backslashes are a problem for the
    // stringification of the macro arguments
    const std::string plain{ "\"hello\"" };
    const std::string escaped{ "\"a\\nb\\t\\\"c\\\"\"" }; // GSC: "a\nb\t\"c\""
    const std::string empty{ "\"\"" };

    CHECK(As<AstString>(ParseExpression(res, plain)).value == "hello");
    CHECK(As<AstString>(ParseExpression(res, escaped)).value == "a\nb\t\"c\"");
    CHECK(As<AstString>(ParseExpression(res, empty)).value.empty());
}

TEST_CASE("AstIString", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstIString& str{ As<AstIString>(ParseExpression(res, R"(&"LOC_TEST")")) };
    CHECK(str.value == "LOC_TEST");
}

TEST_CASE("AstHashString: the type is mapped to a char", "[gsc][ast][nodes]") {
    AstParseResult res{};

    // # is the x64 type
    const AstHashString& basic{ As<AstHashString>(ParseExpression(res, R"(#"my_hash")")) };
    CHECK(basic.typeChar == 'x');
    CHECK(basic.value == "my_hash");
    // computed by the optimizer, it needs the VM
    CHECK(basic.hash == 0);
    CHECK(basic.ToString() == "AstHashString(x, \"my_hash\")");

    const AstHashString& typed{ As<AstHashString>(ParseExpression(res, R"(r"my_res")")) };
    CHECK(typed.typeChar == 'r');
    CHECK(typed.value == "my_res");

    const AstHashString& named{ As<AstHashString>(ParseExpression(res, R"(#scr"my_name")")) };
    CHECK(named.typeChar == 's');
    CHECK(named.value == "my_name");

    const AstHashString& dvar{ As<AstHashString>(ParseExpression(res, R"(#dvar"my_dvar")")) };
    CHECK(dvar.typeChar == 'd');

    const AstHashString& asset{ As<AstHashString>(ParseExpression(res, R"(%"my_asset")")) };
    CHECK(asset.typeChar == 'a');
}

TEST_CASE("AstHashString: #name is a script hash", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstHashString& hash{ As<AstHashString>(ParseExpression(res, "#my_name")) };
    CHECK(hash.typeChar == 's');
    CHECK(hash.value == "my_name");
    CHECK(hash.ToString() == "AstHashString(s, \"my_name\")");

    // same node as s"my_name"
    const AstHashString& same{ As<AstHashString>(ParseExpression(res, R"(s"my_name")")) };
    CHECK(same.typeChar == 's');
    CHECK(same.value == "my_name");
}

TEST_CASE("AstHashString: the hash is only in the description if it is computed", "[gsc][ast][nodes]") {
    AstHashString node{};
    node.typeChar = 'x';
    node.value = "abc";
    CHECK(node.ToString() == "AstHashString(x, \"abc\")");

    node.hash = 0xabc;
    CHECK(node.ToString() == "AstHashString(x, \"abc\", 0xabc)");
}

TEST_CASE("AstHashString: an unknown type is an error", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseGscAst("function f() {\n    a = #unknown_type\"str\";\n}\n") };
    CHECK(res.HasErrors());
}

TEST_CASE("AstAnimTree", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstAnimTree& tree{ As<AstAnimTree>(ParseExpression(res, "$generic")) };
    CHECK(tree.name == "generic");
}

TEST_CASE("AstAnimRef: with and without a tree", "[gsc][ast][nodes]") {
    AstParseResult res{};

    const AstAnimRef& simple{ As<AstAnimRef>(ParseExpression(res, "%anim")) };
    CHECK(simple.tree.empty());
    CHECK(simple.anim == "anim");

    const AstAnimRef& full{ As<AstAnimRef>(ParseExpression(res, "%tree::anim")) };
    CHECK(full.tree == "tree");
    CHECK(full.anim == "anim");
}

TEST_CASE("AstVector", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstVector& vec{ As<AstVector>(ParseExpression(res, "(1, a, 3.5)")) };
    CHECK(As<AstInteger>(vec.x).value == 1);
    CHECK(As<AstIdentifier>(vec.y).name == "a");
    CHECK(As<AstFloat>(vec.z).value == 3.5f);
}

TEST_CASE("AstArray: empty and nested", "[gsc][ast][nodes]") {
    AstParseResult res{};
    CHECK(As<AstArray>(ParseExpression(res, "[]")).items.empty());

    const AstArray& arr{ As<AstArray>(ParseExpression(res, "[[1], 2, ]")) };
    REQUIRE(arr.items.size() == 2);
    CHECK(As<AstArray>(arr.items[0].value).items.size() == 1);
    CHECK(As<AstInteger>(arr.items[1].value).value == 2);
}

TEST_CASE("AstStruct", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstStruct& str{ As<AstStruct>(ParseExpression(res, "{ #a: 1, b: 2 }")) };
    REQUIRE(str.items.size() == 2);
    CHECK(As<AstHashString>(str.items[0].key).typeChar == 's');
    CHECK(As<AstHashString>(str.items[0].key).value == "a");
    CHECK(As<AstInteger>(str.items[0].value).value == 1);
    CHECK(As<AstIdentifier>(str.items[1].key).name == "b");
    CHECK(As<AstInteger>(str.items[1].value).value == 2);
}

TEST_CASE("AstClassInit", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstClassInit& noArgs{ As<AstClassInit>(ParseExpression(res, "new myclass()")) };
    CHECK(noArgs.name == "myclass");
    CHECK(noArgs.args.empty());

    const AstClassInit& args{ As<AstClassInit>(ParseExpression(res, "new myclass(1, a)")) };
    REQUIRE(args.args.size() == 2);
    CHECK(As<AstInteger>(args.args[0]).value == 1);
    CHECK(As<AstIdentifier>(args.args[1]).name == "a");
}

TEST_CASE("AstFunctionRef: all the kinds", "[gsc][ast][nodes]") {
    AstParseResult res{};

    const AstFunctionRef& local{ As<AstFunctionRef>(ParseExpression(res, "&func")) };
    CHECK(local.kind == FUNCREF_LOCAL);
    CHECK(local.name == "func");

    const AstFunctionRef& nsp{ As<AstFunctionRef>(ParseExpression(res, "&mynsp::func")) };
    CHECK(nsp.kind == FUNCREF_NAMESPACE);
    CHECK(nsp.nsp == "mynsp");
    CHECK(nsp.name == "func");

    const AstFunctionRef& lazy{ As<AstFunctionRef>(ParseExpression(res, "@mynsp<scripts/path>::func")) };
    CHECK(lazy.kind == FUNCREF_LAZY);
    CHECK(lazy.nsp == "mynsp");
    CHECK(lazy.path == "scripts/path");
    CHECK(lazy.name == "func");
}

TEST_CASE("AstUnary", "[gsc][ast][nodes]") {
    AstParseResult res{};

    const AstUnary& boolNot{ As<AstUnary>(ParseExpression(res, "!a")) };
    CHECK(boolNot.op == "!");
    CHECK(As<AstIdentifier>(boolNot.operand).name == "a");

    const AstUnary& complement{ As<AstUnary>(ParseExpression(res, "~a")) };
    CHECK(complement.op == "~");
}

TEST_CASE("AstIncDec: prefix and decrement", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "++a;\n--b;\nc--;") };
    REQUIRE(body.stmts.size() == 3);

    const AstIncDec& preInc{ As<AstIncDec>(As<AstExprStmt>(body.stmts[0]).expr) };
    CHECK(preInc.increment);
    CHECK(preInc.prefix);
    CHECK(As<AstIdentifier>(preInc.target).name == "a");

    const AstIncDec& preDec{ As<AstIncDec>(As<AstExprStmt>(body.stmts[1]).expr) };
    CHECK_FALSE(preDec.increment);
    CHECK(preDec.prefix);

    const AstIncDec& postDec{ As<AstIncDec>(As<AstExprStmt>(body.stmts[2]).expr) };
    CHECK_FALSE(postDec.increment);
    CHECK_FALSE(postDec.prefix);
}

TEST_CASE("AstBinary: every operator", "[gsc][ast][nodes]") {
    for (AstBinaryOp op : magic_enum::enum_values<AstBinaryOp>()) {
        const std::string_view name{ magic_enum::enum_name(op) };
        INFO("operator " << name);
        REQUIRE_FALSE(name.empty());

        AstParseResult res{};
        const AstBinary& bin{ As<AstBinary>(ParseExpression(res, std::format("a {} b", name))) };
        CHECK(bin.op == op);
        CHECK(As<AstIdentifier>(bin.left).name == "a");
        CHECK(As<AstIdentifier>(bin.right).name == "b");
        CHECK(bin.ToString() == std::format("AstBinary({})", name));
    }
}

TEST_CASE("AstBinary: associativity and parentheses", "[gsc][ast][nodes]") {
    AstParseResult res{};

    // (a - b) - c
    const AstBinary& sub{ As<AstBinary>(ParseExpression(res, "a - b - c")) };
    CHECK(sub.op == BINOP_SUB);
    CHECK(As<AstBinary>(sub.left).op == BINOP_SUB);
    CHECK(As<AstIdentifier>(sub.right).name == "c");

    // (a + b) * c
    const AstBinary& mul{ As<AstBinary>(ParseExpression(res, "(a + b) * c")) };
    CHECK(mul.op == BINOP_MUL);
    CHECK(As<AstBinary>(mul.left).op == BINOP_ADD);
}

TEST_CASE("AstTernary", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstTernary& tern{ As<AstTernary>(ParseExpression(res, "a ? 1 : 2")) };
    CHECK(As<AstIdentifier>(tern.cond).name == "a");
    CHECK(As<AstInteger>(tern.onTrue).value == 1);
    CHECK(As<AstInteger>(tern.onFalse).value == 2);
}

TEST_CASE("AstAssign: compound operators", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "a += 1;\na -= 1;\na <<= 2;") };
    REQUIRE(body.stmts.size() == 3);

    const char* ops[]{ "+=", "-=", "<<=" };
    for (size_t i = 0; i < 3; i++) {
        const AstAssign& set{ As<AstAssign>(As<AstExprStmt>(body.stmts[i]).expr) };
        CHECK(set.op == ops[i]);
        CHECK(As<AstIdentifier>(set.target).name == "a");
    }
}

TEST_CASE("AstIs", "[gsc][ast][nodes]") {
    AstParseResult res{};

    const AstIs& undef{ As<AstIs>(ParseExpression(res, "a is not undefined")) };
    CHECK(As<AstIdentifier>(undef.value).name == "a");
    CHECK(undef.negate);
    CHECK(undef.typeName == "undefined");

    const AstIs& isTrue{ As<AstIs>(ParseExpression(res, "a is true")) };
    CHECK_FALSE(isTrue.negate);
    CHECK(isTrue.typeName == "true");
}

TEST_CASE("AstCall: modifiers, pointers and paths", "[gsc][ast][nodes]") {
    AstParseResult res{};

    SECTION("simple call") {
        const AstCall& call{ As<AstCall>(ParseExpression(res, "func(1)")) };
        CHECK_FALSE(call.self);
        CHECK(call.modifier == CALLMOD_NONE);
        CHECK(call.targetKind == CALLTARGET_NAME);
        CHECK(call.name == "func");
        CHECK(call.args.size() == 1);
    }
    SECTION("childthread with a caller") {
        const AstCall& call{ As<AstCall>(ParseExpression(res, "obj childthread func(1)")) };
        CHECK(As<AstIdentifier>(call.self).name == "obj");
        CHECK(call.modifier == CALLMOD_CHILDTHREAD);
        CHECK(call.name == "func");
    }
    SECTION("function pointer") {
        const AstCall& call{ As<AstCall>(ParseExpression(res, "[[ptr]](1)")) };
        CHECK(call.targetKind == CALLTARGET_POINTER);
        CHECK(As<AstIdentifier>(call.pointer).name == "ptr");
        CHECK(call.args.size() == 1);
    }
    SECTION("class pointer") {
        const AstCall& call{ As<AstCall>(ParseExpression(res, "[[ptr]]->method(2)")) };
        CHECK(call.targetKind == CALLTARGET_CLASS_POINTER);
        CHECK(As<AstIdentifier>(call.pointer).name == "ptr");
        CHECK(call.name == "method");
    }
    SECTION("script path") {
        const AstCall& call{ As<AstCall>(ParseExpression(res, "scripts/shared/util::func()")) };
        CHECK(call.targetKind == CALLTARGET_NAME);
        CHECK(call.nsp == "scripts/shared/util");
        CHECK(call.nspIsPath);
        CHECK(call.name == "func");
    }
}

TEST_CASE("AstMember: safe access, dynamic field and size", "[gsc][ast][nodes]") {
    AstParseResult res{};

    const AstMember& safe{ As<AstMember>(ParseExpression(res, "a?.b")) };
    CHECK(safe.safe);
    CHECK(safe.field == "b");
    CHECK(safe.ToString() == "AstMember(?.b)");

    const AstMember& dynamic{ As<AstMember>(ParseExpression(res, "a.(b)")) };
    CHECK_FALSE(dynamic.safe);
    CHECK(dynamic.field.empty());
    CHECK(As<AstIdentifier>(dynamic.fieldExpr).name == "b");

    const AstMember& size{ As<AstMember>(ParseExpression(res, "a.size")) };
    CHECK(size.field == "size");
}

TEST_CASE("AstIndex: nested", "[gsc][ast][nodes]") {
    AstParseResult res{};
    // (a[0])[1]
    const AstIndex& outer{ As<AstIndex>(ParseExpression(res, "a[0][1]")) };
    CHECK(As<AstInteger>(outer.index).value == 1);
    const AstIndex& inner{ As<AstIndex>(outer.object) };
    CHECK(As<AstIdentifier>(inner.object).name == "a");
    CHECK(As<AstInteger>(inner.index).value == 0);
}

/*
 * Syntax errors
 */

TEST_CASE("AstErrorExpr / AstErrorStatement: an error inside a function", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseGscAst("function f() {\n    a = ;\n    b = 1;\n}\n") };

    CHECK(res.syntaxErrors > 0);
    CHECK(res.HasErrors());
    REQUIRE(res.prog != nullptr);

    // the invalid part is an error node (an expression or a statement, depending on the parser recovery)
    CollectVisitor visitor{ Collect(*res.prog) };
    CHECK(visitor.Count(AST_ERROR_EXPR) + visitor.Count(AST_ERROR_STMT) >= 1);
}

TEST_CASE("AstBlock: missing closing brace", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseGscAst("function f() {\n    a = 1;\n") };

    CHECK(res.syntaxErrors > 0);
    REQUIRE(res.prog != nullptr);
    REQUIRE(res.prog->items.size() == 1);

    // the function and the statement before the error are kept
    const AstFunction& func{ As<AstFunction>(res.prog->items[0]) };
    REQUIRE(func.body != nullptr);
    REQUIRE(func.body->stmts.size() >= 1);
    CHECK(func.body->stmts[0]->Is<AstExprStmt>());

    CollectVisitor visitor{ Collect(*res.prog) };
    CHECK(visitor.Count(AST_ERROR_STMT) + visitor.Count(AST_ERROR_EXPR) >= 1);
}

TEST_CASE("AstErrorStatement: ToString", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseGscAst("#namespace;\nfunction ok() {}\n") };
    REQUIRE(res.prog != nullptr);
    REQUIRE(res.prog->items.size() == 2);
    CHECK(res.prog->items[0]->ToString().starts_with("AstErrorStatement("));
}

/*
 * Visitors
 */

TEST_CASE("Visitor: VisitChildren walks in the source order", "[gsc][ast][visitor]") {
    AstParseResult res{};
    const AstBlock& body{ ParseStatements(res, "value = a + b * 2;") };
    REQUIRE(body.stmts.size() == 1);

    CollectVisitor visitor{ Collect(*body.stmts[0]) };

    const std::vector<std::string> expected{
        "AstExprStmt",      "AstAssign(=)", "AstIdentifier(value)", "AstBinary(+)",
        "AstIdentifier(a)", "AstBinary(*)", "AstIdentifier(b)",     "AstInteger(2)",
    };
    CHECK(visitor.nodes == expected);
}

TEST_CASE("Visitor: Visit dispatches to the visitor function of the node class", "[gsc][ast][visitor]") {
    struct IdentifierVisitor : AbstractAstNodeVisitor {
        std::vector<std::string> names{};
        void Visit(AstIdentifier& node) override { names.push_back(node.name); }
    };

    AstParseResult res{};
    const AstExpr& expr{ ParseExpression(res, "a + b") };
    const AstBinary& bin{ As<AstBinary>(expr) };

    IdentifierVisitor visitor{};

    // the visitor has no function for the AstBinary: nothing is called (and the children aren't visited)
    const_cast<AstBinary&>(bin).Visit(visitor);
    CHECK(visitor.names.empty());

    // visiting the children calls the function of the AstIdentifier
    const_cast<AstBinary&>(bin).VisitChildren(visitor);
    REQUIRE(visitor.names.size() == 2);
    CHECK(visitor.names[0] == "a");
    CHECK(visitor.names[1] == "b");
}

TEST_CASE("Visitor: a recursive visitor reaches every kind of node", "[gsc][ast][visitor]") {
    AstParseResult res{ ParseOk(R"(
#namespace test;
#constexpr CONST = 1;

class cls {
    var a = 1;
    function method(x = 2) { return x; }
}

function private foo(a, b = [1, 2]) {
    if (a) {
        switch (a) {
            case 1:
                b = { #k: (1, 2, 3) };
                break;
            default:
                foo(a ? "x" : &"y");
        }
    } else {
        foreach (k, v in b) {
            b[k] = v?.x;
        }
    }
}
)") };

    CollectVisitor visitor{ Collect(*res.prog) };

    CHECK(visitor.Count(AST_PROG) == 1);
    CHECK(visitor.Count(AST_NAMESPACE) == 1);
    CHECK(visitor.Count(AST_CONSTEXPR) == 1);
    CHECK(visitor.Count(AST_CLASS_DEF) == 1);
    // method + foo
    CHECK(visitor.Count(AST_FUNCTION) == 2);
    CHECK(visitor.Count(AST_IF) == 1);
    CHECK(visitor.Count(AST_SWITCH) == 1);
    CHECK(visitor.Count(AST_FOREACH) == 1);
    CHECK(visitor.Count(AST_STRUCT) == 1);
    CHECK(visitor.Count(AST_VECTOR) == 1);
    CHECK(visitor.Count(AST_ARRAY) == 1);
    CHECK(visitor.Count(AST_TERNARY) == 1);
    CHECK(visitor.Count(AST_ISTRING) == 1);
    CHECK(visitor.Count(AST_MEMBER) == 1);
    CHECK(visitor.Count(AST_INDEX) == 1);
    CHECK(visitor.Count(AST_CALL) == 1);
    CHECK(visitor.Count(AST_OPERATOR) == 2);
    CHECK(visitor.Count(AST_ERROR_EXPR) == 0);
    CHECK(visitor.Count(AST_ERROR_STMT) == 0);
}

TEST_CASE("Location: operator< orders by start then by end", "[gsc][ast]") {
    Location a{ 1, 5, 1, 8 };
    Location sameStartLongerEnd{ 1, 5, 2, 0 };
    Location laterColumn{ 1, 6, 1, 7 };
    Location laterLine{ 2, 0, 2, 1 };

    CHECK(a < sameStartLongerEnd);
    CHECK(sameStartLongerEnd < laterColumn);
    CHECK(laterColumn < laterLine);
    CHECK(a < laterLine);
    CHECK_FALSE(laterLine < a);
    CHECK_FALSE(a < a);
}

TEST_CASE("AstStaticAssert", "[gsc][ast][nodes]") {
    AstParseResult res{ ParseOk("#static_assert(1 == 1);\n#static_assert(2 > 1, \"a message\");\n") };
    REQUIRE(res.prog->items.size() == 2);

    const AstStaticAssert& plain{ As<AstStaticAssert>(res.prog->items[0]) };
    CHECK(plain.message.empty());
    CHECK(plain.ToString() == "AstStaticAssert");
    CHECK(As<AstBinary>(plain.condition).op == BINOP_EQ);

    const AstStaticAssert& withMessage{ As<AstStaticAssert>(res.prog->items[1]) };
    CHECK(withMessage.message == "a message");
    CHECK(withMessage.messageLoc.line == 2);
    CHECK(withMessage.ToString() == "AstStaticAssert(\"a message\")");
    CHECK(As<AstBinary>(withMessage.condition).op == BINOP_GT);

    // the children are the condition
    CollectVisitor collect{ Collect(withMessage) };
    CHECK(collect.Count(AST_BINARY) == 1);
    CHECK(collect.Count(AST_INTEGER) == 2);
}

TEST_CASE("AstConstEval", "[gsc][ast][nodes]") {
    AstParseResult res{};
    const AstConstEval& eval{ As<AstConstEval>(ParseExpression(res, "constexpr(1 + 2)")) };
    CHECK(eval.ToString() == "AstConstEval");
    CHECK(As<AstBinary>(eval.value).op == BINOP_ADD);

    // the children are the value
    CollectVisitor collect{ Collect(eval) };
    CHECK(collect.Count(AST_BINARY) == 1);
    CHECK(collect.Count(AST_INTEGER) == 2);

    // in a condition
    const AstBlock& body{ ParseStatements(res, "    if (constexpr(A == 2)) {\n    }") };
    const AstIf& cond{ As<AstIf>(body.stmts[0]) };
    CHECK(cond.cond->Is<AstConstEval>());
}
