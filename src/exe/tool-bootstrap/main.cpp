#include <acts_api/internal.h>
#include <vector>

int main(int argc, const char* argv[]) {
    std::vector<const char*> args{};
    args.reserve((size_t)argc + 4);
    args.push_back(argv[0]);
#ifdef ACTS_BOOTSTRAP_TOOL_NO_TITLE
    // no title, breaks extension to load catch2 tests
    args.push_back("--no-title");
#endif
#ifdef ACTS_BOOTSTRAP_TOOL_DEBUG_DATA
    // load pdb
    args.push_back("--debug-data");
#endif
    args.push_back(ACTS_BOOTSTRAP_TOOL);
    for (size_t i = 1; i < argc; i++) {
        args.push_back(argv[i]);
    }
    args.push_back(nullptr);

    return MainActs((int)args.size() - 1, args.data());
}
