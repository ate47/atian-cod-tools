#include <includes.hpp>
#include <core/extension/acef.hpp>
#include <core/extension/acef_opaque_strings.hpp>
#include <utils/compress_utils.hpp>
#include <compatibility/xensik_gscbin.hpp>
#include <core/bytebuffer.hpp>
#include <rapidcsv.h>
#include "gsc_iw.hpp"

namespace tool::gsc::iw {
    const char* GetOpaqueStringForVm(uint64_t vm, uint32_t str, bool useDefault) {
        return core::acef::opaque_strings::GetOpaqueStringForVm(vm, str, useDefault);
    }

    const char* GetMethodForVm(uint64_t vm, uint32_t str, bool useDefault) {
        return core::acef::opaque_strings::GetMethodForVm(vm, str, useDefault);
    }

    const char* GetFunctionForVm(uint64_t vm, uint32_t str, bool useDefault) {
        return core::acef::opaque_strings::GetFunctionForVm(vm, str, useDefault);
    }
} // namespace tool::gsc::iw
namespace {
    int acef_gscopaque(int argc, const char* argv[]) {
        if (tool::NotEnoughParam(argc, 4))
            return tool::BAD_USAGE;

        tool::gsc::opcode::VMId vmid{ tool::gsc::opcode::VMOf(argv[2]) };
        std::filesystem::path tsv{ argv[3] };
        std::filesystem::path output{ argv[4] };
        const char* type{ argv[5] };
        utils::compress::CompressionAlgorithm alg{ tool::NotEnoughParam(argc, 5)
                                                       ? core::acef::DEFAULT_COMPRESS
                                                       : utils::compress::GetConfigName(argv[6]) };

        if (!vmid) {
            LOG_ERROR("Can't find vm for name {}", argv[2]);
            return tool::BASIC_ERROR;
        }

        std::string buffer{};

        if (!utils::ReadFile(tsv, buffer)) {
            LOG_WARNING("Can't read hash csv {}", tsv.string());
            return tool::BASIC_ERROR;
        }

        rapidcsv::Document doc{};

        std::stringstream stream{ buffer };

        doc.Load(stream, rapidcsv::LabelParams(-1, -1), rapidcsv::SeparatorParams('\t'));

        if (doc.GetColumnCount() < 2) {
            LOG_WARNING("Can't read string tsv {}: invalid file", tsv.string());
            return tool::BASIC_ERROR;
        }

        std::vector<core::acef::opaque_strings::OpaqueString> strings{};

        for (size_t i = 0; i < doc.GetRowCount(); i++) {
            const std::string id{ doc.GetCell<std::string>(0, i) };
            const std::string value{ doc.GetCell<std::string>(1, i) };

            try {
                uint32_t idx{ (uint32_t)utils::ParseFormatInt(id.c_str()) };
                strings.emplace_back(idx, value);
            } catch (...) {
            }
        }

        core::memory_allocator::MemoryAllocator alloc{};
        core::acef::AcefBlock block{
            core::acef::opaque_strings::CreateACEFBlockOpaqueStrings(strings.data(), strings.size(), type, vmid, alloc)
        };
        core::acef::CompressACEFBlock(&block, 1, alg, output);

        return tool::OK;
    }
    int gscbin_recompress(int argc, const char* argv[]) {
        if (tool::NotEnoughParam(argc, 2))
            return tool::BASIC_ERROR;

        std::filesystem::path in{ argv[2] };
        std::filesystem::path out{ argv[3] };

        std::vector<byte> buff{};

        if (!utils::ReadFile(in, buff)) {
            LOG_ERROR("Can't read {}", in.string());
            return tool::BASIC_ERROR;
        }
        constexpr size_t headerSize{ sizeof(compatibility::xensik::gscbin::GscBinHeader) };

        compatibility::xensik::gscbin::GscBinHeader* header{
            (compatibility::xensik::gscbin::GscBinHeader*)buff.data()
        };

        if (buff.size() < headerSize || buff.size() < header->compressedLen + header->bytecodeLen + headerSize) {
            LOG_ERROR("bad file size");
            return tool::BASIC_ERROR;
        }

        byte* bufferComp{ header->GetBuffer() };

        auto bufferDecomp{ std::make_unique<byte[]>(header->len) };

        int r{ utils::compress::Decompress2(
            utils::compress::COMP_ZLIB,
            bufferDecomp.get(),
            header->len,
            bufferComp,
            header->compressedLen
        ) };

        if (r <= 0) {
            LOG_ERROR("Can't decompress data {}", utils::compress::DecompressResultName(r));
            return tool::BASIC_ERROR;
        }

        constexpr utils::compress::CompressionAlgorithm alg =
            utils::compress::COMP_ZLIB | utils::compress::COMP_HIGH_COMPRESSION;

        size_t bufferTmpLen{ utils::compress::GetCompressSize(alg, header->len) };
        auto bufferNewComp{ std::make_unique<byte[]>(bufferTmpLen) };

        size_t comp{ bufferTmpLen };
        if (!utils::compress::Compress(alg, bufferNewComp.get(), &comp, bufferDecomp.get(), header->len)) {
            LOG_ERROR("Can't compress data");
            return tool::BASIC_ERROR;
        }

        {
            std::filesystem::create_directories(out.parent_path());
            utils::OutFileCE os{ out, true, std::ios::binary };
            compatibility::xensik::gscbin::GscBinHeader nh;

            nh.Magic() = compatibility::xensik::gscbin::GSCBIN_MAGIC;
            nh.bytecodeLen = header->bytecodeLen;
            nh.len = header->len;
            nh.compressedLen = (uint32_t)comp;

            // write header
            utils::WriteValue(os, &nh, sizeof(nh));
            utils::WriteValue(os, bufferNewComp.get(), comp);
            utils::WriteValue(os, header->GetByteCode(), header->bytecodeLen);
        }

        LOG_INFO(
            "done in {} {}B -> {}B ({}% saved)",
            out.string(),
            header->compressedLen,
            comp,
            100 - (int64_t)(100 * comp / header->compressedLen)
        );

        return tool::OK;
    }

    ADD_TOOL(
        acef_gscopaque, "gsc", " [vm] [strings] [output] [type] (compress=zstd)",
        "compile gscbin strings tsv file to acef file", acef_gscopaque
    );
    ADD_TOOL(gscbin_recompress, "gsc", " [in] [out]", "recompress gscbin files", gscbin_recompress);
} // namespace