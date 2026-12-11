#include <includes.hpp>

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <core/preprocessor.hpp>
#include <tests/gsc/gsc_ast_test_utils.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>
#include <utils/utils.hpp>

using namespace gsc_ast_test;

/*
 * Dump of the AST of a directory of scripts, used to check that a grammar change doesn't change the AST (the dump of
 * the same scripts can be compared with a diff before and after the change).
 *
 *   set ACTS_AST_DUMP_IN=<directory of scripts>
 *   set ACTS_AST_DUMP_OUT=<output file>
 *   acts test "[ast-dump]"
 *
 * The dump contains the diagnostics and all the nodes with their type, location, values and computed types. The total
 * time spent in ParseGscAst is reported.
 */

namespace {
    class DumpVisitor : public AbstractAstNodeVisitor {
        std::string& m_out;
        size_t m_depth{};

      public:
        DumpVisitor(std::string& out) : m_out(out) {}

        void Visit(AstNode& node) override {
            m_out += std::string(m_depth, ' ');
            m_out += std::format(
                "{} {}:{}-{}:{} [{}] {}\n",
                magic_enum::enum_name(node.GetType()),
                node.loc.line,
                node.loc.column,
                node.loc.endLine,
                node.loc.endColumn,
                node.types.ToString(),
                node.ToString()
            );
            m_depth++;
            node.VisitChildren(*this);
            m_depth--;
        }
    };
} // namespace

TEST_CASE("ast dump: scripts of a directory", "[.][gsc][ast-dump]") {
    const char* inDir{ std::getenv("ACTS_AST_DUMP_IN") };
    const char* outFile{ std::getenv("ACTS_AST_DUMP_OUT") };
    if (!inDir || !outFile) {
        SKIP("ACTS_AST_DUMP_IN and ACTS_AST_DUMP_OUT are required");
    }

    std::vector<std::filesystem::path> files{};
    for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(inDir)) {
        std::string ext{ entry.path().extension().string() };
        if (entry.is_regular_file() && (ext == ".gsc" || ext == ".csc")) {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());

    std::string out{};
    double parseMs{};
    size_t bytes{};
    size_t withErrors{};
    for (const std::filesystem::path& file : files) {
        std::string content{};
        if (!utils::ReadFile(file, content)) {
            continue;
        }
        core::preprocessor::PreProcessorOption opt{};
        opt.cwd = file.parent_path();
        opt.ApplyPreProcessor(content, [](core::logs::loglevel, size_t, const std::string&) {});
        bytes += content.size();

        std::chrono::steady_clock::time_point start{ std::chrono::steady_clock::now() };
        AstParseResult res{ ParseGscAst(content) };
        parseMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

        out += std::format("== {}\n", std::filesystem::relative(file, inDir).generic_string());
        out += std::format("syntax errors: {}\n", res.syntaxErrors);
        withErrors += res.syntaxErrors ? 1 : 0;

        std::vector<AstDiagnostic> diags{ res.diagnostics };
        std::sort(diags.begin(), diags.end(), [](const AstDiagnostic& a, const AstDiagnostic& b) {
            return std::tie(a.loc.line, a.loc.column, a.message) < std::tie(b.loc.line, b.loc.column, b.message);
        });
        for (const AstDiagnostic& diag : diags) {
            out += std::format(
                "diag {}:{}-{}:{} {} {}\n",
                diag.loc.line,
                diag.loc.column,
                diag.loc.endLine,
                diag.loc.endColumn,
                (int)diag.level,
                diag.message
            );
        }
        if (res.prog) {
            DumpVisitor visitor{ out };
            res.prog->VisitChildren(visitor);

            // the optimizer should also give the same tree
            OptimizeGscAst(*res.prog, res.diagnostics);
            out += "-- optimized\n";
            DumpVisitor optimized{ out };
            res.prog->VisitChildren(optimized);
        }
    }

    std::ofstream os{ outFile, std::ios::binary };
    os.write(out.data(), (std::streamsize)out.size());
    WARN(
        std::format(
            "{} files, {} bytes, {} with syntax errors, ParseGscAst total {:.1f} ms, dump {} bytes",
            files.size(),
            bytes,
            withErrors,
            parseMs,
            out.size()
        )
    );
    CHECK(!files.empty());
}
