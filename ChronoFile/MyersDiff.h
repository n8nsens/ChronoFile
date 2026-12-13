#pragma once
#include <string>
#include <vector>

namespace ChronoFile {

    enum class DiffType {
        DT_EQUAL,
        DT_INSERT,
        DT_DELETE
    };

    struct DiffHunk {
        DiffType type;
        int oldStart;
        int oldCount;
        int newStart;
        int newCount;
    };

    class MyersDiff {
    public:
        static const int MAX_LINES = 5000;
        static const int MAX_EDIT_DISTANCE = 2000;

        struct Result {
            enum class Status { OK, TOO_LARGE };
            Status status;
            std::vector<DiffHunk> hunks;
            std::wstring errorMessage;
        };

        static Result Compute(
            const std::vector<std::wstring>& oldLines,
            const std::vector<std::wstring>& newLines
        );
    };

} // namespace ChronoFile