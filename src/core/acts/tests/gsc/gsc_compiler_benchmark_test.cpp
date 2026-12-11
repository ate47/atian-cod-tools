#include <includes.hpp>

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <core/preprocessor.hpp>
#include <tests/gsc/gsc_ast_test_utils.hpp>
#include <tests/test_utils.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>
#include <tools/gsc/compiler/grammar/gscLexer.h>
#include <tools/gsc/compiler/gsc_compiler_grammar.hpp>
#include <tools/gsc/compiler/grammar/gscParser.h>
#include <tools/gsc/gsc_compiler.hpp>
#include <utils/utils.hpp>

using namespace gsc_ast_test;

/*
 * Benchmarks of the GSC compiler, used to find why the compilation of a file is slow.
 *
 * The tests are hidden (tag '.'), use the tag [benchmark] to run them. The Catch2 benchmarks are run 100 times by
 * default, use the Catch2 options to reduce it:
 *
 *   acts test "[benchmark]" --benchmark-samples 10 --benchmark-warmup-time 100
 *   acts test "[benchmark][cold]"      # only the first run of each stage (static init, ANTLR ATN, opcodes, ...)
 *   acts test "[benchmark][scale]"     # the time depending on the size of the script
 *
 * The cold test should be the first one to run in the process: the first call of the parser or of the opcodes
 * registration is the one paying the initialization, the following calls don't. Using a single compilation in a
 * fresh process (like the CLI does) is the case measured by the cold test.
 */

namespace {
    using Clock = std::chrono::steady_clock;

    constexpr tool::gsc::opcode::VMId BENCH_VM{ tool::gsc::opcode::VMI_JUP_8B };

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

    // script used by the benchmarks (a real script of the repository if available)
    std::string LoadScript(std::filesystem::path& dir) {
        // ACTS_BENCH_SCRIPT: path of the script to use instead of the default one
        const char* custom{ std::getenv("ACTS_BENCH_SCRIPT") };
        if (custom) {
            std::string content{};
            if (utils::ReadFile(custom, content)) {
                dir = std::filesystem::path{ custom }.parent_path();
                return content;
            }
        }
        std::filesystem::path root{ FindRepositoryRoot() };
        if (!root.empty()) {
            std::filesystem::path path{ root / "test" / "gsc-compiler" / "jup" / "acts_jup.gsc" };
            std::string content{};
            if (utils::ReadFile(path, content)) {
                dir = path.parent_path();
                return content;
            }
        }
        dir = std::filesystem::current_path();
        return "#namespace test;\nfunction autoexec main() {\n    a = 1;\n    wait 0.1;\n    return a;\n}\n";
    }

    /*
     * Generate a script with a lot of different statements.
     * @param functions number of functions
     */
    std::string GenerateScript(size_t functions) {
        std::string res{ "#namespace bench;\n\n" };
        for (size_t i = 0; i < functions; i++) {
            res += std::format(
                R"(function func_{0}(a, b, c) {{
    result = [];
    total = 0;
    for (i = 0; i < 10; i++) {{
        if (isdefined(a) && a > {0}) {{
            total += i * 2 + b;
        }} else if (!isdefined(c)) {{
            total -= (i + 3) * (b - {0});
        }} else {{
            total = total + "text" + i;
        }}
        result[result.size] = total;
    }}
    foreach (key, value in result) {{
        self thread func_{1}(key, value, undefined);
        self notify("done_{0}");
    }}
    switch (total) {{
        case 1:
            return 1.5 + 2;
        case 2:
            break;
        default:
            wait 0.05;
    }}
    return total;
}}

)",
                i,
                (i + 1) % std::max<size_t>(functions, 1)
            );
        }
        return res;
    }

    std::filesystem::path SourcePath(const acts_test::TempDir& tmp, const std::string& source) {
        return tmp.Write("bench.gsc", source);
    }

    // compile a file with the legacy/AST compiler
    size_t CompileFile(const std::filesystem::path& file, bool ast) {
        tool::gsc::compiler::CompilerConfig config{};
        config.vm = BENCH_VM;
        config.platform = tool::gsc::opcode::PLATFORM_PC;
        config.name = "bench";
        config.noDefaultChecksum = true;
        config.useAstCompiler = ast;
        std::vector<byte> data{};
        tool::gsc::compiler::CompileGsc(file, data, config);
        return data.size();
    }

    std::string PreprocessSource(const std::string& source, const std::filesystem::path& dir) {
        core::preprocessor::PreProcessorOption opt{};
        opt.cwd = dir;
        std::string str{ source };
        opt.ApplyPreProcessor(str, [](core::logs::loglevel, size_t, const std::string&) {});
        return str;
    }

    template<typename Func>
    double TimeMs(Func&& func) {
        Clock::time_point start{ Clock::now() };
        func();
        return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
} // namespace

TEST_CASE("benchmark: cold stages of the compilation (first run)", "[.][gsc][benchmark][cold]") {
    std::filesystem::path dir{};
    std::string source{ LoadScript(dir) };
    acts_test::TempDir tmp{ "bench_cold" };
    std::filesystem::path file{ SourcePath(tmp, source) };

    // each stage is timed once, the first ones pay the one time initializations
    std::string preprocessed{};
    double tPreprocess{ TimeMs([&]() { preprocessed = PreprocessSource(source, dir); }) };

    tool::gsc::opcode::VmInfo* vmInfo{};
    double tOpcodes{ TimeMs([&]() { tool::gsc::opcode::IsValidVmMagic(BENCH_VM, vmInfo); }) };

    // the first parse initializes the ANTLR static data (ATN deserialization)
    double tParseFirst{ TimeMs([&]() { ParseGscAst("function a() {}"); }) };
    AstParseResult parsed{};
    double tParse{ TimeMs([&]() { parsed = ParseGscAst(preprocessed); }) };
    REQUIRE(parsed.prog != nullptr);
    std::vector<AstDiagnostic> diags{};
    double tTypes{ TimeMs([&]() { ComputeAstTypes(*parsed.prog, diags); }) };
    double tOptimize{ TimeMs([&]() { OptimizeGscAst(*parsed.prog, diags, vmInfo); }) };

    size_t sizeAst{};
    size_t sizeLegacy{};
    double tAst{ TimeMs([&]() { sizeAst = CompileFile(file, true); }) };
    double tLegacy{ TimeMs([&]() { sizeLegacy = CompileFile(file, false); }) };
    double tAstAgain{ TimeMs([&]() { CompileFile(file, true); }) };

    WARN(
        std::format(
            "script of {} bytes\n"
            "  preprocess          {:9.3f} ms\n"
            "  opcodes (vm info)   {:9.3f} ms\n"
            "  parse tiny script   {:9.3f} ms (first parse, init of ANTLR)\n"
            "  parse script        {:9.3f} ms (ANTLR + AST + resolve + types)\n"
            "  compute types again {:9.3f} ms\n"
            "  optimizer           {:9.3f} ms\n"
            "  CompileGsc2 (AST)   {:9.3f} ms -> {} bytes\n"
            "  CompileGsc (legacy) {:9.3f} ms -> {} bytes\n"
            "  CompileGsc2 again   {:9.3f} ms",
            source.size(),
            tPreprocess,
            tOpcodes,
            tParseFirst,
            tParse,
            tTypes,
            tOptimize,
            tAst,
            sizeAst,
            tLegacy,
            sizeLegacy,
            tAstAgain
        )
    );
    CHECK(sizeAst > 0);
    CHECK(sizeLegacy > 0);
}

TEST_CASE("benchmark: stages of the compilation (warm)", "[.][gsc][benchmark][warm]") {
    std::filesystem::path dir{};
    std::string source{ LoadScript(dir) };
    std::string preprocessed{ PreprocessSource(source, dir) };
    acts_test::TempDir tmp{ "bench_warm" };
    std::filesystem::path file{ SourcePath(tmp, source) };
    tool::gsc::opcode::VmInfo* vmInfo{};
    REQUIRE(tool::gsc::opcode::IsValidVmMagic(BENCH_VM, vmInfo));

    // warm the caches
    REQUIRE(CompileFile(file, true) > 0);
    REQUIRE(CompileFile(file, false) > 0);

    BENCHMARK("read the file") {
        std::string content{};
        utils::ReadFile(file, content);
        return content.size();
    };
    BENCHMARK("preprocess") { return PreprocessSource(source, dir).size(); };
    BENCHMARK("ParseGscAst (ANTLR + AST + resolve + types)") { return ParseGscAst(preprocessed).syntaxErrors; };
    BENCHMARK("ParseGscAst of an empty script (fixed cost)") { return ParseGscAst("").syntaxErrors; };

    AstParseResult parsed{ ParseGscAst(preprocessed) };
    REQUIRE(parsed.prog != nullptr);
    BENCHMARK("ResolveAstNames") {
        std::vector<AstDiagnostic> diags{};
        ResolveAstNames(*parsed.prog, nullptr, diags);
        return diags.size();
    };
    BENCHMARK("ComputeAstTypes") {
        std::vector<AstDiagnostic> diags{};
        ComputeAstTypes(*parsed.prog, diags);
        return diags.size();
    };
    BENCHMARK_ADVANCED("OptimizeGscAst")(Catch::Benchmark::Chronometer meter) {
        // the optimizer modifies the tree, each run needs its own tree
        std::vector<AstParseResult> trees(meter.runs());
        for (AstParseResult& tree : trees) {
            tree = ParseGscAst(preprocessed);
        }
        std::vector<AstDiagnostic> diags{};
        meter.measure([&](int i) { return OptimizeGscAst(*trees[i].prog, diags, vmInfo); });
    };
    BENCHMARK("CompileGsc2 (AST compiler, whole)") { return CompileFile(file, true); };
    BENCHMARK("CompileGsc (legacy compiler, whole)") { return CompileFile(file, false); };
}

TEST_CASE("benchmark: compilation time depending on the script size", "[.][gsc][benchmark][scale]") {
    // a time growing faster than the size (x4 size -> much more than x4 time) hides a quadratic behavior
    acts_test::TempDir tmp{ "bench_scale" };
    REQUIRE(CompileFile(SourcePath(tmp, GenerateScript(1)), true) > 0);

    std::string rows{};
    double previousParse{};
    for (size_t functions : { 25, 100, 400, 1600 }) {
        std::string source{ GenerateScript(functions) };
        std::filesystem::path file{ SourcePath(tmp, source) };

        double tParse{ TimeMs([&]() { REQUIRE(ParseGscAst(source).prog != nullptr); }) };
        double tAst{ TimeMs([&]() { REQUIRE(CompileFile(file, true) > 0); }) };
        double tLegacy{ TimeMs([&]() { REQUIRE(CompileFile(file, false) > 0); }) };

        rows += std::format(
            "\n  {:5} functions {:8} bytes: parse {:9.1f} ms{} | AST compiler {:9.1f} ms | legacy {:9.1f} ms",
            functions,
            source.size(),
            tParse,
            previousParse > 0 ? std::format(" (x{:.1f})", tParse / previousParse) : "",
            tAst,
            tLegacy
        );
        previousParse = tParse;
    }
    WARN("each row is x4 the size of the previous one:" << rows);
}

namespace {
    // only the ANTLR part: lexer, parser (prediction mode), no AST
    struct AntlrTimes {
        double lexer{};
        double parser{};
        size_t tokens{};
        size_t errors{};
    };

    AntlrTimes RunAntlr(const std::string& source, antlr4::atn::PredictionMode mode) {
        AntlrTimes times{};
        antlr4::ANTLRInputStream is{ source };
        gscLexer lexer{ &is };
        lexer.removeErrorListeners();
        antlr4::CommonTokenStream tokens{ &lexer };
        times.lexer = TimeMs([&]() { tokens.fill(); });
        times.tokens = tokens.size();

        gscParser parser{ &tokens };
        parser.removeErrorListeners();
        parser.getInterpreter<antlr4::atn::ParserATNSimulator>()->setPredictionMode(mode);
        times.parser = TimeMs([&]() { parser.prog(); });
        times.errors = parser.getNumberOfSyntaxErrors();
        return times;
    }
} // namespace

TEST_CASE("benchmark: ANTLR lexer and parser", "[.][gsc][benchmark][antlr]") {
    std::filesystem::path dir{};
    std::string source{ PreprocessSource(LoadScript(dir), dir) };

    std::string rows{};
    for (int i = 0; i < 4; i++) {
        AntlrTimes sll{ RunAntlr(source, antlr4::atn::PredictionMode::SLL) };
        AntlrTimes ll{ RunAntlr(source, antlr4::atn::PredictionMode::LL) };
        rows += std::format(
            "\n  run {}: {} tokens | LL: lexer {:8.2f} ms parser {:8.2f} ms ({} errors) | SLL: lexer {:8.2f} ms "
            "parser {:8.2f} ms ({} errors)",
            i,
            ll.tokens,
            ll.lexer,
            ll.parser,
            ll.errors,
            sll.lexer,
            sll.parser,
            sll.errors
        );
    }
    WARN("the first runs build the DFA cache:" << rows);
}

TEST_CASE("benchmark: ANTLR cold parse profile (grammar decisions)", "[.][gsc][benchmark][antlr-profile]") {
    // run alone (fresh process), the first parse builds the DFA, this shows the decisions paying for it
    std::filesystem::path dir{};
    std::string source{ PreprocessSource(LoadScript(dir), dir) };

    antlr4::ANTLRInputStream is{ source };
    gscLexer lexer{ &is };
    lexer.removeErrorListeners();
    antlr4::CommonTokenStream tokens{ &lexer };
    tokens.fill();
    gscParser parser{ &tokens };
    parser.removeErrorListeners();
    parser.getInterpreter<antlr4::atn::ParserATNSimulator>()->setPredictionMode(antlr4::atn::PredictionMode::SLL);
    parser.setProfile(true);
    double total{ TimeMs([&]() { parser.prog(); }) };

    std::vector<antlr4::atn::DecisionInfo> all{ parser.getParseInfo().getDecisionInfo() };
    std::vector<const antlr4::atn::DecisionInfo*> infos{};
    for (const antlr4::atn::DecisionInfo& info : all) {
        infos.push_back(&info);
    }
    std::sort(infos.begin(), infos.end(), [](const antlr4::atn::DecisionInfo* a, const antlr4::atn::DecisionInfo* b) {
        return a->timeInPrediction > b->timeInPrediction;
    });
    std::string rows{};
    for (size_t i = 0; i < infos.size() && i < 12; i++) {
        const antlr4::atn::DecisionInfo& info{ *infos[i] };
        antlr4::atn::DecisionState* state{ parser.getATN().decisionToState[info.decision] };
        rows += std::format(
            "\n  decision {:4} rule {:24} {:9.2f} ms, {:6} calls, {:8} ATN transitions, max lookahead {}",
            info.decision,
            parser.getRuleNames()[state->ruleIndex],
            (double)info.timeInPrediction / 1e6,
            info.invocations,
            info.SLL_ATNTransitions,
            info.SLL_MaxLook
        );
    }
    WARN("cold parse " << total << " ms, ATN states: " << parser.getATN().states.size() << rows);
}

TEST_CASE("benchmark: parts of ParseGscAst (cold)", "[.][gsc][benchmark][parts]") {
    // run alone (fresh process): the first ANTLR parse pays the DFA construction
    std::filesystem::path dir{};
    std::string source{ PreprocessSource(LoadScript(dir), dir) };

    struct NoListener : public antlr4::BaseErrorListener {};
    NoListener listener{};

    antlr4::ANTLRInputStream is{ source };
    gscLexer lexer{ &is };
    lexer.removeErrorListeners();
    antlr4::CommonTokenStream tokens{ &lexer };
    double tLexer{ TimeMs([&]() { tokens.fill(); }) };
    gscParser parser{ &tokens };
    double tParserCold{ TimeMs([&]() { tool::gsc::compiler::ParseGscProg(parser, tokens, listener); }) };

    // ANTLR is warm from now
    double tAntlrWarm{ 1e9 };
    double tLexerWarm{ 1e9 };
    for (int i = 0; i < 10; i++) {
        AntlrTimes times{ RunAntlr(source, antlr4::atn::PredictionMode::SLL) };
        tAntlrWarm = std::min(tAntlrWarm, times.parser);
        tLexerWarm = std::min(tLexerWarm, times.lexer);
    }
    AstParseResult parsed{};
    double tWhole{ 1e9 };
    for (int i = 0; i < 10; i++) {
        tWhole = std::min(tWhole, TimeMs([&]() { parsed = ParseGscAst(source); }));
    }
    REQUIRE(parsed.prog != nullptr);
    std::vector<AstDiagnostic> diags{};
    double tResolve{ TimeMs([&]() { ResolveAstNames(*parsed.prog, nullptr, diags); }) };
    double tTypes{ TimeMs([&]() { ComputeAstTypes(*parsed.prog, diags); }) };
    double tBuild{ tWhole - tLexerWarm - tAntlrWarm - tResolve - tTypes };

    double total{ tLexer + tParserCold + tBuild + tResolve + tTypes };
    std::function<std::string(const char*, double)> row = [total](const char* name, double ms) {
        return std::format("\n  {:32} {:9.3f} ms {:6.2f}%", name, ms, ms * 100 / total);
    };
    WARN(
        "cold ParseGscAst (estimated from the parts)"
        << row("lexer (tokens)", tLexer) << row("ANTLR parser (cold, DFA construction)", tParserCold)
        << row("AST build (tree -> AST nodes)", tBuild) << row("resolve names", tResolve)
        << row("compute types", tTypes) << "\n  warm: lexer " << tLexerWarm << " ms, parser " << tAntlrWarm
        << " ms, whole ParseGscAst " << tWhole << " ms"
    );
}
