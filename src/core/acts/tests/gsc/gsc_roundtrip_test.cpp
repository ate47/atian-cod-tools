#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <core/preprocessor.hpp>
#include <hashutils.hpp>
#include <tests/gsc/gsc_ast_test_utils.hpp>
#include <tests/test_utils.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>
#include <tools/gsc/gsc_compiler.hpp>
#include <tools/gsc/gsc_decompiler.hpp>
#include <utils/utils.hpp>

using namespace gsc_ast_test;

/*
 * Round trip tests: a script is compiled (AST compiler), the compiled script is decompiled and the decompiled source
 * is parsed to an AST, this AST is compared with the AST of the original script. The functions should be the same
 * (names, statements and expressions), only the switches are ignored: they are compiled with ifs, so the scripts of
 * these tests don't use them.
 *
 * The names of the original script are registered in the hash store so the decompiler is able to give them back.
 * The names should be lower case (the hashes ignore the case).
 *
 * The scripts are in test/gsc-compiler/roundtrip.
 */

namespace {
    using namespace tool::gsc;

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

    // register all the identifiers of a source in the hash store
    void RegisterNames(const std::string& source) {
        size_t i{};
        while (i < source.size()) {
            if (std::isalpha((unsigned char)source[i]) || source[i] == '_') {
                size_t start{ i };
                while (i < source.size() && (std::isalnum((unsigned char)source[i]) || source[i] == '_')) {
                    i++;
                }
                hashutils::Add(source.substr(start, i - start).c_str(), true);
            } else {
                i++;
            }
        }
    }

    // compile a script with the AST compiler
    std::vector<byte> Compile(const std::filesystem::path& file, opcode::VMId vm) {
        compiler::CompilerConfig config{};
        config.vm = vm;
        config.platform = opcode::PLATFORM_PC;
        config.name = "roundtrip";
        config.useAstCompiler = true;
        config.noDefaultChecksum = true;
        std::vector<byte> data{};
        compiler::CompileGsc(file, data, config);
        return data;
    }

    // decompile a compiled script
    std::string Decompile(const std::vector<byte>& data, opcode::VMId vm) {
        // the decompiler reads the buffer with an alignment
        std::vector<uint64_t> aligned((data.size() + 7) / 8 + 1);
        std::memcpy(aligned.data(), data.data(), data.size());

        std::string out{};
        GscDecompilerGlobalContext gdctx{};
        gdctx.noDump = true;
        gdctx.opt.m_dcomp = true;
        gdctx.opt.m_vm = vm;
        gdctx.opt.m_platform = opcode::PLATFORM_PC;
        gdctx.opt.WriteAsmFunction = [](const char* str, size_t len, void* ud) {
            static_cast<std::string*>(ud)->append(str, len);
        };
        gdctx.opt.udWriteAsmFunction = &out;

        int res{ DecompileGsc((byte*)aligned.data(), data.size(), "roundtrip.gscc", gdctx) };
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

    // dump of the functions of a script (name -> lines)
    std::vector<std::pair<std::string, std::vector<std::string>>> DumpFunctions(AstProg& prog) {
        std::vector<std::pair<std::string, std::vector<std::string>>> res{};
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
     * @return true if the functions are the same
     */
    bool RoundTrip(const std::filesystem::path& file, opcode::VMId vm) {
        std::string source{};
        REQUIRE(utils::ReadFile(file, source));
        RegisterNames(source);

        opcode::VmInfo* vmInfo{};
        REQUIRE(opcode::IsValidVmMagic(vm, vmInfo));

        // the original AST, preprocessed and optimized like the compiler does
        core::preprocessor::PreProcessorOption popt{};
        popt.cwd = file.parent_path();
        popt.ApplyPreProcessor(source, [](core::logs::loglevel, size_t, const std::string&) {});
        AstParseResult original{ ParseOk(source) };
        OptimizeGscAst(*original.prog, original.diagnostics, vmInfo);

        std::vector<byte> data{ Compile(file, vm) };
        REQUIRE(!data.empty());
        std::string decompiled{ Decompile(data, vm) };
        INFO("decompiled script:\n" << decompiled);
        REQUIRE(!decompiled.empty());

        core::preprocessor::PreProcessorOption popt2{};
        popt2.ApplyPreProcessor(decompiled, [](core::logs::loglevel, size_t, const std::string&) {});
        AstParseResult roundTrip{ ParseOk(decompiled) };
        OptimizeGscAst(*roundTrip.prog, roundTrip.diagnostics, vmInfo);

        std::vector<std::pair<std::string, std::vector<std::string>>> expected{ DumpFunctions(*original.prog) };
        std::vector<std::pair<std::string, std::vector<std::string>>> actual{ DumpFunctions(*roundTrip.prog) };

        // the order of the functions isn't kept by all the vms, they are matched with their names
        bool same{ true };
        CHECK(expected.size() == actual.size());
        for (const std::pair<std::string, std::vector<std::string>>& func : expected) {
            INFO("function " << func.first);
            std::vector<std::pair<std::string, std::vector<std::string>>>::const_iterator it{ std::find_if(
                actual.begin(),
                actual.end(),
                [&func](const std::pair<std::string, std::vector<std::string>>& other) {
                    return Lower(other.first) == Lower(func.first);
                }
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

    struct VmCase {
        const char* name;
        opcode::VMId vm;
    };

    const VmCase VMS[]{
        { "bo4 (t8)", opcode::VMI_T8_36 },
        { "bo3 (t7)", opcode::VMI_T7_1C },
    };
} // namespace

TEST_CASE("roundtrip: scripts are the same after a compilation and a decompilation", "[gsc][roundtrip]") {
    std::filesystem::path dir{ FindScriptsDir() };
    if (dir.empty()) {
        SKIP("the scripts of the repository aren't available");
    }

    std::vector<std::filesystem::path> files{ ListScripts(dir) };
    REQUIRE(!files.empty());

    for (const VmCase& vm : VMS) {
        for (const std::filesystem::path& file : files) {
            // t8_*.gsc are only compiled for bo4
            if (file.filename().string().starts_with("t8_") && vm.vm != opcode::VMI_T8_36) {
                continue;
            }
            DYNAMIC_SECTION(vm.name << " " << file.filename().string()) { CHECK(RoundTrip(file, vm.vm)); }
        }
    }
}

// the scripts with a known issue of the decompiler (known_issues/*.gsc), remove the tag when it is fixed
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
            DYNAMIC_SECTION(vm.name << " " << file.filename().string()) { CHECK(RoundTrip(file, vm.vm)); }
        }
    }
}
