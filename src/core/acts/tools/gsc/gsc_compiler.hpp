#pragma once
#include <tools/gsc/gsc.hpp>
#include <core/preprocessor.hpp>

namespace tool::gsc::compiler {
    enum DetourType { DETOUR_UNKNOWN = 0, DETOUR_GSIC, DETOUR_ACTS };

    struct CompilerConfig {
        bool clientScript{};
        const char* name{};
        const char* fileName{};
        tool::gsc::opcode::Platform platform{ tool::gsc::opcode::PLATFORM_PC };
        tool::gsc::opcode::VMId vm{ tool::gsc::opcode::VMI_UNKNOWN };
        std::filesystem::path baseDir{};
        DetourType detourType{ DETOUR_UNKNOWN };
        int32_t checksum{};
        bool noDefaultChecksum{};
        bool computeDevOption{};
        bool obfuscate{};
        bool defineAsConstExpr{};
        bool noDevCallInline{};
        bool useModToolOpCodes{};
        // use the AST compiler (gsc_compiler2) instead of the parse tree compiler
        bool useAstCompiler{};
        bool noStringHeader{};
        bool noOptimizer{};
        std::vector<byte>* dbgoutput{};
        core::preprocessor::PreProcessorOption processorOpt{};
        std::string* preprocOutput{};
        std::unordered_map<std::string, std::vector<std::string>>* precache{};
        std::unordered_set<std::string>* hashes{};

        tool::gsc::opcode::VmInfo* GetVm() {
            if (!nfo || nfo->vmMagic != vm) {
                if (!tool::gsc::opcode::IsValidVmMagic(vm, nfo))
                    throw std::runtime_error("Can't find VM");
            }
            return nfo;
        }

      private:
        tool::gsc::opcode::VmInfo* nfo{};
    };

    void CompileGsc(const std::vector<std::filesystem::path>& files, std::vector<byte>& data, CompilerConfig& cfg);
    /*
     * Compile the files by building an AST (gsc_compiler2.cpp), same behavior as CompileGsc
     */
    void CompileGsc2(const std::vector<std::filesystem::path>& files, std::vector<byte>& data, CompilerConfig& cfg);
    inline void CompileGsc(const std::filesystem::path& file, std::vector<byte>& data, CompilerConfig& cfg) {
        std::vector<std::filesystem::path> files{};
        files.emplace_back(file);
        CompileGsc(files, data, cfg);
    }

} // namespace tool::gsc::compiler