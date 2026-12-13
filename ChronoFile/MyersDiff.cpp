#include "MyersDiff.h"
#include <algorithm>
#include <vector>

namespace ChronoFile {

    namespace {

        // Классический Myers O(ND) с корректным backtrack.
        // V индексируется как V[k + offset], offset = MAX.

        struct Edit {
            DiffType type;
            int oldIdx; // для EQUAL/DELETE
            int newIdx; // для EQUAL/INSERT
        };

        std::vector<DiffHunk> Coalesce(const std::vector<Edit>& edits) {
            std::vector<DiffHunk> hunks;
            size_t i = 0;
            while (i < edits.size()) {
                DiffType t = edits[i].type;
                DiffHunk h{};
                h.type = t;
                h.oldStart = (t == DiffType::DT_INSERT) ? -1 : edits[i].oldIdx;
                h.newStart = (t == DiffType::DT_DELETE) ? -1 : edits[i].newIdx;
                h.oldCount = 0;
                h.newCount = 0;

                while (i < edits.size() && edits[i].type == t) {
                    if (t == DiffType::DT_EQUAL) {
                        if (h.oldCount == 0) {
                            h.oldStart = edits[i].oldIdx;
                            h.newStart = edits[i].newIdx;
                        }
                        h.oldCount++;
                        h.newCount++;
                    }
                    else if (t == DiffType::DT_DELETE) {
                        if (h.oldCount == 0) h.oldStart = edits[i].oldIdx;
                        h.oldCount++;
                    }
                    else {
                        if (h.newCount == 0) h.newStart = edits[i].newIdx;
                        h.newCount++;
                    }
                    ++i;
                }
                hunks.push_back(h);
            }
            return hunks;
        }

    } // namespace

    MyersDiff::Result MyersDiff::Compute(
        const std::vector<std::wstring>& oldLines,
        const std::vector<std::wstring>& newLines)
    {
        const int N = (int)oldLines.size();
        const int M = (int)newLines.size();

        if (N > MAX_LINES || M > MAX_LINES) {
            return { Result::Status::TOO_LARGE, {}, L"Файл слишком большой для сравнения (лимит 5000 строк)" };
        }

        if (N == 0 && M == 0) {
            return { Result::Status::OK, {}, {} };
        }
        if (N == 0) {
            return { Result::Status::OK, {{ DiffType::DT_INSERT, -1, 0, 0, M }}, {} };
        }
        if (M == 0) {
            return { Result::Status::OK, {{ DiffType::DT_DELETE, 0, N, -1, 0 }}, {} };
        }

        const int MAX = N + M;
        const int offset = MAX;
        // trace[d] = снимок V после завершения глубины d
        std::vector<std::vector<int>> trace;
        std::vector<int> V(2 * MAX + 1, 0);

        // k = x - y; при d=0 начинаем с (0,0)
        V[offset + 1] = 0;

        int finalD = -1;
        for (int d = 0; d <= (MAX) && d <= MAX_EDIT_DISTANCE; ++d) {
            for (int k = -d; k <= d; k += 2) {
                int x;
                if (k == -d || (k != d && V[offset + k - 1] < V[offset + k + 1])) {
                    // вниз: insert
                    x = V[offset + k + 1];
                }
                else {
                    // вправо: delete
                    x = V[offset + k - 1] + 1;
                }
                int y = x - k;

                while (x < N && y < M && oldLines[x] == newLines[y]) {
                    ++x;
                    ++y;
                }

                V[offset + k] = x;

                if (x >= N && y >= M) {
                    finalD = d;
                    break;
                }
            }
            trace.push_back(V);
            if (finalD >= 0) break;
        }

        if (finalD < 0) {
            return { Result::Status::TOO_LARGE, {}, L"Слишком много изменений для сравнения" };
        }

        // Backtrack: восстанавливаем последовательность правок с конца
        std::vector<Edit> edits;
        int x = N, y = M;

        for (int d = finalD; d > 0; --d) {
            const auto& vPrev = trace[d - 1];
            int k = x - y;

            int prevK;
            if (k == -d || (k != d && vPrev[offset + k - 1] < vPrev[offset + k + 1])) {
                prevK = k + 1; // пришли insert'ом
            }
            else {
                prevK = k - 1; // пришли delete'ом
            }

            int prevX = vPrev[offset + prevK];
            int prevY = prevX - prevK;

            // diagonal (equal) после шага
            while (x > prevX && y > prevY) {
                --x;
                --y;
                edits.push_back({ DiffType::DT_EQUAL, x, y });
            }

            if (x > prevX) {
                --x;
                edits.push_back({ DiffType::DT_DELETE, x, -1 });
            }
            else if (y > prevY) {
                --y;
                edits.push_back({ DiffType::DT_INSERT, -1, y });
            }
        }

        // оставшаяся диагональ от (0,0)
        while (x > 0 && y > 0) {
            --x;
            --y;
            edits.push_back({ DiffType::DT_EQUAL, x, y });
        }
        while (x > 0) {
            --x;
            edits.push_back({ DiffType::DT_DELETE, x, -1 });
        }
        while (y > 0) {
            --y;
            edits.push_back({ DiffType::DT_INSERT, -1, y });
        }

        std::reverse(edits.begin(), edits.end());
        return { Result::Status::OK, Coalesce(edits), {} };
    }

} // namespace ChronoFile
