#include <includes.hpp>

#include <map>
#include <set>

#include <catch2/catch_test_macros.hpp>
#include <core/preprocessor.hpp>
#include <hashutils.hpp>
#include <tests/gsc/gsc_ast_test_utils.hpp>
#include <tests/test_utils.hpp>
#include <tools/gsc/gsc_compiler.hpp>
#include <tools/gsc/gsc_decompiler.hpp>
#include <gsc/gsc_acts_debug.hpp>
#include <utils/utils.hpp>

using namespace gsc_ast_test;

/*
 * Round trip tests: a script is compiled (AST compiler, without the optimizer so the bytecode stays close to the
 * source), the compiled script is decompiled and the decompiled source is parsed to an AST, this AST is compared with
 * the AST of the original script. The functions should be the same (names, statements and expressions).
 *
 * The scripts are tested for the games bo3, bo4, cw, mwiii, bo6 and bo7. The syntax isn't the same for all of them,
 * each case declares the features it needs (childthread, foreach, ...) and is skipped for the games without them.
 *
 * The switches aren't tested, they are compiled with ifs. The increments used as values (x = a++) are decompiled in
 * 2 statements, they are only tested in the known issues.
 *
 * The names of the original script are registered in the hash store so the decompiler is able to give them back.
 * The names should be lower case (the hashes ignore the case).
 *
 * The whole scripts are in test/gsc-compiler/roundtrip, the other cases are in the tables of this file.
 */

namespace {
    using namespace tool::gsc;

    /*
     * Syntax features that aren't available in all the games
     */
    enum Feature : uint32_t {
        F_NONE = 0,
        F_FOREACH = 1 << 0,
        F_ARRAY_LITERAL = 1 << 1,
        F_STRUCT_LITERAL = 1 << 2,
        F_CHILDTHREAD = 1 << 3,
        F_BUILTIN_CALL = 1 << 4,
        F_CLASS = 1 << 5,
        F_COALESCE = 1 << 6,
        F_SAFE_ACCESS = 1 << 7,
        F_HASH_STRING = 1 << 8,
        F_LAZY_LINK = 1 << 9,
        F_ANIM = 1 << 10,
        F_IS = 1 << 11,
        F_DETOUR = 1 << 12,
        F_EVENT_HANDLER = 1 << 13,
        F_FLAT_ARGS = 1 << 14,
        F_LAMBDA = 1 << 15,
        F_ISTRING = 1 << 16,
        F_POINTER_CALL = 1 << 17,
        F_CLASS_POINTER_CALL = 1 << 18,
        F_STRICT_EQUALS = 1 << 19,
        F_DEFAULT_PARAMS = 1 << 20,
        F_VARARG = 1 << 21,
        F_AUTOEXEC = 1 << 22,
        F_NOP = 1 << 23,
        F_BIT_XOR = 1 << 24,
        F_PATH_CALL = 1 << 25,
        F_LONG_INT = 1 << 26,
        F_DYNAMIC_MEMBER = 1 << 27,
        F_FUNC_REF = 1 << 28,
        F_STRUCT_NAMES = 1 << 29,
        F_ANIM_REF = 1 << 30,
    };

    struct VmCase {
        const char* name;
        opcode::VMId vm;
        opcode::Platform platform;
        // the script can't have the string header (GetStringHeader calls)
        bool noStringHeader;
        uint32_t features;
    };

    constexpr uint32_t F_ALL{ 0xFFFFFFFF };

    const VmCase VMS[]{
        { "bo3",
          opcode::VMI_T7_1C,
          opcode::PLATFORM_PC,
          false,
          F_ALL & ~(F_FOREACH | F_ARRAY_LITERAL | F_STRUCT_LITERAL | F_CHILDTHREAD | F_BUILTIN_CALL | F_PATH_CALL |
                    F_LONG_INT | F_DYNAMIC_MEMBER | F_LAZY_LINK | F_EVENT_HANDLER | F_LAMBDA) },
        { "bo4",
          opcode::VMI_T8_36,
          opcode::PLATFORM_PC,
          false,
          F_ALL & ~(F_BUILTIN_CALL | F_ISTRING | F_PATH_CALL | F_ANIM_REF) },
        { "cw",
          opcode::VMI_T9_38,
          opcode::PLATFORM_PC,
          true,
          F_ALL & ~(F_BUILTIN_CALL | F_ISTRING | F_PATH_CALL | F_ANIM_REF) },
        { "mwiii",
          opcode::VMI_JUP_8B,
          opcode::PLATFORM_PC,
          true,
          F_ALL & ~(F_STRICT_EQUALS | F_CLASS | F_CLASS_POINTER_CALL | F_EVENT_HANDLER | F_VARARG | F_LAZY_LINK |
                    F_DYNAMIC_MEMBER | F_LAMBDA | F_NOP | F_COALESCE | F_SAFE_ACCESS | F_STRUCT_NAMES) },
        { "bo6",
          opcode::VMI_T10_14,
          opcode::PLATFORM_BO6,
          true,
          F_ALL & ~(F_STRICT_EQUALS | F_CLASS | F_CLASS_POINTER_CALL | F_LAZY_LINK | F_DYNAMIC_MEMBER | F_LAMBDA |
                    F_NOP | F_ANIM | F_ANIM_REF | F_FOREACH | F_SAFE_ACCESS | F_PATH_CALL | F_STRUCT_NAMES) },
        { "bo7",
          opcode::VMI_SAT_1A,
          opcode::PLATFORM_BO7,
          true,
          F_ALL &
              ~(F_STRICT_EQUALS | F_BIT_XOR | F_CLASS | F_CLASS_POINTER_CALL | F_LAZY_LINK | F_DYNAMIC_MEMBER |
                F_LAMBDA | F_NOP | F_ANIM | F_ANIM_REF | F_FOREACH | F_SAFE_ACCESS | F_PATH_CALL | F_STRUCT_NAMES) },
    };

    std::filesystem::path FindScriptsDir() {
        std::filesystem::path dir{ std::filesystem::path{ __FILE__ }.parent_path() };
        for (int i = 0; i < 8 && dir.has_parent_path(); i++) {
            std::error_code error{};
            if (std::filesystem::is_directory(dir / "test" / "gsc-compiler" / "roundtrip", error)) {
                return dir / "test" / "gsc-compiler" / "roundtrip";
            }
            dir = dir.parent_path();
        }
        return {};
    }

    // compile a script with the AST compiler
    std::vector<byte> Compile(const std::filesystem::path& file, const VmCase& vm, std::vector<byte>& dbgData) {
        compiler::CompilerConfig config{};
        config.vm = vm.vm;
        config.platform = vm.platform;
        config.name = "roundtrip";
        config.useAstCompiler = true;
        config.noDefaultChecksum = true;
        config.noOptimizer = true;
        config.noStringHeader = vm.noStringHeader;
        config.dbgoutput = &dbgData;
        config.computeDevOption = true;
        std::vector<byte> data{};
        compiler::CompileGsc(file, data, config);
        return data;
    }

    // decompile a compiled script
    std::string Decompile(const std::vector<byte>& data, std::vector<byte>& dbgData, const VmCase& vm) {
        // the decompiler reads the buffer with an alignment
        std::vector<uint64_t> aligned((data.size() + 7) / 8 + 1);
        std::memcpy(aligned.data(), data.data(), data.size());

        std::string out{};
        GscDecompilerGlobalContext gdctx{};
        gdctx.noDump = true;
        gdctx.opt.m_noLogs = true;
        gdctx.opt.m_dcomp = true;
        gdctx.opt.m_vm = vm.vm;
        gdctx.opt.m_platform = vm.platform;
        gdctx.opt.WriteAsmFunction = [](const char* str, size_t len, void* ud) {
            static_cast<std::string*>(ud)->append(str, len);
        };
        gdctx.opt.udWriteAsmFunction = &out;

        int res{ DecompileGsc(
            (byte*)aligned.data(),
            data.size(),
            "roundtrip.gscc",
            gdctx,
            dbgData.empty() ? nullptr : dbgData.data(),
            dbgData.size()
        ) };
        REQUIRE(res == tool::OK);
        return out;
    }

    /*
     * Dump of a node and its children, without the locations. Some differences are expected and are normalized:
     * - the booleans are compiled to integers
     * - the infinite loops are the same in the bytecode (while (1) and for (;;))
     * - the strings of the dev blocks are removed by the compiler
     * - ++a and a++ are the same when the value isn't used
     */
    class StructureDump : public AbstractAstNodeVisitor {
        std::vector<std::string>& m_out;
        size_t m_depth{};
        size_t m_devBlocks{};
        size_t m_statementDepth{ SIZE_MAX };

      public:
        StructureDump(std::vector<std::string>& out) : m_out(out) {}

        // the booleans are compiled to integers
        void Visit(AstBool& node) override {
            m_out.push_back(std::string(m_depth, ' ') + std::format("astinteger({})", node.value ? 1 : 0));
        }

        void Visit(AstString& node) override {
            if (m_devBlocks) {
                m_out.push_back(std::string(m_depth, ' ') + "aststring(\"<dev string>\")");
                return;
            }
            Visit((AstNode&)node);
        }

        void Visit(AstDevBlock& node) override {
            m_devBlocks++;
            Visit((AstNode&)node);
            m_devBlocks--;
        }

        void Visit(AstWhile& node) override {
            AstInteger* cond{ node.cond ? node.cond->As<AstInteger>() : nullptr };
            if (cond && cond->value == 1) {
                VisitLoop(node.body.get());
                return;
            }
            Visit((AstNode&)node);
        }

        void Visit(AstFor& node) override {
            if (!node.init && !node.cond && !node.step) {
                VisitLoop(node.body.get());
                return;
            }
            Visit((AstNode&)node);
        }

        void Visit(AstExprStmt& node) override {
            size_t previous{ m_statementDepth };
            m_statementDepth = m_depth + 1;
            Visit((AstNode&)node);
            m_statementDepth = previous;
        }

        void Visit(AstIncDec& node) override {
            if (m_depth == m_statementDepth) {
                m_out.push_back(std::string(m_depth, ' ') + (node.increment ? "astincdec(++)" : "astincdec(--)"));
                m_depth++;
                node.VisitChildren(*this);
                m_depth--;
                return;
            }
            Visit((AstNode&)node);
        }

        void Visit(AstNode& node) override {
            std::string line{ std::string(m_depth, ' ') + node.ToString() };
            for (char& c : line) {
                c = (char)std::tolower((unsigned char)c);
            }
            m_out.push_back(std::move(line));
            m_depth++;
            node.VisitChildren(*this);
            m_depth--;
        }

      private:
        void VisitLoop(AstStatement* body) {
            m_out.push_back(std::string(m_depth, ' ') + "astloop");
            if (body) {
                m_depth++;
                body->Visit(*this);
                m_depth--;
            }
        }
    };

    std::string Lower(std::string str) {
        for (char& c : str) {
            c = (char)std::tolower((unsigned char)c);
        }
        return str;
    }

    using FunctionDump = std::pair<std::string, std::vector<std::string>>;

    // dump of the functions of a script (name -> lines)
    std::vector<FunctionDump> DumpFunctions(AstProg& prog) {
        std::vector<FunctionDump> res{};
        for (NodePtr& item : prog.items) {
            AstFunction* func{ item ? item->As<AstFunction>() : nullptr };
            if (!func) {
                continue;
            }
            // the compiler adds a return at the end of the functions, the decompiler doesn't show it
            if (func->body && !func->body->stmts.empty()) {
                AstOperator* last{ func->body->stmts.back()->As<AstOperator>() };
                if (last && last->op == OPERATOR_RETURN && !last->value) {
                    func->body->stmts.pop_back();
                }
            }

            std::vector<std::string> lines{};
            StructureDump dump{ lines };
            func->Visit(dump);
            res.emplace_back(func->name, std::move(lines));
        }
        return res;
    }

    // describe the first difference of 2 dumps
    std::string Diff(const std::vector<std::string>& expected, const std::vector<std::string>& actual) {
        size_t i{};
        while (i < expected.size() && i < actual.size() && expected[i] == actual[i]) {
            i++;
        }
        std::string res{ std::format("first difference at line {}\n", i) };
        for (size_t j = i > 3 ? i - 3 : 0; j < i + 4; j++) {
            std::string exp{ j < expected.size() ? expected[j] : "<end>" };
            std::string act{ j < actual.size() ? actual[j] : "<end>" };
            res += std::format("{} {:3} original:   {}\n", exp == act ? " " : "!", j, exp);
            if (exp != act) {
                res += std::format("      {:3} decompiled: {}\n", j, act);
            }
        }
        return res;
    }

    /*
     * Round trip of a script
     * @param file script file
     * @param vm game
     * @return true if the functions are the same
     */
    bool RoundTrip(const std::filesystem::path& file, const VmCase& vm) {
        std::string source{};
        REQUIRE(utils::ReadFile(file, source));

        // the original AST, preprocessed like the compiler does
        core::preprocessor::PreProcessorOption popt{};
        popt.cwd = file.parent_path();
        popt.ApplyPreProcessor(source, [](core::logs::loglevel, size_t, const std::string&) {});
        AstParseResult original{ ParseOk(source) };

        std::vector<byte> dbgData{};
        std::vector<byte> data{ Compile(file, vm, dbgData) };
        // the magic of the script is the id of the vm
        REQUIRE(data.size() >= sizeof(uint64_t));
        uint64_t magic{};
        std::memcpy(&magic, data.data(), sizeof(magic));
        REQUIRE(magic == (uint64_t)vm.vm);
        // the magic of the debug data
        REQUIRE(dbgData.size() >= sizeof(uint64_t));
        uint64_t dbgMagic{};
        std::memcpy(&dbgMagic, dbgData.data(), sizeof(dbgMagic));
        REQUIRE(dbgMagic == shared::gsc::acts_debug::MAGIC);
        std::string decompiled{ Decompile(data, dbgData, vm) };
        INFO("decompiled script:\n" << decompiled);
        REQUIRE(!decompiled.empty());

        core::preprocessor::PreProcessorOption popt2{};
        popt2.ApplyPreProcessor(decompiled, [](core::logs::loglevel, size_t, const std::string&) {});
        AstParseResult roundTrip{ ParseOk(decompiled) };

        std::vector<FunctionDump> expected{ DumpFunctions(*original.prog) };
        std::vector<FunctionDump> actual{ DumpFunctions(*roundTrip.prog) };

        // the order of the functions isn't kept by all the vms, they are matched with their names
        bool same{ true };
        CHECK(expected.size() == actual.size());
        for (const FunctionDump& func : expected) {
            INFO("function " << func.first);
            std::vector<FunctionDump>::const_iterator it{ std::find_if(
                actual.begin(),
                actual.end(),
                [&func](const FunctionDump& other) { return Lower(other.first) == Lower(func.first); }
            ) };
            if (it == actual.end()) {
                same = false;
                FAIL_CHECK("function not found in the decompiled script");
                continue;
            }
            if (func.second != it->second) {
                same = false;
                FAIL_CHECK(Diff(func.second, it->second));
            }
        }
        return same && expected.size() == actual.size();
    }

    std::vector<std::filesystem::path> ListScripts(const std::filesystem::path& dir) {
        std::vector<std::filesystem::path> files{};
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".gsc") {
                files.push_back(entry.path());
            }
        }
        std::sort(files.begin(), files.end());
        return files;
    }

    /*
     * A case of the tables: the statements of a function test(a, b, c, d) or a whole script
     */
    struct SnippetCase {
        const char* name;
        // statements, or the whole script if whole is true
        const char* source;
        uint32_t needs{};
        bool whole{};
    };

    // the cases with a known difference between the original and the decompiled script (design of the decompiler)
    const std::set<std::string, std::less<>> KNOWN_ISSUES{
        // the decompiler can't print the script path of the namespaces
        "call path",
        "method path",
        "thread path",
        "thread object path",
        // the lazy link isn't decompiled to a valid script
        "function ref lazy",
        // the arguments of the notify are decompiled as an array
        "notify args",
        // the decompiler rebuilds the structures: early returns, loops, no braces, scope of the statements...
        "block",
        "block nested",
        "blocks",
        "dev block call",
        "for assign step",
        "for no init",
        "for no step",
        "foreach key",
        "if else no block",
        "if else return",
        "if nested else",
        "if no block",
        "mixed",
        "while no block",
        "while true",
        // the order of the elements of the arrays/structs isn't kept
        "array call",
        "array expressions",
        "array index",
        "array keys",
        "array mixed keys",
        "array nested",
        "array string keys",
        "array values",
        "array variables",
        "struct array",
        "struct expressions",
        "struct fields",
        "struct values",
        "struct nested",
        // the hash strings aren't resolved
        "hash string",
        // the decompiler groups/replaces some operators and calls
        "assign chain",
        "coalesce",
        "is function",
        "is not undefined",
        "is true",
        "is undefined",
        "member safe",
        "member safe chain",
        "priority bit or",
        "priority compare",
        "priority equals",
        "priority mod mult",
        "priority shifts",
        "priority strings",
        // the default params and the lambdas are decompiled with another shape
        "function default params",
        "lambda",
    };

    // run the cases for all the games having the features, known: run only the cases with a known issue
    void RunSnippets(const SnippetCase* cases, size_t count, bool known = false) {
        for (const VmCase& vm : VMS) {
            for (size_t i = 0; i < count; i++) {
                const SnippetCase& snippet{ cases[i] };
                if (KNOWN_ISSUES.contains(std::string_view{ snippet.name }) != known) {
                    continue;
                }
                if ((snippet.needs & vm.features) != snippet.needs) {
                    continue;
                }
                DYNAMIC_SECTION(vm.name << ": " << snippet.name) {
                    std::string source{ snippet.whole ? std::string{ snippet.source }
                                                      : std::format(
                                                            "#namespace roundtrip;\n\nfunction test(a, b, c, d) "
                                                            "{{\n{}\n{}}}\n\nfunction func() {{}}\n",
                                                            snippet.source,
                                                            std::string_view{ snippet.source }.find("return") ==
                                                                    std::string_view::npos
                                                                ? "    end_marker = 0;\n"
                                                                : ""
                                                        ) };
                    acts_test::TempDir tmp{ "roundtrip" };
                    std::filesystem::path file{ tmp.Write("roundtrip.gsc", source) };
                    INFO("source:\n" << source);
                    CHECK(RoundTrip(file, vm));
                }
            }
        }
    }

#define RUN_SNIPPETS(table) RunSnippets(table, sizeof(table) / sizeof(table[0]))
#define RUN_KNOWN_SNIPPETS(table) RunSnippets(table, sizeof(table) / sizeof(table[0]), true)

    /*
     * Calls
     */
    const SnippetCase CALL_CASES[]{
        // plain calls
        { "call", "func();" },
        { "call args", "func(a, b, c);" },
        { "call nested", "func(a, other(b), another(c, d));" },
        { "call value", "x = func(a);" },
        { "call namespace", "nsp::func(a);" },
        { "call path", "scripts/shared/util::func(a, b);", F_PATH_CALL },
        { "call return", "return func(a);" },
        { "call condition", "if (func(a)) { wait 1; }" },
        { "call isdefined", "x = isdefined(a);" },
        // thread
        { "thread", "thread func();" },
        { "thread args", "thread func(a, b);" },
        { "thread namespace", "thread nsp::func(a);" },
        { "thread path", "thread scripts/shared/util::func(a);", F_PATH_CALL },
        { "thread self", "self thread func(a);" },
        { "thread object", "a thread func(b, c);" },
        { "thread field", "a.b thread func(c);" },
        { "thread index", "a[0] thread func(c);" },
        { "thread object namespace", "a thread nsp::func(b);" },
        { "thread object path", "a thread scripts/shared/util::func(b);", F_PATH_CALL },
        { "thread value", "x = a thread func(b);" },
        { "thread level", "level thread func(a);" },
        // childthread
        { "childthread", "childthread func();", F_CHILDTHREAD },
        { "childthread args", "childthread func(a, b);", F_CHILDTHREAD },
        { "childthread object", "a childthread func(b, c);", F_CHILDTHREAD },
        { "childthread self", "self childthread func(a);", F_CHILDTHREAD },
        { "childthread namespace", "a childthread nsp::func(b);", F_CHILDTHREAD },
        { "childthread field", "a.b childthread func(c);", F_CHILDTHREAD },
        // builtin
        { "builtin pointer", "builtin [[a]]();", F_BUILTIN_CALL | F_POINTER_CALL },
        { "builtin pointer args", "builtin [[a]](b, c);", F_BUILTIN_CALL | F_POINTER_CALL },
        { "builtin pointer object", "a builtin [[b]](c);", F_BUILTIN_CALL | F_POINTER_CALL },
        // method (object call)
        { "method", "a func();" },
        { "method args", "a func(b, c);" },
        { "method self", "self func(a);" },
        { "method level", "level func(a, b);" },
        { "method field", "a.b func(c);" },
        { "method fields", "a.b.c func(d);" },
        { "method index", "a[0] func(b);" },
        { "method call object", "func(a) other(b);" },
        { "method namespace", "a nsp::func(b);" },
        { "method path", "a scripts/shared/util::func(b);", F_PATH_CALL },
        { "method value", "x = a func(b);" },
        { "method chain", "a func(b) other(c);" },
        { "method chain 3", "a func(b) other(c) another(d);" },
        { "method result field", "x = a func(b).field;" },
        { "method result index", "x = a func(b)[0];" },
        { "method return", "return a func(b);" },
        { "method condition", "if (a func(b)) { wait 1; }" },
        { "method argument", "func(a other(b));" },
        { "method vector object", "(a, b, c) func(d);" },
        // pointers
        { "pointer", "[[a]]();", F_POINTER_CALL },
        { "pointer args", "[[a]](b, c);", F_POINTER_CALL },
        { "pointer value", "x = [[a]](b);", F_POINTER_CALL },
        { "pointer field", "[[a.b]](c);", F_POINTER_CALL },
        { "pointer index", "[[a[0]]](b);", F_POINTER_CALL },
        { "pointer object", "a [[b]](c);", F_POINTER_CALL },
        { "pointer self", "self [[a]](b);", F_POINTER_CALL },
        { "pointer thread", "thread [[a]](b);", F_POINTER_CALL },
        { "pointer object thread", "a thread [[b]](c);", F_POINTER_CALL },
        { "pointer self thread", "self thread [[a]](b);", F_POINTER_CALL },
        { "pointer childthread", "a childthread [[b]](c);", F_POINTER_CALL | F_CHILDTHREAD },
        { "pointer call", "[[func(a)]](b);", F_POINTER_CALL },
        { "pointer return", "return [[a]](b);", F_POINTER_CALL },
        { "pointer ref", "x = &func; [[x]](a);", F_POINTER_CALL },
        // class pointers
        { "class pointer", "[[a]]->func();", F_CLASS_POINTER_CALL },
        { "class pointer args", "[[a]]->func(b, c);", F_CLASS_POINTER_CALL },
        { "class pointer value", "x = [[a]]->func(b);", F_CLASS_POINTER_CALL },
        { "class pointer thread", "thread [[a]]->func(b);", F_CLASS_POINTER_CALL },
        { "class pointer childthread", "childthread [[a]]->func(b);", F_CLASS_POINTER_CALL | F_CHILDTHREAD },
        { "class pointer field", "[[a.b]]->func(c);", F_CLASS_POINTER_CALL },
        { "class pointer return", "return [[a]]->func(b);", F_CLASS_POINTER_CALL },
        // function references
        { "function ref", "x = &func;", F_FUNC_REF },
        { "function ref namespace", "x = &nsp::func;", F_FUNC_REF },
        { "function ref pass", "func(&func, &nsp::func);", F_FUNC_REF },
        { "function ref lazy", "x = @nsp<scripts/shared/util>::func;", F_LAZY_LINK },
        // calls with the events
        { "notify", "a notify(\"event\");" },
        { "notify args", "a notify(\"event\", b, c);" },
        { "endon", "a endon(\"event\");" },
        { "waittill", "a waittill(\"event\");" },
        { "waittillmatch", "a waittillmatch(\"event\", b);" },
    };
} // namespace

TEST_CASE("roundtrip: calls", "[gsc][roundtrip][roundtrip-calls]") { RUN_SNIPPETS(CALL_CASES); }

namespace {
    /*
     * Operators
     */
    const SnippetCase OPERATOR_CASES[]{
        // binary operators
        { "plus", "x = a + b;" },
        { "minus", "x = a - b;" },
        { "multiply", "x = a * b;" },
        { "divide", "x = a / b;" },
        { "modulus", "x = a % b;" },
        { "bit or", "x = a | b;" },
        { "bit and", "x = a & b;" },
        { "bit xor", "x = a ^ b;", F_BIT_XOR },
        { "shift left", "x = a << b;" },
        { "shift right", "x = a >> b;" },
        { "equals", "x = a == b;" },
        { "not equals", "x = a != b;" },
        { "strict equals", "x = a === b;", F_STRICT_EQUALS },
        { "strict not equals", "x = a !== b;", F_STRICT_EQUALS },
        { "less", "x = a < b;" },
        { "less equals", "x = a <= b;" },
        { "greater", "x = a > b;" },
        { "greater equals", "x = a >= b;" },
        { "bool and", "x = a && b;" },
        { "bool or", "x = a || b;" },
        { "coalesce", "x = a ?? b;", F_COALESCE },
        // unary operators
        { "bool not", "x = !a;" },
        { "bit not", "x = ~a;" },
        { "not call", "x = !func(a);" },
        { "not field", "x = !a.b;" },
        { "not parenthesis", "x = !(a && b);" },
        // assignments
        { "assign", "a = b;" },
        { "assign field", "a.b = c;" },
        { "assign index", "a[b] = c;" },
        { "assign index const", "a[0] = c;" },
        { "assign nested", "a.b[c].d = d;" },
        { "assign level", "level.x = a;" },
        { "assign self", "self.x = a;" },
        { "assign chain", "a = b = c;" },
        { "plus assign", "a += b;" },
        { "minus assign", "a -= b;" },
        { "multiply assign", "a *= b;" },
        { "divide assign", "a /= b;" },
        { "modulus assign", "a %= b;" },
        { "or assign", "a |= b;" },
        { "and assign", "a &= b;" },
        { "xor assign", "a ^= b;", F_BIT_XOR },
        { "shift left assign", "a <<= b;" },
        { "shift right assign", "a >>= b;" },
        { "plus assign field", "a.b += c;" },
        { "plus assign index", "a[b] += c;" },
        { "minus assign nested", "a.b[c] -= d;" },
        { "plus assign expression", "a += b * c;" },
        // increments (statements)
        { "increment", "a++;" },
        { "decrement", "a--;" },
        { "pre increment", "++a;" },
        { "pre decrement", "--a;" },
        { "increment field", "a.b++;" },
        { "decrement field", "a.b--;" },
        { "increment index", "a[b]++;" },
        { "decrement index", "a[0]--;" },
        { "increment nested", "a.b[c].d++;" },
        // ternary
        { "ternary", "x = a ? b : c;" },
        { "ternary nested true", "x = a ? (b ? 1 : 2) : 3;" },
        { "ternary nested false", "x = a ? 1 : b ? 2 : 3;" },
        { "ternary condition", "x = (a > b) ? a : b;" },
        { "ternary call", "x = a ? func(b) : func(c);" },
        { "ternary argument", "func(a ? b : c);" },
        // priorities
        { "priority mult plus", "x = a + b * c;" },
        { "priority plus mult", "x = (a + b) * c;" },
        { "priority minus right", "x = a - (b - c);" },
        { "priority minus left", "x = a - b - c;" },
        { "priority minus plus", "x = a - (b + c);" },
        { "priority divide right", "x = a / (b * c);" },
        { "priority divide chain", "x = a / b / c;" },
        { "priority mod mult", "x = a * (b % c);" },
        { "priority shifts", "x = a << (b << c);" },
        { "priority compare", "x = a < (b < c);" },
        { "priority equals", "x = a == (b == c);" },
        { "priority bit or", "x = a | (b | c);" },
        { "priority bit and or", "x = (a | b) & c;" },
        { "priority bool", "x = (a || b) && c;" },
        { "priority bool 2", "x = a || (b && c);" },
        { "priority bool chain", "x = a && b && c;" },
        { "priority bool or chain", "x = a || b || c;" },
        { "priority compare bool", "x = a > b && c < d;" },
        { "priority not compare", "x = !(a > b);" },
        { "priority plus compare", "x = a + b > c - d;" },
        { "priority bit compare", "x = (a & b) == c;" },
        { "priority bit shifts plus", "x = (a << b) + c;" },
        { "priority plus shifts", "x = a << (b + c);" },
        { "priority strings", "x = a + (b + c);" },
        // member accesses and indexes
        { "member", "x = a.b;" },
        { "member chain", "x = a.b.c.d;" },
        { "member size", "x = a.size;" },
        { "member call", "x = func(a).b;" },
        { "index", "x = a[b];" },
        { "index const", "x = a[0];" },
        { "index string", "x = a[\"key\"];" },
        { "index nested", "x = a[b][c];" },
        { "index expression", "x = a[b + 1];" },
        { "index field", "x = a.b[c].d;" },
        { "index call", "x = func(a)[b];" },
        { "member level", "x = level.a.b;" },
        { "member self", "x = self.a;" },
        { "member dynamic", "x = a.(b);", F_DYNAMIC_MEMBER },
        { "member dynamic assign", "a.(b) = c;", F_DYNAMIC_MEMBER },
        { "member safe", "x = a?.b;", F_SAFE_ACCESS },
        { "member safe chain", "x = a?.b?.c;", F_SAFE_ACCESS },
        // is
        { "is undefined", "x = a is undefined;", F_IS },
        { "is not undefined", "x = a is not undefined;", F_IS },
        { "is true", "x = a is true;", F_IS },
        { "is function", "x = a is function;", F_IS },
        // isdefined
        { "isdefined", "x = isdefined(a);" },
        { "not isdefined", "x = !isdefined(a);" },
        { "isdefined field", "x = isdefined(a.b);" },
        { "isdefined and", "x = isdefined(a) && isdefined(b);" },
        { "isdefined or not", "x = !isdefined(a) || !isdefined(b);" },
        { "undefined equals", "x = a == undefined;" },
        { "undefined not equals", "x = a != undefined;" },
    };
} // namespace

TEST_CASE("roundtrip: operators", "[gsc][roundtrip][roundtrip-operators]") { RUN_SNIPPETS(OPERATOR_CASES); }

namespace {
    /*
     * Control statements
     */
    const SnippetCase CONTROL_CASES[]{
        // if
        { "if", "if (a) { wait 1; }" },
        { "if call", "if (func(a)) { wait 1; }" },
        { "if not", "if (!a) { wait 1; }" },
        { "if compare", "if (a > b) { wait 1; }" },
        { "if else", "if (a) { wait 1; } else { wait 2; }" },
        { "if else if", "if (a) { wait 1; } else if (b) { wait 2; }" },
        { "if else if else", "if (a) { wait 1; } else if (b) { wait 2; } else { wait 3; }" },
        { "if else if chain",
          "if (a == 1) { wait 1; } else if (a == 2) { wait 2; } else if (a == 3) { wait 3; } else { wait 4; }" },
        { "if nested", "if (a) { if (b) { wait 1; } else { wait 2; } }" },
        { "if nested else", "if (a) { wait 1; } else { if (b) { wait 2; } }" },
        { "if and", "if (a && b) { wait 1; }" },
        { "if or", "if (a || b) { wait 1; }" },
        { "if and or", "if ((a && b) || (c && d)) { wait 1; }" },
        { "if and or not", "if (!a || (b && !c)) { wait 1; }" },
        { "if isdefined", "if (isdefined(a)) { wait 1; }" },
        { "if not isdefined", "if (!isdefined(a)) { wait 1; }" },
        { "if isdefined and", "if (isdefined(a) && isdefined(a.b)) { wait 1; }" },
        { "if undefined", "if (a == undefined) { wait 1; }" },
        { "if else return", "if (a) { return 1; } else { return 2; }" },
        { "if return", "if (a) { return; } wait 1;" },
        { "if empty", "if (a) { } wait 1;" },
        { "if no block", "if (a) wait 1;" },
        { "if else no block", "if (a) wait 1; else wait 2;" },
        { "if assign", "if (a) { b = 1; } else { b = 2; }" },
        // while
        { "while", "while (a) { wait 1; }" },
        { "while compare", "while (a < 10) { a++; }" },
        { "while and", "while (a && b) { wait 1; }" },
        { "while or", "while (a || b) { wait 1; }" },
        { "while isdefined", "while (!isdefined(a)) { wait 1; }" },
        { "while one", "while (1) { wait 1; }" },
        { "while true", "while (true) { wait 1; }" },
        { "while break", "while (a) { if (b) { break; } wait 1; }" },
        { "while continue", "while (a) { if (b) { continue; } wait 1; }" },
        { "while break continue", "while (a) { if (b) { break; } if (c) { continue; } a++; }" },
        { "while return", "while (a) { if (b) { return 1; } wait 1; }" },
        { "while nested", "while (a) { while (b) { wait 1; } wait 2; }" },
        { "while empty", "while (a) { }" },
        { "while no block", "while (a) wait 1;" },
        // do while
        { "do while", "do { wait 1; } while (a);" },
        { "do while compare", "do { a--; } while (a > 0);" },
        { "do while and", "do { wait 1; } while (a && b);" },
        { "do while break", "do { if (b) { break; } wait 1; } while (a);" },
        { "do while continue", "do { if (b) { continue; } wait 1; } while (a);" },
        { "do while nested", "do { do { wait 1; } while (b); } while (a);" },
        // for
        { "for", "for (i = 0; i < 10; i++) { wait 1; }" },
        { "for decrement", "for (i = 10; i > 0; i--) { wait 1; }" },
        { "for assign step", "for (i = 0; i < 10; i += 2) { wait 1; }" },
        { "for field", "for (i = 0; i < a.size; i++) { a[i] = i; }" },
        { "for no init", "for (; a < 10; a++) { wait 1; }" },
        { "for no step", "for (i = 0; i < 10;) { i++; }" },
        { "for no condition", "for (i = 0;; i++) { if (i > 10) { break; } }" },
        { "for infinite", "for (;;) { wait 1; }" },
        { "for break", "for (i = 0; i < 10; i++) { if (a) { break; } }" },
        { "for continue", "for (i = 0; i < 10; i++) { if (a) { continue; } wait 1; }" },
        { "for nested", "for (i = 0; i < 10; i++) { for (j = 0; j < 10; j++) { a++; } }" },
        { "for nested break",
          "for (i = 0; i < 10; i++) { for (j = 0; j < 10; j++) { if (j > i) { break; } a++; } if (a > 100) { break; } "
          "}" },
        { "for nested continue",
          "for (i = 0; i < 10; i++) { for (j = 0; j < 10; j++) { if (j == i) { continue; } a++; } }" },
        { "for and", "for (i = 0; i < 10 && a; i++) { wait 1; }" },
        { "for call", "for (i = 0; i < func(a); i++) { wait 1; }" },
        // foreach
        { "foreach", "foreach (v in a) { wait v; }", F_FOREACH },
        { "foreach key", "foreach (k, v in a) { b[k] = v; }", F_FOREACH },
        { "foreach field", "foreach (v in a.b) { wait v; }", F_FOREACH },
        { "foreach call", "foreach (v in func(a)) { wait v; }", F_FOREACH },
        { "foreach break", "foreach (v in a) { if (v) { break; } }", F_FOREACH },
        { "foreach continue", "foreach (v in a) { if (v) { continue; } wait v; }", F_FOREACH },
        { "foreach nested", "foreach (v in a) { foreach (w in v) { wait w; } }", F_FOREACH },
        { "foreach return", "foreach (v in a) { if (v) { return v; } }", F_FOREACH },
        { "foreach loop", "foreach (v in a) { while (v) { v--; } }", F_FOREACH },
        // return
        { "return", "return;" },
        { "return value", "return a;" },
        { "return int", "return 1;" },
        { "return undefined", "return undefined;" },
        { "return expression", "return a + b;" },
        { "return ternary", "return a ? b : c;" },
        { "return conditions", "if (a) { return b; } if (c) { return d; } return a;" },
        { "return bool", "return a && b;" },
        // wait
        { "wait int", "wait 1;" },
        { "wait float", "wait 0.05;" },
        { "wait variable", "wait a;" },
        { "wait expression", "wait a * 2;" },
        { "wait paren", "wait (a + b);" },
        // blocks
        { "block", "{ a = 1; }" },
        { "blocks", "{ a = 1; } { b = 2; }" },
        { "block nested", "{ { a = 1; } }" },
        { "dev block", "/# a = 1; #/" },
        { "dev block if", "/# if (a) { b = 1; } #/ wait 1;" },
        { "dev block call", "/# println(\"text\"); #/" },
        { "mixed", "a = 1; while (a < 10) { if (a == 5) { a += 2; continue; } a++; } return a;" },
    };
} // namespace

TEST_CASE("roundtrip: control statements", "[gsc][roundtrip][roundtrip-control]") { RUN_SNIPPETS(CONTROL_CASES); }

namespace {
    /*
     * Values and syntax of the grammar
     */
    const SnippetCase GRAMMAR_CASES[]{
        // values
        { "int", "x = 1;" },
        { "int zero", "x = 0;" },
        { "int negative", "x = -1;" },
        { "int big", "x = 100000;" },
        { "int hex", "x = 0x10;" },
        { "int binary", "x = 0b101;" },
        { "int octal", "x = 017;" },
        { "int max", "x = 2147483647;" },
        { "int min", "x = -2147483648;" },
        { "int long", "x = 4294967296;", F_LONG_INT },
        { "int long negative", "x = -4294967296;", F_LONG_INT },
        { "float", "x = 1.5;" },
        { "float negative", "x = -0.25;" },
        { "float small", "x = 0.001;" },
        { "string", "x = \"text\";" },
        { "string empty", "x = \"\";" },
        { "string escapes", "x = \"a\\\"b\\\\c\";" },
        { "string newline", "x = \"a\\nb\";" },
        { "string space", "x = \"hello world\";" },
        { "istring", "x = &\"LOCALIZED_STRING\";", F_ISTRING },
        { "hash string", "x = #\"hash_string\";", F_HASH_STRING },
        { "hash string 2", "x = #\"name\";", F_HASH_STRING },
        { "undefined", "x = undefined;" },
        { "true", "x = true;" },
        { "false", "x = false;" },
        { "vector", "x = (1, 2, 3);" },
        { "vector variables", "x = (a, b, c);" },
        { "vector negative", "x = (-1, 0.5, 100);" },
        { "vector expressions", "x = (a + 1, b * 2, func(c));" },
        { "vector field", "x = (a.x, a.y, a.z);" },
        { "array", "x = [];", F_ARRAY_LITERAL },
        { "array values", "x = [1, 2, 3];", F_ARRAY_LITERAL },
        { "array variables", "x = [a, b, c];", F_ARRAY_LITERAL },
        { "array nested", "x = [[1, 2], [3, 4]];", F_ARRAY_LITERAL },
        { "array keys", "x = [1: a, 2: b];", F_ARRAY_LITERAL },
        { "array string keys", "x = [\"a\": 1, \"b\": 2];", F_ARRAY_LITERAL },
        { "array mixed keys", "x = [a: 1, 2, 3];", F_ARRAY_LITERAL },
        { "array expressions", "x = [a + 1, func(b)];", F_ARRAY_LITERAL },
        { "array call", "func([a, b]);", F_ARRAY_LITERAL },
        { "array index", "x = [1, 2, 3][a];", F_ARRAY_LITERAL },
        { "array function", "x = array(a, b, c);" },
        { "struct", "x = {};", F_STRUCT_LITERAL },
        { "struct fields", "x = { a: 1, b: 2 };", F_STRUCT_LITERAL | F_STRUCT_NAMES },
        { "struct values", "x = { a: a, b: b };", F_STRUCT_LITERAL | F_STRUCT_NAMES },
        { "struct nested", "x = { a: { b: 1 } };", F_STRUCT_LITERAL | F_STRUCT_NAMES },
        { "struct array", "x = { a: [1, 2] };", F_ARRAY_LITERAL | F_STRUCT_LITERAL | F_STRUCT_NAMES },
        { "struct expressions", "x = { a: a + 1, b: func(b) };", F_STRUCT_LITERAL | F_STRUCT_NAMES },
        { "anim ref",
          "#using_animtree(\"generic\");\n#namespace roundtrip;\n\nfunction test() {\n    x = %anim_name;\n}\n",
          F_ANIM | F_ANIM_REF,
          true },
        { "parenthesis", "x = (a + b) * (c - d);" },
        { "parenthesis nested", "x = ((a + b) * c) - d;" },
        // locals
        { "locals", "x = a; y = b; z = c; return x + y + z;" },
        { "local reuse", "x = a; y = x + 1; z = y * 2; return z;" },
        { "local same name field", "x = a; x.x = x; return x;" },
        // misc
        { "self", "x = self;" },
        { "self field", "x = self.a;" },
        { "level", "x = level;" },
        { "level field", "x = level.a.b;" },
        { "game", "x = game;" },
        { "anim", "x = anim;", F_ANIM },
        { "fields", "x = a.b.c[d].e;" },
        { "assign result", "x = func(); y = a; return x;" },
        { "args", "func(1, 2.5, \"text\", (1, 2, 3), undefined, a);" },
        { "long expression", "x = ((a + b) * (c - d) / (a + 1)) % (b + 2) - (c * d) + a;" },
        { "long condition", "if ((a && b) || (c && d) || (!a && !b && !c)) { wait 1; }" },
    };
} // namespace

TEST_CASE("roundtrip: values and syntax", "[gsc][roundtrip][roundtrip-grammar]") { RUN_SNIPPETS(GRAMMAR_CASES); }

namespace {
    /*
     * Whole scripts: functions, classes, ...
     */
    const SnippetCase SCRIPT_CASES[]{
        { "function", "#namespace roundtrip;\n\nfunction test() {\n    return 1;\n}\n", F_NONE, true },
        { "function private", "#namespace roundtrip;\n\nfunction private test() {\n    return 1;\n}\n", F_NONE, true },
        { "function params",
          "#namespace roundtrip;\n\nfunction test(a, b, c) {\n    return a + b + c;\n}\n",
          F_NONE,
          true },
        { "functions",
          "#namespace roundtrip;\n\nfunction first() {\n    return second();\n}\n\nfunction second() {\n    return "
          "first();\n}\n\nfunction private third(a) {\n    return a;\n}\n",
          F_NONE,
          true },
        { "function no keyword", "#namespace roundtrip;\n\ntest(a, b) {\n    return a + b;\n}\n", F_NONE, true },
        { "function default params",
          "#namespace roundtrip;\n\nfunction test(a, b = 1, c = \"text\") {\n    return a + b;\n}\n",
          F_DEFAULT_PARAMS,
          true },
        { "function vararg", "#namespace roundtrip;\n\nfunction test(a, ...) {\n    return a;\n}\n", F_VARARG, true },
        { "autoexec", "#namespace roundtrip;\n\nfunction autoexec test() {\n    wait 1;\n}\n", F_AUTOEXEC, true },
        { "autoexec private",
          "#namespace roundtrip;\n\nfunction private autoexec test() {\n    wait 1;\n}\n",
          F_AUTOEXEC,
          true },
        { "event handler",
          "#namespace roundtrip;\n\nfunction event_handler[player_spawned] test(a) {\n    wait 1;\n}\n",
          F_EVENT_HANDLER,
          true },
        { "lambda",
          "#namespace roundtrip;\n\nfunction test(a) {\n    x = function(b) { return b + 1; };\n    return "
          "[[x]](a);\n}\n",
          F_LAMBDA | F_POINTER_CALL,
          true },
        { "using",
          "#using scripts/shared/util_shared;\n#namespace roundtrip;\n\nfunction test() {\n    return 1;\n}\n",
          F_NONE,
          true },
        { "namespace functions",
          "#namespace first;\n\nfunction test() {\n    return 1;\n}\n\n#namespace second;\n\nfunction other() {\n    "
          "return 2;\n}\n",
          F_NONE,
          true },
        { "class",
          "#namespace roundtrip;\n\nclass myclass {\n    var value;\n\n    function method(a) {\n        return "
          "self.value + a;\n    }\n}\n",
          F_CLASS,
          true },
        { "class constructor",
          "#namespace roundtrip;\n\nclass myclass {\n    var value;\n\n    constructor() {\n        self.value = "
          "1;\n    }\n\n    destructor() {\n        self.value = undefined;\n    }\n}\n",
          F_CLASS,
          true },
        { "class new",
          "#namespace roundtrip;\n\nclass myclass {\n    var value;\n}\n\nfunction test() {\n    x = new "
          "myclass();\n    return x;\n}\n",
          F_CLASS,
          true },
    };
} // namespace

TEST_CASE("roundtrip: scripts", "[gsc][roundtrip][roundtrip-scripts]") { RUN_SNIPPETS(SCRIPT_CASES); }

TEST_CASE("roundtrip: scripts of the repository", "[gsc][roundtrip][roundtrip-files]") {
    std::filesystem::path dir{ FindScriptsDir() };
    if (dir.empty()) {
        SKIP("the scripts of the repository aren't available");
    }

    std::vector<std::filesystem::path> files{ ListScripts(dir) };
    REQUIRE(!files.empty());

    for (const VmCase& vm : VMS) {
        for (const std::filesystem::path& file : files) {
            // t8_*.gsc are only compiled for the bo4
            if (file.filename().string().starts_with("t8_") && vm.vm != opcode::VMI_T8_36) {
                continue;
            }
            DYNAMIC_SECTION(vm.name << " " << file.filename().string()) { CHECK(RoundTrip(file, vm)); }
        }
    }
}

// the snippets with a known difference between the original and the decompiled script (KNOWN_ISSUES)
TEST_CASE("roundtrip: known issues of the snippets", "[gsc][roundtrip][roundtrip-known][!mayfail]") {
    RUN_KNOWN_SNIPPETS(CALL_CASES);
    RUN_KNOWN_SNIPPETS(OPERATOR_CASES);
    RUN_KNOWN_SNIPPETS(CONTROL_CASES);
    RUN_KNOWN_SNIPPETS(GRAMMAR_CASES);
    RUN_KNOWN_SNIPPETS(SCRIPT_CASES);
}

// the scripts with a known issue of the decompiler (known_issues/*.gsc), remove the tag when it is fixed
namespace {
    // features needed by the scripts of known_issues/
    uint32_t KnownIssueFileNeeds(const std::string& name) {
        static const std::map<std::string, uint32_t, std::less<>> NEEDS{
            { "bug_array_literal.gsc", F_ARRAY_LITERAL },
            { "bug_foreach_key.gsc", F_FOREACH },
            { "bug_hash_string.gsc", F_HASH_STRING },
            { "bug_lazy_link.gsc", F_LAZY_LINK },
            { "bug_path_call.gsc", F_PATH_CALL },
            { "bug_struct_literal.gsc", F_STRUCT_LITERAL | F_STRUCT_NAMES },
        };
        std::map<std::string, uint32_t, std::less<>>::const_iterator it{ NEEDS.find(name) };
        return it == NEEDS.end() ? F_NONE : it->second;
    }
} // namespace

TEST_CASE("roundtrip: known issues of the decompiler", "[gsc][roundtrip][!mayfail]") {
    std::filesystem::path dir{ FindScriptsDir() / "known_issues" };
    std::error_code error{};
    if (FindScriptsDir().empty() || !std::filesystem::is_directory(dir, error)) {
        SKIP("the scripts of the repository aren't available");
    }

    std::vector<std::filesystem::path> files{ ListScripts(dir) };
    REQUIRE(!files.empty());

    for (const VmCase& vm : VMS) {
        for (const std::filesystem::path& file : files) {
            uint32_t needs{ KnownIssueFileNeeds(file.filename().string()) };
            if ((needs & vm.features) != needs) {
                continue;
            }
            DYNAMIC_SECTION(vm.name << " " << file.filename().string()) { CHECK(RoundTrip(file, vm)); }
        }
    }
}
