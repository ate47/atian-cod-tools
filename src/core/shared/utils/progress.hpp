#pragma once
#include <functional>

namespace utils {
    /*
     * Progress listener, called with the progression percentage (0-100) of a long operation.
     * It is optional for the functions taking it, use nullptr to ignore the progression.
     */
    using ProgressListener = std::function<void(float percent)>;

    /*
     * Create a listener mapping the progression of a sub operation (0-100) to a range of a parent listener.
     * For example, SubProgress(parent, 20, 30) reports 0 -> 100 as 20 -> 30 to the parent.
     * @param parent parent listener, if null, the returned listener is null too
     * @param start start of the range (percent)
     * @param end end of the range (percent)
     * @return sub listener
     */
    inline ProgressListener SubProgress(const ProgressListener& parent, float start, float end) {
        if (!parent) {
            return nullptr;
        }
        return [parent, start, end](float percent) { parent(start + (end - start) * percent / 100.f); };
    }
} // namespace utils
