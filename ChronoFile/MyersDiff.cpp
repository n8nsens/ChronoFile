#include "MyersDiff.h"
#include <algorithm>

namespace ChronoFile {

    static std::vector<DiffHunk> Backtrack(
        const std::vector<std::vector<int>>& trace,
        const std::vector<std::wstring>& oldLines,
        const std::vector<std::wstring>& newLines)
    {
        int N = (int)oldLines.size();
        int M = (int)newLines.size();
        int D = (int)trace.size() - 1;

        std::vector<std::pair<int, int>> path;
        int x = N, y = M;

        for (int d = D; d > 0; d--) {
            const auto& prevV = trace[d - 1];
            int k = x - y;
            int prevK;

            if (k == -d || (k != d && prevV[prevV.size() / 2 + k - 1] < prevV[prevV.size() / 2 + k + 1])) {
                prevK = k + 1;
            }
            else {
                prevK = k - 1;
            }

            int prevX = prevV[prevV.size() / 2 + prevK];
            int prevY = prevX - prevK;

            while (x > prevX && y > prevY) {
                path.push_back({ x - 1, y - 1 });
                x--;
                y--;
            }

            if (d > 0) {
                if (prevK == k + 1) {
                    path.push_back({ x, y - 1 });
                    y--;
                }
                else {
                    path.push_back({ x - 1, y });
                    x--;
                }
            }
        }

        while (x > 0 && y > 0) {
            path.push_back({ x - 1, y - 1 });
            x--;
            y--;
        }
        // Оставшиеся удаления / вставки в начале файлов
        while (x > 0) {
            path.push_back({ x - 1, y });
            x--;
        }
        while (y > 0) {
            path.push_back({ x, y - 1 });
            y--;
        }

        std::reverse(path.begin(), path.end());

        std::vector<DiffHunk> hunks;
        int i = 0;
        int oldIdx = 0, newIdx = 0;

        while (i < (int)path.size()) {
            DiffType type;
            int startOld = oldIdx;
            int startNew = newIdx;
            int countOld = 0;
            int countNew = 0;

            if (i + 1 < (int)path.size()) {
                int dx = path[i + 1].first - path[i].first;
                int dy = path[i + 1].second - path[i].second;
                if (dx == 1 && dy == 1) type = DiffType::DT_EQUAL;
                else if (dx == 0 && dy == 1) type = DiffType::DT_INSERT;
                else type = DiffType::DT_DELETE;
            }
            else {
                type = DiffType::DT_EQUAL;
            }

            while (i < (int)path.size()) {
                if (type == DiffType::DT_EQUAL) {
                    countOld++;
                    countNew++;
                    oldIdx++;
                    newIdx++;
                }
                else if (type == DiffType::DT_INSERT) {
                    countNew++;
                    newIdx++;
                }
                else {
                    countOld++;
                    oldIdx++;
                }

                if (i + 1 < (int)path.size()) {
                    int dx = path[i + 1].first - path[i].first;
                    int dy = path[i + 1].second - path[i].second;
                    DiffType nextType;
                    if (dx == 1 && dy == 1) nextType = DiffType::DT_EQUAL;
                    else if (dx == 0 && dy == 1) nextType = DiffType::DT_INSERT;
                    else nextType = DiffType::DT_DELETE;

                    if (nextType != type) break;
                }
                i++;
            }

            hunks.push_back({ type, startOld, countOld, startNew, countNew });
        }

        return hunks;
    }

    MyersDiff::Result MyersDiff::Compute(
        const std::vector<std::wstring>& oldLines,
        const std::vector<std::wstring>& newLines)
    {
        int N = (int)oldLines.size();
        int M = (int)newLines.size();

        if (N > MAX_LINES || M > MAX_LINES) {
            return { Result::Status::TOO_LARGE, {}, L"Файл слишком большой для сравнения (лимит 5000 строк)" };
        }

        if (N == 0 && M == 0) {
            return { Result::Status::OK, {}, {} };
        }
        if (N == 0) {
            return { Result::Status::OK, {{DiffType::DT_INSERT, -1, 0, 0, M}}, {} };
        }
        if (M == 0) {
            return { Result::Status::OK, {{DiffType::DT_DELETE, 0, N, -1, 0}}, {} };
        }

        int MAX = N + M;
        std::vector<int> V(2 * MAX + 1, 0);
        std::vector<std::vector<int>> trace;

        V[MAX + 1] = 0;

        for (int d = 0; d <= MAX; d++) {
            trace.push_back(V);

            for (int k = -d; k <= d; k += 2) {
                int x;
                if (k == -d || (k != d && V[MAX + k - 1] < V[MAX + k + 1])) {
                    x = V[MAX + k + 1];
                }
                else {
                    x = V[MAX + k - 1] + 1;
                }

                int y = x - k;

                while (x < N && y < M && oldLines[x] == newLines[y]) {
                    x++;
                    y++;
                }

                V[MAX + k] = x;

                if (x >= N && y >= M) {
                    auto hunks = Backtrack(trace, oldLines, newLines);
                    return { Result::Status::OK, std::move(hunks), {} };
                }
            }
        }

        return { Result::Status::OK, {}, L"Внутренняя ошибка алгоритма" };
    }

} // namespace ChronoFile