#include <includes.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast.hpp>
#include <tools/gsc/compiler/gsc_compiler_ast_optimizer.hpp>
#include <tools/gsc/compiler/gsc_compiler_grammar.hpp>
#include <tools/gsc/compiler/gsc_compiler_parser_ast.hpp>
#include <tools/gsc/compiler/gsc_compiler_script_object.hpp>
#include <tools/gsc/gsc_compiler.hpp>
#include <utils/data_utils.hpp>

/*
 * GSC compiler using an AST.
 *
 * The source is preprocessed, parsed with the ANTLR grammar and converted to an AST (gsc_compiler_ast.cpp), the AST is
 * then compiled into the assembly nodes used by the CompileObject/FunctionObject
 * (compiler/gsc_compiler_parser_ast.cpp). Use '--ast' with gscc to use it.
 */
namespace tool::gsc::compiler {
    using namespace tool::gsc::opcode;
    using namespace tool::gsc::ast;

    void CompileGsc2(const std::vector<std::filesystem::path>& files, std::vector<byte>& data, CompilerConfig& config) {
        VmInfo* vmInfo{ config.GetVm() };
        InputInfo info{};
        for (const std::filesystem::path& file : files) {
            if (!info.container.AppendFile(file)) {
                throw std::runtime_error(std::format("Can't read file '{}'", file.string()));
            }
        }

        core::preprocessor::PreProcessorOption& popt = config.processorOpt;
        for (const std::filesystem::path& file : files) {
            // the #insert are relative to the working directory or to the directory of the file
            popt.insertSearchPaths.push_back(std::filesystem::absolute(file).parent_path());
        }
        popt.AddDefine("_SUPPORTS_GCSC");
        if (config.detourType) {
            popt.AddDefine("_SUPPORTS_DETOURS");
        }
        popt.AddDefine(utils::UpperCase(utils::va("_%s", vmInfo->codeName)));
        popt.AddDefine(utils::MapString(utils::va("_%s", PlatformName(config.platform)), [](char c) -> char {
            return isspace(c) ? '_' : std::toupper(c);
        }));

        if (tool::gsc::opcode::HasOpCode(config.vm, config.platform, OPCODE_T8C_GetLazyFunction)) {
            popt.AddDefine("_SUPPORTS_LAZYLINK");
        }

        if (config.clientScript) {
            popt.AddDefine("_CSC");
        } else {
            popt.AddDefine("_GSC");
        }

        if (!popt.ApplyPreProcessor(
                info.container.data,
                [&info](core::logs::loglevel lvl, size_t line, const std::string& message) {
                    info.container.PrintLineMessage(lvl, line, 0, message);
                }
            )) {
            throw std::runtime_error("Error when applying preprocessor on data");
        }

        if (config.preprocOutput) {
            *config.preprocOutput = info.container.data;
        }

        LOG_TRACE("Parse AST");

        // names of the VM used to resolve the variables, the unknown names are reported by the compiler
        AstResolveContext resolveContext{};
        for (std::pair<const uint64_t, GlobalVariableDef>& global : vmInfo->globalvars) {
            resolveContext.AddGlobal(global.second.name);
        }
        for (std::pair<const uint64_t, FunctionOperator>& op : vmInfo->opFuncs) {
            if (op.second.HasFlag(VPFD_UNPACK)) {
                resolveContext.AddUnpackOperator(op.second.name);
            }
        }

        auto toAstTypes = [](VmOperatorParamType type) {
            auto of = [](std::initializer_list<AstDataType> types) {
                AstTypeSet set{ AstTypeSet::Empty() };
                for (AstDataType t : types) {
                    set = set.Union(AstTypeSet::Of(t));
                }
                return set;
            };
            switch (type) {
            case VOPT_STRING:
                return of({ ADT_STRING, ADT_XHASH, ADT_XHASH_ASSET, ADT_XHASH_DVAR, ADT_XHASH32, ADT_XHASH_SCR });
            case VOPT_INTEGER:
                return of({ ADT_INTEGER });
            case VOPT_NUMBER:
                return of({ ADT_INTEGER, ADT_FLOAT });
            case VOPT_ARRAY:
                return of({ ADT_ARRAY });
            case VOPT_STRUCT:
                return of({ ADT_STRUCT });
            case VOPT_VECTOR:
                return of({ ADT_VECTOR2, ADT_VECTOR3, ADT_VECTOR4 });
            case VOPT_FUNCTION:
                return of({ ADT_FUNCTION });
            default:
                return AstTypeSet::Any();
            }
        };
        for (std::pair<const uint64_t, FunctionOperator>& op : vmInfo->opFuncs) {
            AstOperatorSignature signature{};
            for (VmOperatorParamType type : op.second.paramTypes) {
                signature.params.push_back(toAstTypes(type));
            }
            signature.variadic = toAstTypes(op.second.variadicType);
            resolveContext.AddOperatorSignature(op.second.name, std::move(signature));
        }

        AstParseResult parsed{ ParseGscAst(info.container.data, &resolveContext) };

        std::function<void()> printDiagnostics = [&info, &parsed]() {
            // sort the diags so we are sure to display they correctly
            std::sort(
                parsed.diagnostics.begin(),
                parsed.diagnostics.end(),
                [](const AstDiagnostic& a, const AstDiagnostic& b) { return a.loc < b.loc; }
            );
            for (const AstDiagnostic& diag : parsed.diagnostics) {
                if (diag.level == AST_DIAG_HINT) {
                    continue; // the hints are only for the editors
                }
                info.container.PrintLineMessage(
                    diag.level == AST_DIAG_ERROR ? core::logs::LVL_ERROR : core::logs::LVL_WARNING,
                    diag.loc.line,
                    diag.loc.column,
                    diag.message
                );
            }
        };

        if (!parsed.prog) {
            printDiagnostics();
            throw std::runtime_error("Can't create the AST");
        }

        if (!config.noOptimizer) {
            LOG_TRACE("Optimize AST");
            OptimizeGscAst(*parsed.prog, parsed.diagnostics, vmInfo);
        }
        printDiagnostics();

        if (HAS_LOG_LEVEL(core::logs::LVL_TRACE)) {
            class AstPrinterReader : public AbstractAstNodeVisitor {
                size_t depth{};

              public:
                void Visit(AstNode& node) override {
                    char depthMark[32];
                    std::memset(depthMark, ' ', sizeof(depthMark));
                    depthMark[std::min(depth, sizeof(depthMark) - 1)] = 0;

                    LOG_TRACE("{}[{}] {}", depthMark, node.types.ToString(), node.ToString());
                    depth++;
                    node.VisitChildren(*this);
                    depth--;
                }
            };

            AstPrinterReader reader;
            parsed.prog->VisitChildren(reader);
        }

        // the syntax errors are in the AST as error nodes, the compilation will fail after the compiler has reported
        // the other errors

        tool::gsc::vm::GscVm* readerBuilder = tool::gsc::vm::GetGscReader(vmInfo->vmMagic);

        if (!readerBuilder) {
            throw std::runtime_error(std::format("No GSC handler available for {}", vmInfo->name));
        }

        std::shared_ptr<tool::gsc::GSCOBJHandler> handler{ readerBuilder->NewHandler(nullptr, 0) };

        CompileObject obj{ config, config.clientScript ? FILE_CSC : FILE_GSC, info, handler };

        LOG_TRACE("Compile AST");

        bool compiled{ CompileAstProg(parsed.prog.get(), obj) };

        if (parsed.syntaxErrors) {
            throw std::runtime_error(std::format("{} syntax error(s) detected, abort", parsed.syntaxErrors));
        }

        if (parsed.HasErrors()) {
            // errors reported by the AST passes (constexpr that aren't constants, hashes that can't be computed, ...)
            throw std::runtime_error("Errors detected in the script, abort");
        }

        if (!compiled) {
            throw std::runtime_error("Error when parsing the object");
        }

        RegisterOpCodesMap();

        if (!obj.Compile(data, config.dbgoutput)) {
            throw std::runtime_error("Error when compiling the object");
        }
    }
} // namespace tool::gsc::compiler
