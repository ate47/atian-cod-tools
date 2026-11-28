#include <includes.hpp>
#include <core/hashes/raw_file_extractor.hpp>

namespace {
    int rfextract(int argc, const char* argv[]) {
        if (tool::NotEnoughParam(argc, 2))
            return tool::BAD_USAGE;

        std::vector<byte> buff{};

        if (!utils::ReadFile(argv[2], buff)) {
            LOG_ERROR("Can't read {}", argv[2]);
            return tool::BASIC_ERROR;
        }

        std::string data{ core::hashes::raw_file_extractor::ExtractRawFile(buff) };

        utils::WriteFile(argv[3], data);

        return tool::OK;
    }

    ADD_TOOL(rfextract, "acts", " [file] [out]", "Extract rf file", rfextract);
} // namespace