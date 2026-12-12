#include <includes.hpp>
#include <tools/fastfile/handlers/handler_game_bo7.hpp>
#include <tools/gsc/gsc_decompiler.hpp>

namespace {
    using namespace fastfile::handlers::bo7;
    using namespace tool::bo7;

    struct GscObj {
        XHash64 name;
        uint32_t len;
        byte* buffer;
    };
    static_assert(sizeof(GscObj) == 0x18);
    struct GscGdb {
        XHash64 name;
        uint32_t len;
        byte* buffer;
    };
    static_assert(sizeof(GscGdb) == 0x18);

    const char* LookupLocalizedImpl(uint64_t hash) { return fastfile::GetCurrentOptions().GetTranslation(hash); }

    class ImplWorker : public Worker {
        using Worker::Worker;

        void PreLoadWorker(fastfile::FastFileContext* ctx) override {
            if (!ctx) {
                return; // no global
            }

            const char* gamemodes[]{ "mp", "zm", "sp" };

            const char* names[][2]{ { "", "" },      { "", "_fx" },    { "", "_lighting" }, { "", "_precache" },
                                    { "", "_code" }, { "", "_audio" }, { "gen/", "_art" } };

            for (const char* gamemode : gamemodes) {
                for (auto& [prefix, suffix] : names) {
                    const char* str{
                        utils::va("scripts/%s/maps/%s/%s%s%s.gsc", gamemode, ctx->ffname, prefix, ctx->ffname, suffix)
                    };
                    hashutils::AddPrecomputed(hash::HashIWAsset(str), str, true);
                }
            }
        }

        void Unlink(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx, void* ptr) override {
            GscObj* asset{ (GscObj*)ptr };

            std::filesystem::path outFile{ opt.m_output / gamePath / "gscobj" /
                                           std::format("script_{:x}.gscc", asset->name) };

            std::filesystem::create_directories(outFile.parent_path());
            LOG_OPT_INFO("Dump gscobj {} len: 0x{:x}", outFile.string(), asset->len);

            if (!utils::WriteFile(outFile, asset->buffer, asset->len)) {
                LOG_ERROR("Error when dumping {}", outFile.string());
            }

            if (!opt.disableScriptsDecomp) {
                tool::gsc::GscDecompilerGlobalContext gdctx{};

                std::filesystem::path outSourceGDB{ opt.m_output / gamePath / "source" / "gdb" };
                std::string outSourceGDBStr{ outSourceGDB.string() };
                gdctx.opt.m_generateGdbData = true;
                gdctx.opt.m_generateGdbBaseData = false;
                gdctx.opt.m_dbgOutputDir = outSourceGDBStr.data();
                gdctx.opt.m_platform = tool::gsc::opcode::PLATFORM_PC;
                gdctx.opt.m_dcomp = true;
                std::filesystem::path outSource{ opt.m_output / gamePath / "source" };
                std::string outSourceStr{ outSource.string() };
                gdctx.opt.m_outputDir = outSourceStr.data();
                gdctx.opt.m_formatter = opt.gscFormatter;
                gdctx.opt.m_noLogs = opt.reducedLogs;
                if (opt.translation) {
                    gdctx.opt.LookupLocalizedFunc = LookupLocalizedImpl;
                }
                gdctx.stringsLoc = GetXStrings();

                int r{ tool::gsc::DecompileGsc(asset->buffer, asset->len, outFile, gdctx) };

                if (r) {
                    LOG_ERROR("Error when decompiling script");
                }
            }
        }
    };

    class ImplWorkerGdb : public Worker {
        using Worker::Worker;

        void Unlink(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx, void* ptr) override {
            GscGdb* asset{ (GscGdb*)ptr };

            std::filesystem::path outFile{ opt.m_output / gamePath / "gscobj" /
                                           std::format("script_{:x}.gsc.gdb", asset->name) };

            std::filesystem::create_directories(outFile.parent_path());
            LOG_OPT_INFO("Dump gscgdb {} len: 0x{:x}", outFile.string(), asset->len);

            if (!utils::WriteFile(outFile, asset->buffer, asset->len)) {
                LOG_ERROR("Error when dumping {}", outFile.string());
            }
        }
    };

    static utils::MapAdder<ImplWorker, SatHashAssetType, Worker> impl{ GetWorkers(),
                                                                       SatHashAssetType::SATH_ASSET_GSCOBJ,
                                                                       sizeof(GscObj) };
    static utils::MapAdder<ImplWorkerGdb, SatHashAssetType, Worker> implGdb{ GetWorkers(),
                                                                             SatHashAssetType::SATH_ASSET_GSCGDB,
                                                                             sizeof(GscGdb) };
} // namespace