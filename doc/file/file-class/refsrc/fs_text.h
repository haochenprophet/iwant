// fs_text.h — 行切分、字节查找、行级差分
// 对标 src/file/file.cpp 的 f_find()（strstr，二进制不安全）与
// src/text/text_line.cpp 的 split_line()/diff()（复杂度与内存模型需重做）。
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace n_file2 {

struct LineSpan {
    uint64_t offset{0};
    uint32_t length{0}; // 不含 \r\n / \n
};

// 按 '\n' 切行，行尾 '\r' 归入上一行但不计入 length；空文本返回 0 行。
std::vector<LineSpan> split_lines(std::string_view text);
std::string_view line_view(std::string_view text, const LineSpan& line);

// 字节级查找（允许中间出现 '\0'）。返回偏移，未找到返回 std::string_view::npos。
size_t find_bytes(std::string_view haystack, std::string_view needle, size_t from = 0);

enum class DiffKind { equal, remove, insert };

struct DiffOp {
    DiffKind kind{DiffKind::equal};
    size_t left_index{0};  // equal/remove 有效
    size_t right_index{0}; // equal/insert 有效
};

// Myers O(ND) 行级差分。编辑距离超过 max_edits 时返回空并置 *exceeded=true
// （调用方应降级为"整文件替换"提示，而不是输出错误的差分）。
std::vector<DiffOp> diff_lines(const std::vector<LineSpan>& left, std::string_view left_text,
                               const std::vector<LineSpan>& right, std::string_view right_text,
                               size_t max_edits, bool* exceeded = nullptr);

size_t count_kind(const std::vector<DiffOp>& ops, DiffKind kind);

} // namespace n_file2
