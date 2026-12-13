#include <includes.hpp>
#include <game_data.hpp>
#include <games/cod/asset_names.hpp>
#include <tools/fastfile/fastfile_handlers.hpp>
#include <tools/fastfile/fastfile_dump.hpp>
#include <tools/utils/data_utils.hpp>
#include <hook/module_mapper.hpp>
#include <hook/memory.hpp>
#include <hook/error.hpp>
#include <hook/scan_container.hpp>
#include <core/hashes/hash_names.hpp>
#include <decryptutils.hpp>
#include <tools/fastfile/handlers/handler_game_mw4sp.hpp>
#include <tools/fastfile/handlers/handler_iw_common.hpp>
#include <tools/compatibility/scobalula_wnigen.hpp>
#include <xxhash.h>

namespace fastfile::handlers::mw4sp {
    using namespace tool::bo7;
    constexpr bool traceData = true;

    namespace {
        template<size_t offset = 0>
        void EmptyStub() {
            LOG_TRACE("{} EmptyStub<0x{:x}>", hook::library::CodePointer{ _ReturnAddress() }, offset);
        }
        template<size_t offset = 0>
        void ErrorStub() {
            hook::error::DumpStackTraceFrom();
            throw std::runtime_error(
                std::format("{} ErrorStub<0x{:x}>", hook::library::CodePointer{ _ReturnAddress() }, offset)
            );
        }
        template<size_t offset = 0, typename T, T value>
        T ReturnStub() {
            LOG_TRACE("{} ReturnStub<0x{:x}>", hook::library::CodePointer{ _ReturnAddress() }, offset);
            return value;
        }

        struct Asset {
            union {
                HandlerHashedAssetType hash;
                HandlerAssetType id;
            } type;
            void* handle;
        };

        struct XBlock {
            byte* data;
            uint64_t size;
        };

        struct AssetList {
            uint32_t stringsCount;
            bool stringsLoaded;
            const char** strings;
            uint32_t assetsCount;
            uint32_t assetsLoaded;
            uint32_t* unk10;
            uint32_t unk10_count;
            Asset* assets;
        };
        static_assert(sizeof(AssetList) == 0x30);

        enum XFileBlock : int {
            XFILE_BLOCK_MEMMAPPED = 11,
            XFILE_BLOCK_VIRTUAL = 15,
            XFILE_BLOCK_COUNT = 16,
        };
        struct HashRef {
            HashRef* next;
            uint64_t name;
            void* value;
        };

        struct DBLoadCtxRewind {
            uint64_t unk0;
            uint64_t unk8;
            HashRef* freeHead;
            uint64_t unk18;
            uint64_t unk20;
            uint64_t unk28;
            uint64_t unk30;
            HashRef** hashedRefs;
            uint64_t numBlocks;
            uint64_t numRefs;
        };

        struct XZoneTemporaryLoadData {
            byte __pad[101752];
            XBlock xblocks[16];
            uint64_t unk14dc8;
            DBLoadCtxRewind* rewind;
            uint64_t unk14dd8;
            uint64_t unk14de0;
            uint64_t unk14de8;
        };
        static_assert(sizeof(XZoneTemporaryLoadData) == 0x18ea0);
        constexpr size_t rewindOffset = offsetof(XZoneTemporaryLoadData, rewind);
        static_assert(rewindOffset == 0x18E80);

        constexpr size_t numHashBlocks = 0x100;
        constexpr size_t numHashBlocksAlloc = numHashBlocks * 0x400;

        struct XZoneMemory {
            byte __pad0[120];
            XZoneTemporaryLoadData* tempData;
            uint64_t unk80;
            uint64_t unk88;
            uint64_t unk90;
        };

        struct DBLoadCtxData {
            byte __pad[392];
            XFileBlock streamPosIndex;
            uint32_t unk194;
            byte __pad198[1080];
            XZoneTemporaryLoadData* tempData;
            XZoneMemory* zoneMemory;
            uint64_t unk5d8;
            uint32_t unk5e0;
            byte __pad5e4[2795];
            uint32_t unk1008;
            uint64_t unk1010;
            uint64_t unk1018;
            uint64_t unk1020;
            uint64_t unk1028;
            uint64_t unk1030;
            byte __safepad0[0x100];
            XZoneTemporaryLoadData _allocTempData{};
            byte __safepad1[0x100];
            DBLoadCtxRewind _allocRewind{};
            byte __safepad2[0x100];
            HashRef* _allocHashRefsStarts[numHashBlocks];
            HashRef _allocHashRefs[numHashBlocksAlloc];
            byte __safepad3[0x100];
        };

        struct DBLoadCtx;
        struct DBLoadCtxVT {
            void (*unk0)(DBLoadCtx* ctx, byte a1);
            void*(__fastcall* AllocStreamPos)(DBLoadCtx* ctx, int align);
            void(__fastcall* PushStreamPos)(DBLoadCtx* ctx, XFileBlock type);
            void(__fastcall* PopStreamPos)(DBLoadCtx* ctx);
            void(__fastcall* PreAssetRead)(DBLoadCtx* ctx, HandlerAssetType type);
            void(__fastcall* PostAssetRead)(DBLoadCtx* ctx);
        };

        struct DBLoadCtx {
            DBLoadCtxVT* __vtb;
            DBLoadCtxData data;
        };

        union LoadStreamObjectData;

        struct LoadStreamObjectVtable {
            bool(__fastcall* LoadStream)(
                LoadStreamObjectData* that, DBLoadCtx* context, bool* atStreamStart, void** data, int64_t* len
            );
            void(__fastcall* copy2)(LoadStreamObjectData* that);
            void(__fastcall* copy3)(LoadStreamObjectData* that);
            void(__fastcall* f4)(LoadStreamObjectData* that);
            void(__fastcall* nulled)(LoadStreamObjectData* that);
        };

        union LoadStreamObjectData {
            struct {
                bool (*LoadStream)(DBLoadCtx* ctx, bool atStreamStart, void* ptr, size_t len);
                uint64_t unk08;
                uint64_t unk10;
                uint64_t unk18;
            } loadStream;
        };
        static_assert(sizeof(LoadStreamObjectData) == 0x20);
        struct LoadStreamObject {
            LoadStreamObjectVtable* __vtb;
            LoadStreamObjectData data;
        };

        struct AssetPoolInfo {
            uint32_t itemSize;
            uint32_t unk4;
            uint32_t unk8;
            uint32_t unkc;
            uint64_t(__fastcall* GetAssetName)(void* header);
            const char*(__fastcall* GetAssetNameString)(void* header);
            void(__fastcall* SetAssetName)(void* header, uint64_t name, const char* strName);
            byte unk28;
            byte unk29;
        };
        static_assert(sizeof(AssetPoolInfo) == 0x30);

        bool
        LoadStreamImpl(LoadStreamObjectData* that, DBLoadCtx* context, bool* atStreamStart, void** data, int64_t* len);
        void ErrorStub(LoadStreamObjectData* that) {
            throw std::runtime_error(
                std::format("Error loadstream {}", hook::library::CodePointer{ _ReturnAddress() })
            );
        }
        void DBLoadCtxUnk0(DBLoadCtx* ctx, byte a1) {
            throw std::runtime_error(std::format("DBLoadCtxUnk0 {}", hook::library::CodePointer{ _ReturnAddress() }));
        }
        void* AllocStreamPos(DBLoadCtx* ctx, int align);
        void PushStreamPos(DBLoadCtx* ctx, XFileBlock type);
        void PopStreamPos(DBLoadCtx* ctx);
        void PreAssetRead(DBLoadCtx* ctx, HandlerAssetType type);
        void PostAssetRead(DBLoadCtx* ctx);

        LoadStreamObjectVtable dbLoadStreamVTable{ LoadStreamImpl, ErrorStub, ErrorStub, ErrorStub, ErrorStub };
        DBLoadCtxVT dbLoadCtxVTable{ DBLoadCtxUnk0, AllocStreamPos, PushStreamPos,
                                     PopStreamPos,  PreAssetRead,   PostAssetRead };

        struct XStringOutCTX {
            std::filesystem::path path;
            std::map<std::string, std::unordered_set<uint64_t>> map{};
        };

        struct {
            void (*Load_Asset)(DBLoadCtx* ctx, bool atStreamStart, Asset* asset){};
            void (*DB_LoadStringList)(DBLoadCtx* ctx, bool atStreamStart, AssetList* list){};
            void (*DB_LoadUnkList)(DBLoadCtx* ctx, bool atStreamStart, void* list){};
            LoadStreamObject* loadStreamObj{};
            AssetPoolInfo* poolInfo{};
            fastfile::FastFileOption* opt{};
            fastfile::FastFileContext* ctx{};
            core::bytebuffer::ByteBuffer* reader{};

            size_t lastBlockCount{};
            HandlerHashedAssetType assetLoadStack[0x100];
            size_t assetLoadStackTop{};
            XFileBlock streamPosStack[64]{};
            int streamPosStackIndex{};
            size_t loaded{};
            std::unique_ptr<DBLoadCtx> loadCtx{};
            core::memory_allocator::MemoryAllocator allocator{};

            std::unordered_map<HandlerHashedAssetType, std::unordered_map<uint64_t, void*>> linkedAssets{};
            AssetList assets{};
            std::unordered_map<uint64_t, uint32_t> scrStringMap{};
            std::vector<const char*>* xstringLocs{};
            std::unique_ptr<XStringOutCTX> xstrOutGlb{};
            games::cod::asset_names::AssetNames<HandlerHashedAssetType, HandlerAssetType> assetNames{ PoolId };
            core::hashes::names::NamesStore namesStore{ [](const char* name) -> uint64_t {
                return hash::HashIWAsset(name);
            } };
            utils::OutFileCE* outAsset{};
            utils::OutFileCE* outLoadedStrings{};
        } gcx{};

        void AddBootsLimitAssetNames() {
            for (size_t i = 0; i < gcx.assetNames.TypesCount(); i++) {
                const char* n{ gcx.assetNames.GetTypeName((HandlerAssetType)i) };
                if (!n)
                    continue;
                uint64_t h{ hash::Hash64A(n, 0xDA800D9CA00C6B4FULL, 0x100000001B3) };
                n = hashutils::AddPrecomputed(h, n, true);
            }
        }

        void DB_SkipXFile(DBLoadCtx* context, int64_t len) {
            LOG_TRACE("DB_SkipXFile({}) {}", len, hook::library::CodePointer{ _ReturnAddress() });

            if (!gcx.reader->CanRead(len)) {
                hook::error::DumpStackTraceFrom();
            }
            gcx.reader->Skip(len);
        }

        void DB_ReadXFile(DBLoadCtx* context, void* ptr, int64_t len) {
            LOG_TRACE(
                "DB_ReadXFile({}, {}) {} (loc=0x{:x})",
                ptr,
                len,
                hook::library::CodePointer{ _ReturnAddress() },
                gcx.reader->Loc()
            );
            if (!gcx.reader->CanRead(len)) {
                hook::error::DumpStackTraceFrom();
            }
            gcx.reader->Read(ptr, len);

            if constexpr (traceData) {
                size_t s{ std::min<size_t>(len, 0x40 * 8) };
                byte* p{ (byte*)ptr };
                while (s > 0) {
                    size_t ss{ std::min<size_t>(s, 0x40) };
                    LOG_TRACE("{:03x} : {}", p - (byte*)ptr, utils::data::AsHex(p, ss));
                    p += ss;
                    s -= ss;
                }
            }
        }

        bool LoadStreamTA(DBLoadCtx* context, bool atStreamStart, void* ptr, int64_t len) {
            LOG_TRACE(
                "LoadStreamTA({}, {}, {}) {}",
                atStreamStart,
                ptr,
                len,
                hook::library::CodePointer{ _ReturnAddress() }
            );
            if (!atStreamStart || !len) {
                return true;
            }
            if (!gcx.streamPosStackIndex)
                throw std::runtime_error("empty streampos stack");

            XFileBlock block{ gcx.streamPosStack[gcx.streamPosStackIndex - 1] };

            if (block == XFILE_BLOCK_MEMMAPPED) {
                return false;
            } else {
                DB_ReadXFile(context, ptr, len);
                return true;
            }
        }

        void Load_String(DBLoadCtx* context, char** pstr) {
            LOG_TRACE("Load_String({}) {}", (void*)pstr, hook::library::CodePointer{ _ReturnAddress() });
            char* str{ *pstr };
            do {
                gcx.reader->Read(str, 1);
            } while (*str++);
            char* decr{ acts::decryptutils::DecryptString(*pstr) };
            if (gcx.outLoadedStrings) {
                *gcx.outLoadedStrings << decr << "\n";
            }
            std::memcpy(*pstr, decr, std::strlen(decr) + 1);
            if (gcx.xstringLocs)
                gcx.xstringLocs->push_back(*pstr);
            if (**pstr == '#') {
                // used for localize dev entries
                hashutils::Add(&(*pstr)[1], true, true);
            }
            hashutils::Add(*pstr, true, true);
        }

        void Load_CustomScriptString(DBLoadCtx* context, uint32_t* pstr) {
            uint32_t low{ *pstr };
            uint32_t high;
            DB_ReadXFile(context, &high, sizeof(high));

            uint64_t strHash{ (uint64_t)low | ((uint64_t)high << 32) };
            if (!strHash) {
                return;
            }
            auto it{ gcx.scrStringMap.find(strHash) };
            if (it == gcx.scrStringMap.end()) {
                LOG_ERROR(
                    "Can't load scr string, bad hash value: {:x}/{}",
                    strHash,
                    hashutils::ExtractTmp("hash", strHash)
                );
                *pstr = 0xFFFFFFFF;
                return;
            } else {
                *pstr = it->second;
            }
        }

        void* AllocStreamPos(DBLoadCtx* ctx, int align) {
            LOG_TRACE("AllocStreamPos({}) {}", align, hook::library::CodePointer{ _ReturnAddress() });
            if (gcx.reader->CanRead(1)) {
                return gcx.reader->Ptr();
            } else {
                static char empty[1];
                return empty;
            }
        }

        void PushStreamPos(DBLoadCtx* ctx, XFileBlock type) {
            LOG_TRACE("PushStreamPos({}) {}", (int)type, hook::library::CodePointer{ _ReturnAddress() });
            gcx.streamPosStack[gcx.streamPosStackIndex++] = type;
        }

        void PopStreamPos(DBLoadCtx* ctx) {
            LOG_TRACE("PopStreamPos() {}", hook::library::CodePointer{ _ReturnAddress() });
            if (!gcx.streamPosStackIndex)
                throw std::runtime_error("Can't pop empty stack");
            gcx.streamPosStackIndex--;
        }

        void PreAssetRead(DBLoadCtx* ctx, HandlerAssetType type) {
            LOG_TRACE(
                "PreAssetRead({}) {}",
                gcx.assetNames.GetTypeName(type),
                hook::library::CodePointer{ _ReturnAddress() }
            );
            if (gcx.assetLoadStackTop == ACTS_ARRAYSIZE(gcx.assetLoadStack)) {
                throw std::runtime_error("PreAssetRead stack overflow");
            }
            gcx.assetLoadStack[gcx.assetLoadStackTop++] = gcx.assetNames.GetHashType(type);
        }

        void PostAssetRead(DBLoadCtx* ctx) {
            LOG_TRACE(
                "PostAssetRead({}) {}",
                gcx.assetLoadStackTop ? PoolName(gcx.assetLoadStack[gcx.assetLoadStackTop - 1]) : "invalid",
                hook::library::CodePointer{ _ReturnAddress() }
            );
            if (!gcx.assetLoadStackTop) {
                throw std::runtime_error("PostAssetRead stack underflow");
            }
            gcx.assetLoadStackTop--;
        }

        bool
        LoadStreamImpl(LoadStreamObjectData* that, DBLoadCtx* context, bool* atStreamStart, void** data, int64_t* len) {
            // redirect to custom version
            LOG_TRACE("LoadStreamImpl() {}", hook::library::CodePointer{ _ReturnAddress() });
            return LoadStreamTA(context, *atStreamStart, *data, *len);
        }

        HandlerAssetType GetMappedTypeStub(HandlerHashedAssetType hash) {
            return gcx.assetNames.GetMappedType(hash)->type;
        }

        void* DB_AddAsset(DBLoadCtx* ctx, HandlerAssetType type, void** handle) {
            HandlerHashedAssetType hashType{ gcx.assetNames.GetHashType(type) };
            uint64_t hash{ GetXAssetName(hashType, handle ? *handle : 0) };
            const char* name{ hashutils::ExtractTmp("hash", hash) };
            const char* poolName{ PoolName(hashType) };
            LOG_DEBUG("DB_AddAsset({}, '{}') {}", poolName, name, hook::library::CodePointer{ _ReturnAddress() });
            size_t itemSize{ gcx.poolInfo[type].itemSize };
            if (gcx.opt->workflow == FFW_READER)
                *(gcx.outAsset) << "\n" << poolName << ",#" << name;

            if (handle && *handle) {
                gcx.linkedAssets[hashType][hash] = *handle;
            }

            fastfile::AddAssetHeader(hash, handle, type, itemSize);

            if (handle &&
                !(gcx.opt->noAssetDump || !gcx.assetNames.ShouldHandle(type) || !gcx.namesStore.Contains(hash, true))) {

                std::unordered_map<HandlerHashedAssetType, Worker*>& map{ GetWorkers() };
                auto it{ map.find(hashType) };
                if (it != map.end()) {
                    if (it->second->assetSize != itemSize) {
                        LOG_ERROR(
                            "Can't check size of asset entry {}({}): 0x{:x} != 0x{:x}",
                            gcx.assetNames.GetTypeName(type),
                            (int)type,
                            it->second->assetSize,
                            itemSize
                        );
                    } else if (!it->second->graphic || gcx.opt->graphic) {
                        it->second->Unlink(*gcx.opt, *gcx.ctx, *handle);
                    }
                }
            }

            return handle ? *handle : nullptr;
        }

        void* DB_AddAssetRef(HandlerAssetType type, uint64_t name, const char* strName, int a4) {
            LOG_DEBUG(
                "DB_AddAssetRef({}, '{}', {}) {}",
                gcx.assetNames.GetTypeName(type),
                strName ? strName : hashutils::ExtractTmp("hash", name),
                a4,
                hook::library::CodePointer{ _ReturnAddress() }
            );
            HandlerHashedAssetType hashType{ gcx.assetNames.GetHashType(type) };
            auto it{ gcx.linkedAssets[hashType].find(name) };
            if (it != gcx.linkedAssets[hashType].end()) {
                return it->second;
            }
            // create a fake asset
            void* asset{ gcx.allocator.Alloc(gcx.poolInfo[type].itemSize) };
            gcx.poolInfo[type].SetAssetName(asset, name, hashutils::ExtractPtr(name));
            gcx.linkedAssets[hashType][name] = asset;
            return asset;
        }

        uint32_t* Unk_Align_Ret(DBLoadCtx* ctx) {
            static uint32_t data{};
            return &data;
        }

        // I am not sure about the purpose of these, it seems like they want to store the references, but by ignoring
        // them it works
        bool DB_LoadRewindRef(
            uint64_t id, unsigned __int16 a2, bool isNoRef, void** pHandle, bool* p_canHaveOffset, byte* p_type,
            uint64_t* a7, uint64_t* a8
        ) {
            LOG_TRACE("DB_LoadRewindRef(0x{:x}) {}", id, hook::library::CodePointer{ _ReturnAddress() });
            return false;
        }
        void* DB_AllocRewindRef(__int64 a1, __int64 a2, __int64 a3) {
            LOG_TRACE("DB_AllocRewindRef(0x{:x}) {}", a1, hook::library::CodePointer{ _ReturnAddress() });
            return 0;
        }
        void DB_SaveRewindRef(
            uint64_t id, void* ref, unsigned __int8 memoryType, __int64 loc, unsigned __int8 a5, bool isNoRef,
            unsigned __int16 a7
        ) {
            LOG_TRACE("DB_SaveRewindRef(0x{:x}, {}) {}", id, ref, hook::library::CodePointer{ _ReturnAddress() });
        }

        size_t GetRva(void* loc) {
            hook::library::Library library{ hook::library::GetLibraryInfo(loc) };
            if (!library) {
                return 0;
            }
            return (size_t)((byte*)loc - (byte*)*library);
        }

        class FFHandlerImpl : public fastfile::FFHandler {
          public:
            // -w "((mp|zm)_t10|ingame|code|global).*"
            FFHandlerImpl()
                : fastfile::FFHandler(handlerId, handlerName, compatibility::scobalula::csi::CordycepGame::CG_MW7) {}

            void Init(fastfile::FastFileOption& opt) override {
                acts::game_data::GameData game{ gameDumpId };
                commonFiles = game.GetCommonFastFiles();
                hook::module_mapper::Module& mod{
                    opt.GetGameModule(true, nullptr, false, game.GetModuleName(), gameDumpId)
                };

                hook::library::ScanLogger& logger{ mod.GetScanLogger() };
                hook::scan_container::ScanContainer& scan{ mod.GetScanContainer() };
                game.SetScanContainer(&scan);

                gcx.opt = &opt;

                if (!acts::decryptutils::LoadDecryptModule(mod)) {
                    throw std::runtime_error("Can't load decryption module");
                }

#ifdef CI_BUILD
                LOG_WARNING("You are using the {} handler, for now {} is still under", handlerId, handlerName);
                LOG_WARNING("Development and it might not work after a game update.");
                LOG_WARNING("This handler was developed for the Steam version and might not");
                LOG_WARNING("work for the BattleNet or the Gamepass version.");
#endif

                // should be done before the handleList to have the hashes loaded
                game.InitAssetNames(gcx.assetNames);
                AddBootsLimitAssetNames();
                games::cod::asset_names::AssetDumpFileOptions dumpOpts{};
                dumpOpts.baseFileName = gameDumpId;
                dumpOpts.assetHashedName = hppHashedName;
                dumpOpts.assetTypeName = hppName;
                dumpOpts.assetPrefix = hppPrefix;
                dumpOpts.assetHashedPrefix = hppHashedPrefix;
                gcx.assetNames.DumpFiles(opt.m_output / gamePath / "code", &dumpOpts);
                gcx.assetNames.LoadAssetConfig(opt.assetTypes);
                gcx.namesStore.LoadConfig(opt.assets);

                gcx.loadCtx = std::make_unique<DBLoadCtx>();
                gcx.loadCtx->__vtb = &dbLoadCtxVTable;

                scan.ignoreMissing = true;

                game.Get("Load_Asset", &gcx.Load_Asset);
                game.Get("DB_LoadStringList", &gcx.DB_LoadStringList);
                game.Get("$DB_LoadUnkList", &gcx.DB_LoadUnkList);
                game.Get("loadStreamObj", &gcx.loadStreamObj);
                game.Get("poolInfo", &gcx.poolInfo);

                void*** rebase0{};
                game.Get("$Rebase0Vtable", &rebase0);

                LOG_DEBUG("Load_Asset {}", hook::library::CodePointer{ gcx.Load_Asset });
                LOG_DEBUG("DB_LoadStringList {}", hook::library::CodePointer{ gcx.DB_LoadStringList });
                LOG_DEBUG("$DB_LoadUnkList {}", hook::library::CodePointer{ gcx.DB_LoadUnkList });
                LOG_DEBUG("loadStreamObj {}", hook::library::CodePointer{ gcx.loadStreamObj });
                LOG_DEBUG("poolInfo {}", hook::library::CodePointer{ gcx.poolInfo });
                LOG_DEBUG("rebase0 {}", hook::library::CodePointer{ rebase0 });

                game.Redirect("GetMappedTypeStub", GetMappedTypeStub);
                game.Redirect("LoadStreamTA", LoadStreamTA);
                game.Redirect("Load_String", Load_String);
                game.Redirect("DB_AddAsset", DB_AddAsset);
                game.Redirect("DB_AddAssetRef", DB_AddAssetRef);
                game.Redirect("DB_ReadXFile", DB_ReadXFile);
                game.Redirect("DB_SkipXFile", DB_SkipXFile);
                game.Redirect("Load_CustomScriptString", Load_CustomScriptString);
                game.Redirect("DB_LoadRewindRef", DB_LoadRewindRef);
                game.Redirect("DB_AllocRewindRef", DB_AllocRewindRef);
                game.Redirect("DB_SaveRewindRef", DB_SaveRewindRef);
                game.ApplyNullScans("fastfile");

                hook::library::ScanLoggerLogsOpt logsOpt{};
                logsOpt.base = gameDumpId;

                auto SaveScan = [&mod, &scan, &logger, &opt, &logsOpt] {
                    scan.Save();
                    logger.WriteLogs(opt.m_output / gamePath / "code", &logsOpt);
                };

                SaveScan(); // we might crash before the end of the context

                if (scan.foundMissing) {
                    throw std::runtime_error("Can't find some patterns");
                }

                hook::process::WriteMemSafe(rebase0, mod.Rebase(*rebase0));
                for (size_t i = 0; i < 9; i++) {
                    hook::process::WriteMemSafe(&(*rebase0)[i], mod.Rebase((*rebase0)[i]));
                }

                {
                    std::filesystem::path assetNamesInfoPath{ opt.m_output / gamePath / "code" /
                                                              std::format("{}_poolinfo.csv", gameDumpId) };
                    utils::OutFileCE assetNamesInfo{ assetNamesInfoPath, true };
                    assetNamesInfo << "id,name,size,GetAssetName,GetAssetNameString,SetAssetName";

                    for (size_t i = 0; i < gcx.assetNames.TypesCount(); i++) {
                        // fixme: the dumper seems to mess these ones
                        hook::process::WriteMemSafe(
                            &gcx.poolInfo[i].GetAssetName,
                            mod.Rebase(gcx.poolInfo[i].GetAssetName)
                        );
                        hook::process::WriteMemSafe(
                            &gcx.poolInfo[i].GetAssetNameString,
                            mod.Rebase(gcx.poolInfo[i].GetAssetNameString)
                        );
                        hook::process::WriteMemSafe(
                            &gcx.poolInfo[i].SetAssetName,
                            mod.Rebase(gcx.poolInfo[i].SetAssetName)
                        );

                        assetNamesInfo << "\n"
                                       << std::dec << i << "," << gcx.assetNames.GetTypeName((HandlerAssetType)i)
                                       << ",0x" << std::hex << gcx.poolInfo[i].itemSize << ","
                                       << hook::library::CodePointer{ gcx.poolInfo[i].GetAssetName } << ","
                                       << hook::library::CodePointer{ gcx.poolInfo[i].GetAssetNameString } << ","
                                       << hook::library::CodePointer{ gcx.poolInfo[i].SetAssetName };
                    }
                    LOG_DEBUG("dump poolinfo into {}", assetNamesInfoPath.string());
                }

                if (!opt.noWorkerPreload) {
                    for (auto& [hashType, worker] : GetWorkers()) {
                        worker->PreLoadWorker(nullptr);
                    }
                }

                SaveScan();

                for (auto& [hashType, worker] : GetWorkers()) {
                    HandlerAssetType type{ gcx.assetNames.GetExePoolId(hashType) };
                    if (type == gcx.assetNames.InvalidId()) {
                        LOG_ERROR("type {} was removed", PoolName(hashType));
                    } else {
                        size_t trueLen{ gcx.poolInfo[type].itemSize };
                        if (worker->assetSize != trueLen) {
                            LOG_WARNING(
                                "type {} (0x{:x}) doesn't have the expected size: acts:0x{:x} != exe:0x{:x}",
                                PoolName(hashType),
                                (int)type,
                                worker->assetSize,
                                trueLen
                            );
                        }
                    }
                }

                if (opt.dumpXStrings) {
                    std::filesystem::path path{ opt.m_output / gamePath / "xstrings_all.wni" };
                    gcx.xstrOutGlb = std::make_unique<XStringOutCTX>(path);
                }
            }
            void Cleanup() override {
                gcx.namesStore.WarnMissings();
                if (gcx.xstrOutGlb) {
                    LOG_OPT_INFO("Dump xstrings to {}", gcx.xstrOutGlb->path.string());
                    if (compatibility::scobalula::wnigen::CompressWNIFile(gcx.xstrOutGlb->map, gcx.xstrOutGlb->path)) {
                        LOG_ERROR("Failed to create wni file");
                    }
                    gcx.xstrOutGlb = nullptr;
                }
            }

            void Handle(
                fastfile::FastFileOption& opt, core::bytebuffer::ByteBuffer& ffData, fastfile::FastFileContext& ctx
            ) override {
                gcx.ctx = &ctx;

                gcx.opt->assetNames.clear();

                gcx.allocator.FreeAll();
                gcx.linkedAssets.clear();

                if (!ffData.CanRead(sizeof(gcx.assets))) {
                    LOG_WARNING("empty fastfile, ignored");
                    return;
                }

                core::bytebuffer::ByteBuffer reader{ ffData.GetBuffer(), ffData.Length() };

                if (opt.workflow == FFW_ASSET_POOL) {
                    // we need to allocate the memory

                    byte* ffdata{ ctx.zoneMemory.Alloc<byte>(ffData.Length()) };
                    ffData.Read(ffdata, ffData.Length());
                    reader = { ffdata, ffData.Length() };
                }
                gcx.reader = &reader;

                // setup load ctx data
                DBLoadCtx* loadCtx{ gcx.loadCtx.get() };
                std::memset(&loadCtx->data, 0, sizeof(loadCtx->data));
                XZoneTemporaryLoadData* tempData{ &loadCtx->data._allocTempData };
                loadCtx->data.tempData = tempData;
                DBLoadCtxRewind* rewind{ &loadCtx->data._allocRewind };
                loadCtx->data.tempData->rewind = rewind;
                rewind->numBlocks = numHashBlocks;
                rewind->hashedRefs = loadCtx->data._allocHashRefsStarts;

                // setup the hashmap, we need to do it because their compiler decided to inline some shits
                for (size_t i = 0; i < numHashBlocks; i++) {
                    rewind->hashedRefs[i] = (HashRef*)&rewind->hashedRefs[i];
                }

                HashRef* freeHead{ loadCtx->data._allocHashRefs };
                rewind->freeHead = freeHead;
                rewind->numRefs = 0;
                for (size_t i = 1; i < numHashBlocksAlloc; i++) {
                    freeHead[i - 1].next = &freeHead[i];
                }

                gcx.loadStreamObj->__vtb = &dbLoadStreamVTable;

                gcx.xstringLocs = nullptr;
                std::vector<const char*> xstringLocs{};
                if (opt.dumpXStrings) {
                    gcx.xstringLocs = &xstringLocs;
                }

                const char* fftype{ ctx.GetFFType() };
                std::filesystem::path outLoadedStrings{ gcx.opt->m_output / gamePath / "source" / "tables" / "data" /
                                                        "loaded_strings" / fftype / std::format("{}.csv", ctx.ffname) };
                utils::OutFileCE loadedStringsOs{ outLoadedStrings };
                std::filesystem::create_directories(outLoadedStrings.parent_path());
                gcx.outLoadedStrings = &loadedStringsOs;

                if (!opt.noWorkerPreload) {
                    for (auto& [hashType, worker] : GetWorkers()) {
                        worker->PreLoadWorker(&ctx);
                    }
                }

                DB_ReadXFile(loadCtx, &gcx.assets, sizeof(gcx.assets));
                loadCtx->__vtb->PushStreamPos(loadCtx, XFILE_BLOCK_VIRTUAL);
                gcx.DB_LoadStringList(loadCtx, false, &gcx.assets);
                gcx.DB_LoadUnkList(loadCtx, false, &gcx.assets.unk10);
                loadCtx->__vtb->PopStreamPos(loadCtx);

                LOG_DEBUG(
                    "assets: {}, strings: {}, unk: {}",
                    gcx.assets.assetsCount,
                    gcx.assets.stringsCount,
                    gcx.assets.unk10_count
                );

                std::filesystem::path outStrings{ gcx.opt->m_output / gamePath / "source" / "tables" / "data" /
                                                  "strings" / fftype / std::format("{}.txt", ctx.ffname) };

                {
                    gcx.scrStringMap.clear();
                    std::filesystem::create_directories(outStrings.parent_path());
                    utils::OutFileCE stringsOs{ outStrings };
                    for (size_t i = 0; i < gcx.assets.stringsCount; i++) {
                        const char* str{ gcx.assets.strings[i] };
                        if (str) {
                            str = acts::decryptutils::DecryptString((char*)str);
                            hashutils::Add(str, true, true);
                            if (gcx.xstringLocs) {
                                gcx.xstringLocs->push_back(str);
                            }
                        } else {
                            str = "";
                        }
                        gcx.assets.strings[i] = str;
                        uint64_t hash{ XXH3_64bits_withSeed(str, std::strlen(str), hash::IV_DEFAULT) };
                        gcx.scrStringMap[hash] = fastfile::RegisterScrString(str, (uint32_t)i);
                        stringsOs << std::dec << std::setfill(' ')
                                  << std::setw(utils::Log<10>(gcx.assets.stringsCount) + 1) << i << "\t"
                                  << std::setw(16) << std::setfill('0') << std::hex << hash << "\t" << str << "\n";
                    }
                }
                ctx.scrStrings = gcx.assets.strings;
                ctx.scrStringsCount = gcx.assets.stringsCount;

                LOG_OPT_INFO("String dump into {}", outStrings.string());
                LOG_DEBUG("string end at 0x{:x}", reader.Loc());

                // finally moved to a runtime memory block
                // gcx.assets.unk10 = reader.ReadPtr<uint32_t>(gcx.assets.unk10_count);

                if (!gcx.assets.assetsCount) {
                    LOG_OPT_INFO("no assets to load");
                    return;
                }

                std::filesystem::path outAssets{ gcx.opt->m_output / gamePath / "source" / "tables" / "data" /
                                                 "assets" / fftype / std::format("{}.csv", ctx.ffname) };
                {
                    std::filesystem::create_directories(outAssets.parent_path());
                    utils::OutFileCE assetsOs{ outAssets };
                    gcx.outAsset = &assetsOs;
                    assetsOs << "type,name";
                    gcx.assets.assets = reader.ReadPtr<Asset>(gcx.assets.assetsCount);

                    for (auto& [k, v] : GetWorkers()) {
                        if (!v->graphic || opt.graphic) {
                            v->PreXFileLoading(*gcx.opt, ctx);
                        }
                    }

                    size_t assetId;
                    try {
                        for (assetId = 0; assetId < gcx.assets.assetsCount; assetId++) {
                            Asset* asset{ gcx.assets.assets + assetId };

                            //*
                            if (assetId >= 31470 - 35) { // 31507
                                core::logs::setlevel(core::logs::LVL_TRACE_PATH);
                                core::logs::setbasiclog(false);
                            }
                            //*/

                            const auto* type{ gcx.assetNames.GetMappedType(asset->type.hash) };

                            LOG_DEBUG("load #{} -> {}({}) {}", assetId, type->name, (int)type->type, asset->handle);
                            gcx.Load_Asset(loadCtx, false, asset);
                        }

                    } catch (std::runtime_error& e) {
                        LOG_ERROR("can't dump ff {}", e.what());
                    }
                    if (gcx.assetLoadStackTop && assetId != gcx.assets.assetsCount) {
                        LOG_ERROR(
                            "Asset load stack ({}) - asset:#{}/{}",
                            gcx.assetLoadStackTop,
                            assetId + 1,
                            gcx.assets.assetsCount
                        );
                        for (size_t i = gcx.assetLoadStackTop; i; i--) {
                            LOG_ERROR("- {} - {}", i, PoolName(gcx.assetLoadStack[i - 1]));
                        }
                    }

                    for (auto& [k, v] : GetWorkers()) {
                        if (!v->graphic || opt.graphic) {
                            v->PostXFileLoading(*gcx.opt, ctx);
                        }
                    }
                }
                LOG_OPT_INFO("Asset names dump into {}", outAssets.string());
                if (gcx.xstringLocs) {
                    std::filesystem::path ostr{ gcx.opt->m_output / gamePath / "source" / "tables" / "data" /
                                                "xstrings" / fftype / std::format("{}.txt", ctx.ffname) };
                    std::filesystem::create_directories(ostr.parent_path());
                    utils::OutFileCE sos{ ostr };
                    for (const char* s : *gcx.xstringLocs) {
                        if (!s)
                            continue;
                        byte b;
                        if (!hook::memory::ReadMemorySafe((void*)s, &b, 1)) {
                            LOG_ERROR("Can't read string");
                            continue;
                        }

                        sos << utils::FormattedStringJson{ s } << "\n";

                        if (gcx.xstrOutGlb) {
                            std::string lcs{ s };
                            utils::LowerCase(lcs.data());
                            std::unordered_set<uint64_t>& h{ gcx.xstrOutGlb->map[lcs] };
                            // add our hashes
                            h.insert(hash::Hash64A(s));
                            h.insert(hash::HashIWAsset(s));
                            h.insert(hash::HashT10OmnVar(s));
                            h.insert(hash::HashT10Scr(s));
                            h.insert(hash::HashT10ScrSP(s));
                        }
                    }
                    LOG_OPT_INFO("XStrings names dump into {}", ostr.string());
                    gcx.xstringLocs = nullptr;
                }

                LOG_DEBUG("done reading {}", ctx.ffname);
            }

            size_t GetNumXAssetPools() override { return gcx.assetNames.TypesCount(); };

            const char* GetXAssetPoolName(size_t pool) override {
                return gcx.assetNames.GetTypeName((HandlerAssetType)pool);
            }
        };

        utils::ArrayAdder<FFHandlerImpl, fastfile::FFHandler> arr{ fastfile::GetHandlers() };
    } // namespace

    std::unordered_map<HandlerHashedAssetType, Worker*>& GetWorkers() {
        static std::unordered_map<HandlerHashedAssetType, Worker*> workers{};
        return workers;
    }
    std::vector<const char*>* GetXStrings() { return gcx.xstringLocs; }

    const char* GetScrString(ScrString_t id) { return fastfile::GetScrString(id.id); }

    uint64_t GetXAssetName(HandlerHashedAssetType htype, void* handle) {
        HandlerAssetType type{ gcx.assetNames.GetExePoolId(htype) };
        if (type == gcx.assetNames.InvalidId()) {
            throw std::runtime_error(std::format("INVALID HASH TYPE ID {}", PoolName(htype)));
        }
        return gcx.poolInfo[type].GetAssetName(handle);
    }

    games::cod::asset_names::AssetNames<HandlerHashedAssetType, HandlerAssetType>& GetAssetNames() {
        return gcx.assetNames;
    }
} // namespace fastfile::handlers::mw4sp