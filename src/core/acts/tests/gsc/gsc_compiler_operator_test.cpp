#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <tests/test_utils.hpp>
#include <tools/gsc/gsc_compiler.hpp>
#include <tools/gsc/gsc_decompiler.hpp>
#include <utils/utils.hpp>

/*
 * Tests of the code generated for the operators of the VMs.
 */

namespace {
    using namespace tool::gsc;

    // compile a script and decompile it
    std::string CompileDecompile(const char* source, opcode::VMId vm, opcode::Platform platform, bool noOptimizer) {
        acts_test::TempDir tmp{ "operator" };
        std::filesystem::path file{ tmp.Write("operator.gsc", source) };

        std::vector<byte> dbgData{};
        std::vector<byte> data{};
        compiler::CompilerConfig config{};
        config.vm = vm;
        config.platform = platform;
        config.name = "operator";
        config.useAstCompiler = true;
        config.noDefaultChecksum = true;
        config.noOptimizer = noOptimizer;
        config.noStringHeader = true;
        config.dbgoutput = &dbgData;
        compiler::CompileGsc(file, data, config);

        // the decompiler reads the buffer with an alignment
        std::vector<uint64_t> aligned((data.size() + 7) / 8 + 1);
        std::memcpy(aligned.data(), data.data(), data.size());

        std::string out{};
        GscDecompilerGlobalContext gdctx{};
        gdctx.noDump = true;
        gdctx.opt.m_noLogs = true;
        gdctx.opt.m_dcomp = true;
        gdctx.opt.m_vm = vm;
        gdctx.opt.m_platform = platform;
        gdctx.opt.WriteAsmFunction = [](const char* str, size_t len, void* ud) {
            static_cast<std::string*>(ud)->append(str, len);
        };
        gdctx.opt.udWriteAsmFunction = &out;

        int res{ DecompileGsc(
            (byte*)aligned.data(),
            data.size(),
            "operator.gscc",
            gdctx,
            dbgData.empty() ? nullptr : dbgData.data(),
            dbgData.size()
        ) };
        REQUIRE(res == tool::OK);
        return out;
    }

    bool UsesVarArgCount(const char* body, bool noOptimizer = false) {
        std::string source{ std::format("#namespace operator;\n\nfunction test(...) {{\n{}\n}}\n", body) };
        std::string out{ CompileDecompile(source.c_str(), opcode::VMI_T10_14, opcode::PLATFORM_BO6, noOptimizer) };
        INFO("output:\n" << out);
        return out.find("varargcount") != std::string::npos;
    }
} // namespace

TEST_CASE("operator: vararg.size is replaced by varargcount", "[gsc][compiler][operator]") {
    CHECK(UsesVarArgCount("    return vararg.size;"));
    CHECK(UsesVarArgCount("    return flat_args(vararg, vararg.size);"));
    CHECK_FALSE(UsesVarArgCount("    return vararg.size;", true));
    // vararg is modified, the sizes can be different
    CHECK_FALSE(UsesVarArgCount("    vararg[vararg.size] = 1;\n    return vararg.size;"));
    CHECK_FALSE(UsesVarArgCount("    vararg = array();\n    return vararg.size;"));
}
