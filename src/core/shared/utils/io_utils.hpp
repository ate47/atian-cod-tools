#pragma once
#if __has_include(<curl/curl.h>)
#define ACTS_HAS_IO_UTILS
#endif

#include <utils/progress.hpp>

namespace utils::io {

    bool DownloadFile(
        const std::string& url, std::string& buffer, bool append = false,
        const utils::ProgressListener& progress = nullptr
    );
    bool DownloadFile(
        const std::string& url, std::vector<byte>& buffer, bool append = false,
        const utils::ProgressListener& progress = nullptr
    );

} // namespace utils::io