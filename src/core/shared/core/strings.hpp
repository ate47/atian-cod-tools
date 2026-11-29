#pragma once

namespace core::strings {
    template<typename T>
    void TrimIdx(const T& str, size_t& start, size_t& end) {
        while (start < end && std::isspace(str[start])) {
            start++;
        }
        while (end > start && std::isspace(str[end - 1])) {
            end--;
        }
    }

    template<typename T>
    std::string Trim(const T& str, size_t start, size_t end) {
        TrimIdx<T>(str, start, end);
        return { &str[start], &str[end] };
    }

    const char* GetCppIdentifier(const char* name);

    template<size_t maxLen, size_t numBuffers, typename CharType = char>
    class StringsContainer {
      public:
        using String = CharType[maxLen];

        static_assert(maxLen != 0, "empty maxLen");
        static_assert(numBuffers != 0, "empty numBuffers");

        StringsContainer() {}
        ~StringsContainer() = default;
        StringsContainer(StringsContainer&&) = delete;
        StringsContainer(const StringsContainer&) = delete;

        String& Get() {
            String& buf{ buffers[index] };
            index = (index + 1) % numBuffers;
            return buf;
        }

        constexpr size_t NumBuffers() const { return numBuffers; }
        constexpr size_t StringSize() const { return maxLen; }

      private:
        String buffers[numBuffers];
        size_t index{};
    };
} // namespace core::strings