#pragma once

namespace acts_test {
    /*
     * Temporary directory for the tests, it is cleaned when the object is created and when it is destroyed.
     */
    class TempDir {
        std::filesystem::path path;

      public:
        explicit TempDir(const std::string& name)
            : path(std::filesystem::temp_directory_path() / ("acts_test_" + name)) {
            Clean();
            std::filesystem::create_directories(path);
        }
        ~TempDir() { Clean(); }

        TempDir(const TempDir&) = delete;
        TempDir& operator=(const TempDir&) = delete;

        const std::filesystem::path& Path() const { return path; }

        std::filesystem::path operator/(const std::string& sub) const { return path / sub; }

        // write a file inside the directory (the parent directories are created)
        std::filesystem::path Write(const std::string& file, const std::string& content) const {
            std::filesystem::path out{ path / file };
            if (out.has_parent_path()) {
                std::filesystem::create_directories(out.parent_path());
            }
            std::ofstream os{ out, std::ios::binary };
            os.write(content.data(), (std::streamsize)content.size());
            return out;
        }

      private:
        void Clean() {
            std::error_code ec{};
            std::filesystem::remove_all(path, ec);
        }
    };
} // namespace acts_test
