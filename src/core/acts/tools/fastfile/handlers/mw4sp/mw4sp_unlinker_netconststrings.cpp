#include <includes.hpp>
#include <core/config.hpp>
#include <tools/fastfile/handlers/handler_game_mw4sp.hpp>
#include <tools/fastfile/handlers/bo7/bo7_unlinker_netconststrings.hpp>

namespace {
    using namespace fastfile::handlers::mw4sp;

    union NetConstString {
        const char* str;
        XHash64 hash;
    };

    typedef uint32_t NetConstStringsType;

    enum NetConstStringsSource : byte {
        NCSS_CODE = 0,
        NCSS_GLOBAL = 1,
        NCSS_INGAME = 2,
        NCSS_LEVEL = 3,
        NCSS_UNK4 = 4,
        NCSS_VOID = 5,
    };

    const char* sourceNames[]{
        "code", "global", "ingame", "level", "unk4", "void",
    };

    struct NetConstStrings {
        uint64_t name;
        NetConstStringsType type;
        NetConstStringsSource source;
        bool isHashed;
        uint16_t unk0e;
        bool localized;
        uint32_t stringsCount;
        uint32_t checksum;
        uint32_t unk1c;
        NetConstString* strings;
    };
    static_assert(sizeof(NetConstStrings) == 0x28);

    class ImplWorker : public Worker {
        using Worker::Worker;

        void PreLoadWorker(fastfile::FastFileContext* ctx) override {
            fastfile::handlers::bo7::netconststrings::InitHashes(ctx ? ctx->ffname : nullptr);
        }

        void Unlink(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx, void* ptr) override {
            NetConstStrings* asset{ (NetConstStrings*)ptr };
            HandlerJsonWriter json{};

            json.BeginObject();

            json.WriteFieldValueXHash("name", asset->name);
            json.WriteFieldValueNumber("type", asset->type);
            if (asset->source >= 0 && asset->source < ACTS_ARRAYSIZE(sourceNames)) {
                json.WriteFieldValueString("source", sourceNames[asset->source]);
            } else {
                json.WriteFieldValueNumber<uint32_t>("source", asset->source);
            }
            json.WriteFieldValueBool("isHashed", asset->isHashed);
            json.WriteFieldValueBool("localized", asset->localized);
            json.WriteFieldValueNumber<uint32_t>("checksum", asset->checksum);
            if (opt.testDump) {
                json.WriteFieldValueUnknown("unk0e", asset->unk0e); // empty?
                json.WriteFieldValueUnknown("unk1c", asset->unk1c); // empty?
            }

            json.WriteFieldNameString("strings");
            json.BeginArray();
            if (asset->isHashed) {
                for (size_t i = 0; i < asset->stringsCount; i++) {
                    json.WriteValueHash(asset->strings[i].hash);
                }
            } else {
                for (size_t i = 0; i < asset->stringsCount; i++) {
                    json.WriteValueString(asset->strings[i].str);
                }
            }
            json.EndArray();
            json.EndObject();

            std::filesystem::path outFile{ opt.m_output / gamePath / "source" / "tables" / "netconststrings" /
                                           fastfile::GetCurrentContext().ffname /
                                           std::format("{}.json", hashutils::ExtractTmp("file", asset->name)) };
            std::filesystem::create_directories(outFile.parent_path());
            LOG_OPT_INFO("Dump netconststrings {}", outFile.string());

            if (!json.WriteToFile(outFile)) {
                LOG_ERROR("Error when dumping {}", outFile.string());
            }
        }
    };

    static utils::MapAdder<ImplWorker, SatHashAssetType, Worker> impl{ GetWorkers(),
                                                                       SatHashAssetType::SATH_ASSET_NETCONSTSTRINGS,
                                                                       sizeof(NetConstStrings) };
} // namespace