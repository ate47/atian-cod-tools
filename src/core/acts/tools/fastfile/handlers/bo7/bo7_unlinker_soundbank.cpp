#include <includes.hpp>
#include <tools/fastfile/handlers/handler_game_bo7.hpp>

namespace {
    using namespace fastfile::handlers::bo7;

    struct SndAcoustics;
    struct SndAsset;
    struct SoundSubmix;
    struct SoundSpeakerMap;
    struct SndFutz;
    struct SoundCone;
    struct SndOcclusionSetting;
    struct SndModifier;

    struct SndAliasInfo {
        SoundSubmix* soundSubmix;
        SoundSpeakerMap* soundSpeakerMap;
        SndFutz* sndFutz;
        SoundCone* soundCone;
        SndOcclusionSetting* sndOcclusionSetting;
        uint64_t unk28;
        SndModifier* sndModifier;
        XHash64 type;
        uint64_t __pad[28];
    };
    static_assert(sizeof(SndAliasInfo) == 0x120);

    struct SndBankAliasText {
        XHash64 subtitles;
        XHash64 character;
        XHash64 animName;
        uint64_t unk18;
    };
    static_assert(sizeof(SndBankAliasText) == 0x20);

    struct SndBankAlias {
        uint64_t unk0;
        SndAliasInfo* info;
        SndBankAliasText* text;
        XHash64 name;
        SndAsset* sndAsset;
        float unk28;
        uint32_t unk2c;
    };
    static_assert(sizeof(SndBankAlias) == 0x30);

    struct SndBankAliases {
        SndBankAliases* unk0;
        SndBankAliases* unk8;
        SndBankAlias* aliases;
        XHash64 name;
        uint64_t unk20;
        uint64_t unk28;
        uint32_t unk30;
        uint16_t count;
        uint16_t unk3a;
        uint64_t unk38;
        uint64_t unk40;
    };
    static_assert(sizeof(SndBankAliases) == 0x48);

    struct SndBank {
        XHash64 name;
        XHash64 unk8;
        XHash64 language;
        XHash64 type;
        SndBankAliases* aliases;
        uint64_t sndMusicSets;
        uint32_t sndMusicSetsCount;
        uint32_t count;
        uint64_t unk44;
    };
    static_assert(sizeof(SndBank) == 0x40);

    class ImplWorker : public Worker {
        bool isTransient;

      public:
        void PreLoadWorker(fastfile::FastFileContext* ctx) override {

            // todo: add all languages
            const char* languages[]{
                "ens", "deu", "eng", "fra", "ita", "jp",  "jpf", "jpp", "kop",
                "pop", "por", "rup", "sch", "scp", "sna", "spa", "tch",
            };
            const char* types[]{ "all", "english", "french" };
            if (!ctx) {
                for (auto& type : types) {
                    hashutils::AddPrecomputed(hash::Hash64A(type), type, true, false);
                }
                for (auto& language : languages) {
                    hashutils::AddPrecomputed(hash::Hash64A(language), language, true, false);
                }
                return;
            }

            for (auto& type : types) {
                const char* str{ utils::va("%s.%s", ctx->ffname, type) };
                hashutils::AddPrecomputed(hash::HashIWAsset(str), str, true);
                const char* str2{ utils::va("merged_%s.%s", ctx->ffname, type) };
                hashutils::AddPrecomputed(hash::HashIWAsset(str2), str2, true);
            }
        }

        ImplWorker(bool isTransient) : Worker(sizeof(SndBank)), isTransient(isTransient) {};

        void Unlink(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx, void* ptr) override {
            SndBank* asset{ (SndBank*)ptr };
            HandlerJsonWriter json{};

            bool anyTranslation{};

            json.BeginObject();

            json.WriteFieldValueXHash("name", asset->name);
            json.WriteFieldValueXHash("unk8", asset->unk8);
            json.WriteFieldValueXHash("language", asset->language);
            json.WriteFieldValueXHash("type", asset->type);

            if (asset->aliases) {
                json.WriteFieldNameString("aliases");
                json.BeginArray();
                for (size_t i = 0; i < asset->count; i++) {
                    SndBankAliases* aliases{ &asset->aliases[i] };

                    json.BeginObject();

                    json.WriteFieldValueXHash("name", aliases->name);

                    if (aliases->aliases) {
                        json.WriteFieldNameString("aliases");
                        json.BeginArray();
                        for (size_t j = 0; j < aliases->count; j++) {
                            SndBankAlias* alias{ &aliases->aliases[j] };
                            json.BeginObject();
                            json.WriteFieldValueXHash("name", alias->name);
                            json.WriteFieldValueXAsset("sndAsset", SATH_ASSET_SNDASSET, alias->sndAsset);
                            if (opt.testDump) {
                                json.WriteFieldValueUnknown("alias:unk0", alias->unk0);
                                json.WriteFieldValueNumber("alias:unk30", alias->unk28);
                                json.WriteFieldValueUnknown("alias:unk34", alias->unk2c);
                            }

                            if (alias->info) {
                                SndAliasInfo* info{ alias->info };

                                json.WriteFieldValueXHash("type", info->type);
                                json.WriteFieldValueXAsset("soundSubmix", SATH_ASSET_SOUNDSUBMIX, info->soundSubmix);
                                json.WriteFieldValueXAsset(
                                    "soundSpeakerMap",
                                    SATH_ASSET_SOUNDSPEAKERMAP,
                                    info->soundSpeakerMap
                                );
                                json.WriteFieldValueXAsset("sndFutz", SATH_ASSET_SNDFUTZ, info->sndFutz);
                                json.WriteFieldValueXAsset("soundCone", SATH_ASSET_SOUNDCONE, info->soundCone);
                                json.WriteFieldValueXAsset(
                                    "sndOcclusionSetting",
                                    SATH_ASSET_SNDOCCLUSIONSETTING,
                                    info->sndOcclusionSetting
                                );
                                json.WriteFieldValueXAsset("sndModifier", SATH_ASSET_SNDMODIFIER, info->sndModifier);

                                if (opt.testDump) {
                                    // vector and data shits
                                    json.WriteFieldValueUnknown("alias.info.unk28", info->unk28);
                                    for (size_t i = 0; i < ACTS_ARRAYSIZE(info->__pad); i++) {
                                        json.WriteFieldValueUnknown(
                                            utils::va("alias.info.unk%02x", i * 8 + offsetof(SndAliasInfo, __pad)),
                                            info->__pad[i]
                                        );
                                    }
                                }
                            }
                            if (alias->text) {
                                if (alias->text->subtitles) {
                                    json.WriteFieldValueString("subtitles", opt.GetTranslation(alias->text->subtitles));
                                    anyTranslation = true;
                                }
                                if (alias->text->character) {
                                    json.WriteFieldValueString("character", opt.GetTranslation(alias->text->character));
                                    anyTranslation = true;
                                }
                                json.WriteFieldValueXHash("animName", alias->text->animName);

                                if (opt.testDump) {
                                    json.WriteFieldValueNumber("alias.text.unk18", alias->text->unk18);
                                }
                            }
                            json.EndObject();
                        }

                        json.EndArray();
                    }

                    json.EndObject();
                }
                json.EndArray();
            }

            json.EndObject();

            const char* type{ isTransient ? "banktransient" : "bank" };
            std::filesystem::path outFile{ opt.m_output / gamePath / "source" / "tables" / "sound" / type / ctx.ffname /
                                           std::format("{}.json", hashutils::ExtractTmp("file", asset->name)) };
            std::filesystem::create_directories(outFile.parent_path());
            LOG_OPT_INFO("Dump sound{} {}", type, outFile.string());

            if (!json.WriteToFile(outFile)) {
                LOG_ERROR("Error when dumping {}", outFile.string());
            }

            if (opt.translation && anyTranslation) {
                std::filesystem::path outDialogs{ outFile };
                outDialogs.replace_extension(".txt");

                LOG_OPT_INFO("Dump sound{} {}", type, outDialogs.string());

                utils::OutFileCE os{ outDialogs };
                if (!os) {
                    LOG_ERROR("Error when dumping {}", outDialogs.string());
                    return;
                }

                os << "(#name,#sndAsset) Character : Text\n";

                if (asset->aliases) {
                    for (size_t i = 0; i < asset->count; i++) {
                        SndBankAliases* aliases{ &asset->aliases[i] };
                        if (aliases->aliases) {
                            for (size_t j = 0; j < aliases->count; j++) {
                                SndBankAlias* alias{ &aliases->aliases[j] };
                                if ((!alias->text->subtitles && !alias->text->character))
                                    continue; // invalid

                                if (alias->text) {
                                    os << "("
                                       << "#" << hashutils::ExtractTmp("hash", alias->name) << "/#"
                                       << hashutils::ExtractTmp(
                                              "hash",
                                              GetXAssetName(SATH_ASSET_SNDASSET, alias->sndAsset)
                                          )
                                       << ") " << opt.GetTranslation(alias->text->character) << " : "
                                       << opt.GetTranslation(alias->text->subtitles) << "\n";
                                }
                            }
                        }
                    }
                }
            }
        }
    };

    static utils::MapAdder<ImplWorker, HandlerHashedAssetType, Worker> impl{ GetWorkers(),
                                                                             SATH_ASSET_SOUNDBANK,
                                                                             false };
    static utils::MapAdder<ImplWorker, HandlerHashedAssetType, Worker> implt{ GetWorkers(),
                                                                              SATH_ASSET_SOUNDBANKTRANSIENT,
                                                                              true };
} // namespace