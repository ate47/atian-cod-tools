#include <includes_shared.hpp>
#include <utils/utils.hpp>
#include <utils/compress_utils.hpp>
#include <core/extension/acef.hpp>
#include <core/memory_allocator.hpp>
#include <core/bytebuffer_file.hpp>
#include <utils/data_utils.hpp>

namespace core::acef {
    namespace {

        struct AcefFileLoc {
            std::filesystem::path path{};
            bool loaded{};
        };

        struct AcefDataRef {
            std::vector<AcefArray> allocs{};
            std::vector<AcefFileLoc*> locs{};
        };

        struct {
            core::memory_allocator::MemoryAllocator acefAlloc{};
            std::unordered_map<uint64_t, AcefDataRef> map{};
            std::vector<AcefFileLoc> locs{};
        } acefdata{};
    } // namespace

    void LoadExtensionFile(AcefFileLoc* loc, bool preload) {
        if (loc->loaded)
            return;
        try {
            utils::InFileCE is{ loc->path, true, std::ios::binary };
            LOG_TRACE("sync {} acef data", loc->path.string());
            utils::Timestamp tsms{ utils::GetTimestamp() };

            core::bytebuffer::FileReader reader{ is };

            if (reader.Read<uint32_t>() != ACEF_MAGIC) {
                throw std::runtime_error("not an acef file");
            }

            uint16_t version{ reader.Read<uint16_t>() };
            uint16_t flags{ reader.Read<uint16_t>() };

            if (version < ACEF_VERSION_MIN) {
                throw std::runtime_error(std::format("too old 0x{:x}", version));
            }

            std::endian fileEndian = flags & ACEF_BIGENDIAN ? std::endian::big : std::endian::little;

            if (fileEndian != std::endian::native) {
                throw std::runtime_error("non native endian");
            }

            // read header
            uint32_t headerSize{ reader.Read<uint32_t>() };
            AcefHeader header{};

            reader.Goto(0);
            reader.Read(&header, std::min<size_t>(sizeof(header), (uint32_t)headerSize));

            utils::compress::CompressionAlgorithm compress{ (utils::compress::CompressionAlgorithm)header.compress };

            if ((compress & utils::compress::COMP_TYPE_MASK) >= utils::compress::COMP_COUNT) {
                throw std::runtime_error(std::format("unknown compression format {}", compress));
            }

            // LOG_TRACE("{} v{:x}: {}/{}B->{}B/h=0x{:x}/hb=0x{:x} * {}",
            //		  loc->path.filename().string(), header.version,
            //		  compress,
            //		  utils::FancyNumber(header.compressedSize),
            //		  utils::FancyNumber(header.decompressedSize),
            //		  header.headerSize,
            //		  header.sizeObjectHeader,
            //		  header.numObjects
            //);

            byte* data;
            std::unique_ptr<byte[]> sourceWindow;

            if (!preload) {
                sourceWindow = std::make_unique<byte[]>(header.windowSize);
                data = acefdata.acefAlloc.Alloc<byte>(header.decompressedSize);
            }

            // skip future header data
            reader.Goto(headerSize);

            AcefBlockHeader blockHeader{};
            for (size_t i = 0; i < header.numObjects; i++) {
                // read object header
                size_t oloc{ reader.Loc() };
                reader.Read(&blockHeader, std::min<size_t>(sizeof(blockHeader), (uint32_t)header.sizeObjectHeader));

                // LOG_TRACE("B#{} #{:x}: 0x{:x}->0x{:x}/loc=0x{:x}#0x{:x}/data=0x{:x}",
                //		  i,
                //		  blockHeader.blockId,
                //		  blockHeader.blockSize,
                //		  blockHeader.decompSize,
                //		  blockHeader.checkLoc, oloc,
                //		  blockHeader.dataOffset
                //);

                if (oloc != blockHeader.checkLoc)
                    throw std::runtime_error("invalid block location check");

                reader.Goto(blockHeader.checkLoc + header.sizeObjectHeader);

                if (blockHeader.blockSize > header.windowSize)
                    throw std::runtime_error("window too small");
                if (blockHeader.dataOffset + blockHeader.decompSize > header.decompressedSize)
                    throw std::runtime_error("too many data in block");

                AcefDataRef& ref{ acefdata.map[blockHeader.blockId] };
                ref.locs.push_back(loc);

                if (!preload) {
                    // decompress the data if required
                    byte* decomp{ data + blockHeader.dataOffset };

                    reader.Read(sourceWindow.get(), blockHeader.blockSize);

                    int r{ utils::compress::Decompress2(
                        compress,
                        decomp,
                        blockHeader.decompSize,
                        sourceWindow.get(),
                        blockHeader.blockSize
                    ) };

                    if (r < 0) {
                        throw std::runtime_error(
                            std::format("can't decompress block: {}", utils::compress::DecompressResultName(r))
                        );
                    }

                    // add data to registry
                    ref.allocs.emplace_back((size_t)r, decomp);
                } else {
                    reader.Skip(blockHeader.blockSize);
                }
            }
            LOG_TRACE("sync done in {}", utils::data::PrettyTime((utils::GetTimestamp() - tsms) / 1000.0));
        } catch (std::runtime_error& e) {
            LOG_WARNING("Can't load acef file {}: {}", loc->path.string(), e.what());
        }
        loc->loaded = !preload;
    }

    void LoadExtensionFiles() {
        static std::once_flag of;

        std::call_once(of, [] {
            std::vector<std::filesystem::path> files;

            utils::GetFileRecurseExt(utils::GetProgDir() / "package_index", files, ".acef\0");

            acefdata.locs.resize(files.size());

            for (size_t i = 0; i < files.size(); i++) {
                const std::filesystem::path& path{ files[i] };
                AcefFileLoc* l{ &acefdata.locs[i] };
                l->path = path;
                l->loaded = false;
                // load acpf files refs
                LOG_DEBUG("read ACEF {}", path.string());
                LoadExtensionFile(l, true);
            }
        });
    }

    void GetExtensionData(uint64_t path, AcefArray** data, size_t* count, std::filesystem::path file) {
        LoadExtensionFiles(); // force loading of the data

        auto it{ acefdata.map.find(path) };

        if (it == acefdata.map.end()) {
            *count = 0;
            return;
        }

        for (size_t i = 0; i < it->second.locs.size(); i++) {
            if (!file.empty() && it->second.locs[i]->path != file) {
                continue;
            }
            // data data
            LoadExtensionFile(it->second.locs[i], false);

            *data = it->second.allocs.data();
            *count = it->second.allocs.size();
        }
    }

    void CompressACEFBlock(
        AcefBlock* blocks, size_t blocksCount, utils::compress::CompressionAlgorithm alg,
        const std::filesystem::path& outFile, const utils::ProgressListener& progress
    ) {
        AcefHeader header{};
        header.magic = ACEF_MAGIC;
        header.version = ACEF_VERSION_LATEST;
        header.flags = 0;
        if (std::endian::native == std::endian::big)
            header.flags |= ACEF_BIGENDIAN;
        header.headerSize = (uint32_t)sizeof(AcefHeader);
        header.sizeObjectHeader = (uint32_t)sizeof(AcefBlockHeader);
        header.numObjects = (uint32_t)blocksCount;
        header.compress = (uint64_t)alg;

        header.compressedSize = 0;
        header.decompressedSize = 0;
        header.windowSize = 0;

        std::vector<byte> tmpCompressed{};
        std::vector<byte> data{};

        utils::Allocate<decltype(header)>(data);

        LOG_INFO("Building {} with {} block(s)", outFile.string(), blocksCount);

        for (size_t i = 0; i < blocksCount; i++) {
            AcefBlock& block{ blocks[i] };
            size_t sizeCompressed{ utils::compress::GetCompressSize(alg, block.size) };

            tmpCompressed.resize(sizeCompressed);

            LOG_TRACE("compressing {}B using {}", utils::FancyNumber(block.size), alg);
            utils::Timestamp pre{ utils::GetTimestamp() };
            utils::ProgressListener blockProgress{ utils::SubProgress(
                progress,
                (float)i * 100.f / (float)blocksCount,
                (float)(i + 1) * 100.f / (float)blocksCount
            ) };
            if (!utils::compress::Compress(
                    alg,
                    tmpCompressed.data(),
                    &sizeCompressed,
                    block.data,
                    block.size,
                    blockProgress
                )) {
                throw std::runtime_error("Can't compress data block");
            }
            size_t diff{ (size_t)(utils::GetTimestamp() - pre) };
            LOG_TRACE("done in {}ms", diff);

            AcefBlockHeader blockHeader;
            blockHeader.blockSize = (uint32_t)sizeCompressed;
            blockHeader.decompSize = (uint32_t)block.size;
            blockHeader.checkLoc = (uint32_t)data.size();
            blockHeader.dataOffset = header.decompressedSize;
            blockHeader.blockId = block.name;

            size_t oldLen{ data.size() };
            utils::WriteValue(data, &blockHeader, sizeof(blockHeader));
            utils::WriteValue(data, tmpCompressed.data(), sizeCompressed);

            LOG_DEBUG(
                "add new block at h=0x{:x}:len=0x{:x} -> tlen=0x{:x}",
                blockHeader.checkLoc,
                data.size() - oldLen,
                sizeCompressed + sizeof(blockHeader)
            );

            if (progress) {
                progress((float)(i + 1) * 100.f / (float)blocksCount);
            }

            header.decompressedSize += (uint32_t)block.size;
            header.compressedSize += (uint32_t)sizeCompressed;
            if (header.windowSize < sizeCompressed) {
                header.windowSize = (uint32_t)sizeCompressed;
            }
        }

        std::memcpy(data.data(), &header, sizeof(header));

        if (!utils::WriteFile(outFile, data)) {
            throw std::runtime_error(std::format("Can't write file {}", outFile.string()));
        }

        LOG_INFO(
            "done in {} {}B -> {}B ({}% saved)",
            outFile.string(),
            utils::FancyNumber(header.decompressedSize),
            utils::FancyNumber(header.compressedSize),
            100 - (int64_t)(100 * (size_t)header.compressedSize / header.decompressedSize)
        );
    }
} // namespace core::acef