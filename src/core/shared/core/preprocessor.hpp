#pragma once

namespace core::preprocessor {
    struct StringData {
        const std::filesystem::path& filename;
        size_t start;
        size_t startLine;
        size_t sizeLine;
        size_t fileoffset{};
    };

    using ErrorHandler = std::function<void(core::logs::loglevel lvl, size_t line, const std::string& message)>;

    struct StringContainer {
        std::vector<StringData> blocks{};
        std::vector<std::string> buffers{};
        std::string data{};
        size_t currentLines{};

        void AddLineAt(const std::string& str, size_t start, size_t line);

        const StringData& FindFile(size_t line) const;

        void PrintLineMessage(
            core::logs::loglevel lvl, size_t line, size_t charPositionInLine, const std::string& msg
        ) const;

        bool AppendFile(const std::filesystem::path& filename);
    };

    struct PreProcessorOption {
        std::unordered_map<std::string, std::string> defines{};
        bool devBlockAsComment{};
        bool noDefineExpr{};
        size_t currentDepth{};
        // directory used to find the files of the #insert
        std::filesystem::path cwd{ std::filesystem::current_path() };
        // other directories used to find the files of the #insert if the file isn't in the cwd (in this order)
        std::vector<std::filesystem::path> insertSearchPaths{};

        bool AddDefineConfig(const std::string& config);

        void AddDefineListConfig(const char* cfg);

        void AddDefine(const std::string& name, const std::string& value = "");

        void RemoveDefine(const char* name);

        inline void RemoveDefine(const std::string& name) { RemoveDefine(name.data()); }

        void ReplaceDefines(std::string& str, size_t start, size_t* end);

        bool ApplyPreProcessorComments(std::string& str, ErrorHandler errorHandler);

        bool ApplyPreProcessor(std::string& str, ErrorHandler errorHandler);

        bool ApplyPreProcessor(std::string& str, const char* filename = nullptr);
    };
} // namespace core::preprocessor