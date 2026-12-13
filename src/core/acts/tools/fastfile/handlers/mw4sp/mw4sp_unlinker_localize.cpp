#include <includes.hpp>
#include <tools/fastfile/handlers/handler_game_mw4sp.hpp>

namespace {
    using namespace fastfile::handlers::mw4sp;

    struct Localize {
        XHash64 name;
        const char* val;
    };
    static_assert(sizeof(Localize) == 0x10);

    class ImplWorker : public Worker {
        using Worker::Worker;

        std::vector<Localize*> vals{};

        void Unlink(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx, void* ptr) override {
            vals.push_back((Localize*)ptr);
        }
        void PreXFileLoading(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx) override {
            vals.clear(); // cleanup for errors?
        }
        void PostXFileLoading(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx) override {
            if (vals.empty())
                return; // nothing to dump

            std::string fflang{ ctx.ffname };
            size_t fdd{ fflang.find('_') };
            if (fdd != std::string::npos) {
                fflang.resize(fdd);
            }

            std::filesystem::path outFile{ opt.m_output / gamePath / "localize" / fflang /
                                           std::format("{}.json", ctx.ffname) };
            std::filesystem::create_directories(outFile.parent_path());
            utils::OutFileCE os{ outFile, true };

            os << "{";
            size_t invalid{};
            for (size_t i = 0; i < vals.size(); i++) {
                Localize* loc{ vals[i] };
                if (i)
                    os << ",";
                os << "\n";
                utils::Padding(os, 1) << "\"" << hashutils::ExtractTmp("hash", loc->name) << "\": ";
                if (!loc->val) {
                    os << "null";
                    invalid++;
                } else {
                    byte b;
                    if (!hook::memory::ReadMemorySafe((void*)loc->val, &b, sizeof(b))) {
                        const char* hh{ hashutils::ExtractPtr((uint64_t)loc->val) };
                        if (hh) {
                            os << "\"ref:" << hh << "\"";
                        } else {
                            os << "\"invalid:" << (void*)loc->val << "\"";
                            invalid++;
                        }
                    } else {
                        os << "\"" << utils::FormattedStringJson{ loc->val } << "\"";
                    }
                }
            }
            os << "\n}";
            LOG_OPT_INFO("Dump localizes {} into {}", vals.size(), outFile.string());
            if (invalid)
                LOG_ERROR("Found {} invalid entry(ies)", invalid);

            vals.clear(); // cleanup
        }
    };
    class ImplWorkerDev : public Worker {
        using Worker::Worker;

        std::vector<Localize> vals{};

        void Unlink(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx, void* ptr) override {
            if (ptr) {
                vals.push_back(*(Localize*)ptr);
            }
        }
        void PreXFileLoading(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx) override {
            vals.clear(); // cleanup for errors?
        }
        void PostXFileLoading(fastfile::FastFileOption& opt, fastfile::FastFileContext& ctx) override {
            if (vals.empty())
                return; // nothing to dump
            std::filesystem::path outFile{ opt.m_output / gamePath / "source" / "tables" / "localizeassetentrydev" /
                                           std::format("{}.csv", ctx.ffname) };
            std::filesystem::create_directories(outFile.parent_path());
            utils::OutFileCE os{ outFile, true };

            os << "name,val";
            size_t invalid{};
            LOG_OPT_INFO("Dump localizeassetentrydev entries {} into {}", vals.size(), outFile.string());
            for (size_t i = 0; i < vals.size(); i++) {
                Localize* loc{ &vals[i] };
                os << "\n#" << hashutils::ExtractTmp("hash", loc->name) << ",";
                if (!loc->val) {
                    os << "null";
                    invalid++;
                } else {
                    byte b;
                    if (!hook::memory::ReadMemorySafe((void*)loc->val, &b, sizeof(b))) {
                        const char* hh{ hashutils::ExtractPtr((uint64_t)loc->val) };
                        if (hh) {
                            os << "ref:" << hh;
                        } else {
                            os << "invalid:" << (void*)loc->val;
                            invalid++;
                        }
                    } else {
                        os << loc->val;
                    }
                }
            }
            if (invalid)
                LOG_ERROR("Found {} invalid entry(ies)", invalid);

            vals.clear(); // cleanup
        }
    };

    static utils::MapAdder<ImplWorker, SatHashAssetType, Worker> impl{ GetWorkers(),
                                                                       SatHashAssetType::SATH_ASSET_LOCALIZE,
                                                                       sizeof(Localize) };
    static utils::MapAdder<ImplWorkerDev, SatHashAssetType, Worker> impldev{
        GetWorkers(), SatHashAssetType::SATH_ASSET_LOCALIZEASSETENTRYDEV, sizeof(Localize)
    };
} // namespace