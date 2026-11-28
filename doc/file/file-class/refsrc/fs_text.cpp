// fs_text.cpp — 行切分 / 字节查找 / Myers 差分
#include "fs_text.h"

#include <algorithm>
#include <cstring>

namespace n_file2 {
namespace {

uint64_t hash_line(std::string_view line)
{
    uint64_t hash = 1469598103934665603ull; // FNV-1a 64
    for (char ch : line) {
        hash ^= (uint64_t)(unsigned char)ch;
        hash *= 1099511628211ull;
    }
    return hash;
}

} // namespace

std::vector<LineSpan> split_lines(std::string_view text)
{
    std::vector<LineSpan> lines;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] != '\n') continue;
        size_t end = i; // 不含 '\n'
        if (end > start && text[end - 1] == '\r') --end;
        LineSpan span;
        span.offset = start;
        span.length = (uint32_t)(end - start);
        lines.push_back(span);
        start = i + 1;
    }
    if (start < text.size()) {
        size_t end = text.size();
        if (end > start && text[end - 1] == '\r') --end;
        LineSpan span;
        span.offset = start;
        span.length = (uint32_t)(end - start);
        lines.push_back(span);
    }
    return lines;
}

std::string_view line_view(std::string_view text, const LineSpan& line)
{
    if (line.offset > text.size()) return std::string_view();
    size_t available = text.size() - (size_t)line.offset;
    size_t length = std::min<size_t>(line.length, available);
    return text.substr((size_t)line.offset, length);
}

size_t find_bytes(std::string_view haystack, std::string_view needle, size_t from)
{
    if (needle.empty()) return from <= haystack.size() ? from : std::string_view::npos;
    if (from >= haystack.size() || needle.size() > haystack.size() - from) return std::string_view::npos;

    const char* base = haystack.data();
    const size_t hay_size = haystack.size();
    const size_t needle_size = needle.size();
    size_t position = from;
    while (position + needle_size <= hay_size) {
        const void* hit = std::memchr(base + position, needle[0], hay_size - needle_size - position + 1);
        if (hit == nullptr) return std::string_view::npos;
        size_t at = (size_t)(static_cast<const char*>(hit) - base);
        if (std::memcmp(base + at, needle.data(), needle_size) == 0) return at;
        position = at + 1;
    }
    return std::string_view::npos;
}

std::vector<DiffOp> diff_lines(const std::vector<LineSpan>& left, std::string_view left_text,
                               const std::vector<LineSpan>& right, std::string_view right_text,
                               size_t max_edits, bool* exceeded)
{
    if (exceeded) *exceeded = false;
    const size_t n = left.size();
    const size_t m = right.size();

    std::vector<uint64_t> left_hash(n), right_hash(m);
    for (size_t i = 0; i < n; ++i) left_hash[i] = hash_line(line_view(left_text, left[i]));
    for (size_t i = 0; i < m; ++i) right_hash[i] = hash_line(line_view(right_text, right[i]));

    const size_t max_d = std::min(n + m, std::max<size_t>(max_edits, 1));
    const int offset = (int)max_d + 1;
    std::vector<int> frontier((size_t)(2 * max_d + 3), 0);
    std::vector<std::vector<int>> trace;
    trace.reserve(max_d + 1);

    bool found = false;
    size_t found_d = 0;
    for (size_t d = 0; d <= max_d && !found; ++d) {
        trace.push_back(frontier);
        for (int k = -(int)d; k <= (int)d; k += 2) {
            int x;
            if (k == -(int)d || (k != (int)d && frontier[(size_t)(k - 1 + offset)] < frontier[(size_t)(k + 1 + offset)])) {
                x = frontier[(size_t)(k + 1 + offset)];
            } else {
                x = frontier[(size_t)(k - 1 + offset)] + 1;
            }
            int y = x - k;
            while (x < (int)n && y < (int)m && left_hash[(size_t)x] == right_hash[(size_t)y]) {
                ++x;
                ++y;
            }
            frontier[(size_t)(k + offset)] = x;
            if (x >= (int)n && y >= (int)m) {
                found = true;
                found_d = d;
                break;
            }
        }
    }

    if (!found) {
        if (exceeded) *exceeded = true;
        return std::vector<DiffOp>();
    }

    std::vector<DiffOp> ops;
    int x = (int)n;
    int y = (int)m;
    for (size_t d = found_d; d > 0; --d) {
        const std::vector<int>& previous = trace[d];
        int k = x - y;
        int previous_k;
        if (k == -(int)d || (k != (int)d && previous[(size_t)(k - 1 + offset)] < previous[(size_t)(k + 1 + offset)])) {
            previous_k = k + 1;
        } else {
            previous_k = k - 1;
        }
        int previous_x = previous[(size_t)(previous_k + offset)];
        int previous_y = previous_x - previous_k;
        while (x > previous_x && y > previous_y) {
            --x;
            --y;
            DiffOp op;
            op.kind = DiffKind::equal;
            op.left_index = (size_t)x;
            op.right_index = (size_t)y;
            ops.push_back(op);
        }
        if (x == previous_x) {
            DiffOp op;
            op.kind = DiffKind::insert;
            op.left_index = (size_t)previous_x;
            op.right_index = (size_t)previous_y;
            ops.push_back(op);
        } else {
            DiffOp op;
            op.kind = DiffKind::remove;
            op.left_index = (size_t)previous_x;
            op.right_index = (size_t)previous_y;
            ops.push_back(op);
        }
        x = previous_x;
        y = previous_y;
    }
    while (x > 0 && y > 0) {
        --x;
        --y;
        DiffOp op;
        op.kind = DiffKind::equal;
        op.left_index = (size_t)x;
        op.right_index = (size_t)y;
        ops.push_back(op);
    }
    while (x > 0) {
        --x;
        DiffOp op;
        op.kind = DiffKind::remove;
        op.left_index = (size_t)x;
        op.right_index = 0;
        ops.push_back(op);
    }
    while (y > 0) {
        --y;
        DiffOp op;
        op.kind = DiffKind::insert;
        op.left_index = 0;
        op.right_index = (size_t)y;
        ops.push_back(op);
    }
    std::reverse(ops.begin(), ops.end());
    return ops;
}

size_t count_kind(const std::vector<DiffOp>& ops, DiffKind kind)
{
    return (size_t)std::count_if(ops.begin(), ops.end(), [kind](const DiffOp& op) { return op.kind == kind; });
}

} // namespace n_file2
