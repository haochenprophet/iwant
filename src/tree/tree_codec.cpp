#include "tree_codec.h"
#include "tree.h"

#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace n_tree_codec {

	//Hard limits shared by encode and decode. Encoding refuses larger input;
	//decoding refuses larger claims so corrupt text cannot force huge
	//allocations or unbounded walks.
	static const size_t codec_max_nodes = 1000000;
	static const size_t codec_max_label = 1048576;
	static const char codec_format_name[] = "tree-codec/1";
	static const char codec_format_v2_name[] = "tree-codec/2";

	struct Codec_field
	{
		const char *ptr;
		size_t len;
	};

	struct Codec_frame
	{
		tree_node *node;
		size_t remaining;
	};

	//Append a signed 64-bit decimal without depending on stream locale. Manual
	//digit extraction avoids per-field snprintf overhead on large documents
	//(O13); LLONG_MIN is handled through its unsigned magnitude.
	static void codec_append_ll(std::string &out, long long value)
	{
		char buf[24];
		size_t n = 0;
		unsigned long long mag = (value < 0)
			? (unsigned long long)(-(value + 1)) + 1ULL
			: (unsigned long long)value;

		do
		{
			buf[n++] = (char)('0' + (mag % 10ULL));
			mag /= 10ULL;
		} while (mag != 0);
		if (value < 0) buf[n++] = '-';
		while (n > 0) out.push_back(buf[--n]);
	}

	//Append an unsigned count; the caller guarantees it fits a size_t.
	static void codec_append_size(std::string &out, size_t value)
	{
		char buf[24];
		size_t n = 0;
		unsigned long long mag = (unsigned long long)value;

		do
		{
			buf[n++] = (char)('0' + (mag % 10ULL));
			mag /= 10ULL;
		} while (mag != 0);
		while (n > 0) out.push_back(buf[--n]);
	}

	//Labels travel as lowercase hex bytes ("-" for the empty label), so every
	//byte value (NUL, CR/LF, spaces, high bytes) survives without escaping.
	static void codec_append_label(std::string &out, const std::string &label)
	{
		static const char hex_digits[] = "0123456789abcdef";
		size_t i;

		if (label.empty())
		{
			out.push_back('-');
			return;
		}
		out.reserve(out.size() + label.size() * 2);
		for (i = 0; i < label.size(); ++i)
		{
			unsigned char c = (unsigned char)label[i];

			out.push_back(hex_digits[(c >> 4) & 0x0f]);
			out.push_back(hex_digits[c & 0x0f]);
		}
	}

	//Emit one complete document. Roots and children are pushed in reverse so
	//popping yields preorder; seen rejects cycles and shared nodes. A node with
	//more children than the remaining node budget cannot encode: every child
	//would add a node (or fail as null/duplicate), so reject before pushing.
	static bool codec_encode_roots_impl(const std::vector<const tree_node *> &roots, std::string &out)
	{
		std::unordered_set<const tree_node *> seen;
		std::vector<const tree_node *> stack;
		size_t i;
		size_t count = 0;

		if (roots.size() > codec_max_nodes) return false;
		for (i = roots.size(); i > 0; --i)
		{
			if (roots[i - 1] == nullptr) return false;
			stack.push_back(roots[i - 1]);
		}
		out += codec_format_name;
		out += "\nroots ";
		codec_append_size(out, roots.size());
		out.push_back('\n');
		while (!stack.empty())
		{
			const tree_node *node = stack.back();
			tree_sub_node::const_reverse_iterator cit;

			stack.pop_back();
			if (node == nullptr || seen.count(node) != 0) return false;
			if (count >= codec_max_nodes) return false;
			++count;
			if (node->label.size() > codec_max_label) return false;
			if (node->sub_node.size() > codec_max_nodes - count) return false;
			seen.insert(node);
			out += "node ";
			codec_append_ll(out, node->value);
			out.push_back(' ');
			codec_append_ll(out, (long long)node->type);
			out.push_back(' ');
			codec_append_ll(out, (long long)node->property);
			out.push_back(' ');
			codec_append_size(out, node->sub_node.size());
			out.push_back(' ');
			codec_append_label(out, node->label);
			out.push_back('\n');
			for (cit = node->sub_node.rbegin(); cit != node->sub_node.rend(); ++cit)
			{
				const tree_node *child = (const tree_node *)*cit;

				if (child == nullptr) return false;
				stack.push_back(child);
			}
		}
		return true;
	}

	//Clear out on any failure of the unwinding walk above.
	static bool codec_encode_roots(const std::vector<const tree_node *> &roots, std::string &out)
	{
		if (codec_encode_roots_impl(roots, out)) return true;
		out.clear();
		return false;
	}

	//Split a line into space/tab separated fields without copying. Returns the
	//field count, or max_fields + 1 as soon as the line has more fields than the
	//caller accepts. The caller has already rejected leading/trailing
	//whitespace, so every field is non-empty.
	static size_t codec_split_fields(const char *line, size_t len, Codec_field *fields, size_t max_fields)
	{
		size_t count = 0;
		size_t i = 0;

		while (i < len)
		{
			size_t start;

			while (i < len && (line[i] == ' ' || line[i] == '\t')) ++i;
			if (i >= len) break;
			start = i;
			while (i < len && line[i] != ' ' && line[i] != '\t') ++i;
			if (count < max_fields)
			{
				fields[count].ptr = line + start;
				fields[count].len = i - start;
			}
			++count;
			if (count > max_fields) return max_fields + 1;
		}
		return count;
	}

	static bool codec_field_equals(const Codec_field &field, const char *text)
	{
		size_t len = std::strlen(text);

		return field.len == len && std::memcmp(field.ptr, text, len) == 0;
	}

	//Strict signed decimal: an optional '-' and at least one digit, nothing
	//else. Leading whitespace, '+', hex prefixes and trailing junk are rejected.
	//Manual parsing over the delimited field avoids strtoll/errno overhead and
	//never scans past the field boundary (O13), with exact LLONG_MIN/MAX range.
	static bool codec_parse_ll(const Codec_field &field, long long &value)
	{
		size_t i = 0;
		bool neg = false;
		unsigned long long acc = 0;
		unsigned long long limit;

		if (field.len == 0) return false;
		if (field.ptr[0] == '-')
		{
			if (field.len < 2) return false;
			neg = true;
			i = 1;
		}
		limit = neg ? 9223372036854775808ULL : 9223372036854775807ULL;
		for (; i < field.len; ++i)
		{
			unsigned char c = (unsigned char)field.ptr[i];
			unsigned long long d;

			if (c < '0' || c > '9') return false;
			d = (unsigned long long)(c - '0');
			if (acc > (limit - d) / 10ULL) return false;
			acc = acc * 10ULL + d;
		}
		if (neg)
		{
			if (acc == 9223372036854775808ULL) value = LLONG_MIN;
			else value = -(long long)acc;
		}
		else
		{
			value = (long long)acc;
		}
		return true;
	}

	//Strict non-negative decimal for root/child counts: digits only (so '-' and
	//'+' are rejected), no overflow, must fit size_t and the caller's limit.
	static bool codec_parse_size(const Codec_field &field, size_t &value, size_t limit)
	{
		size_t i;
		unsigned long long acc = 0;
		unsigned long long max_value = (unsigned long long)(size_t)-1;

		if (field.len == 0) return false;
		for (i = 0; i < field.len; ++i)
		{
			unsigned char c = (unsigned char)field.ptr[i];
			unsigned long long d;

			if (c < '0' || c > '9') return false;
			d = (unsigned long long)(c - '0');
			if (acc > (max_value - d) / 10ULL) return false;
			acc = acc * 10ULL + d;
		}
		if (acc > (unsigned long long)limit) return false;
		value = (size_t)acc;
		return true;
	}

	static int codec_hex_value(char c)
	{
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		return -1;
	}

	//Decode the label field: "-" means empty, otherwise an even number of hex
	//digits (either case) of at most 2 * 1 MiB. Invalid input leaves label empty.
	static bool codec_parse_label(const Codec_field &field, std::string &label)
	{
		size_t i;

		label.clear();
		if (field.len == 1 && field.ptr[0] == '-') return true;
		if (field.len == 0 || (field.len & 1) != 0) return false;
		if (field.len > codec_max_label * 2) return false;
		for (i = 0; i < field.len; ++i)
		{
			if (codec_hex_value(field.ptr[i]) < 0) return false;
		}
		label.resize(field.len / 2);
		for (i = 0; i < label.size(); ++i)
		{
			label[i] = (char)((codec_hex_value(field.ptr[i * 2]) << 4) |
				codec_hex_value(field.ptr[i * 2 + 1]));
		}
		return true;
	}

	//Append a fresh root through Ctree::new_root while keeping the cost O(1).
	//add_root scans the whole root list for duplicates, which is quadratic for
	//a forest with many roots; moving the existing roots aside preserves the
	//same list order (old roots first, new root last) without that scan.
	static tree_node *codec_new_root(n_tree::Ctree &out, long long value,
		const std::string &label)
	{
		tree_list saved;
		tree_node *node;

		saved.swap(out.list);
		node = out.new_root(value, label);
		out.list.splice(out.list.begin(), saved);
		return node;
	}

	//Append a fresh leaf child through Ctree::new_child in O(1). add_sub_node
	//walks the parent's ancestors for cycle checks and scans existing children
	//for duplicates; for a brand-new leaf neither can fail, so temporarily
	//detaching the parent's context and splicing the old children back in front
	//of the new child preserves the exact result without quadratic behavior on
	//deep chains or high-degree nodes.
	static tree_node *codec_new_child(n_tree::Ctree &out, tree_node *parent,
		long long value, const std::string &label)
	{
		tree_node *saved_parent = parent->parent;
		tree_sub_node saved_children;
		tree_node *node;

		parent->parent = nullptr;
		saved_children.swap(parent->sub_node);
		node = out.new_child(parent, value, label);
		parent->parent = saved_parent;
		parent->sub_node.splice(parent->sub_node.begin(), saved_children);
		return node;
	}

	//Record a short reason (plus the 1-based line when known) and return false.
	static bool codec_fail(std::string *err, const char *reason, size_t line)
	{
		if (err != nullptr)
		{
			char buf[64];
			int n;

			err->assign(reason);
			if (line > 0)
			{
				n = std::snprintf(buf, sizeof(buf), " at line %llu", (unsigned long long)line);
				if (n > 0) err->append(buf, (size_t)n);
			}
		}
		return false;
	}


	// ---- v2 payload-aware helpers (G6) ----
	static tree_node *codec_new_root_payload(n_tree::Ctree &out, long long value,
		const std::string &label, tree_payload &payload)
	{
		tree_list saved;
		tree_node *node;

		(void)value;//node->value is set by the caller through the legacy constructor path
		saved.swap(out.list);
		node = out.new_root(std::move(payload), label);
		out.list.splice(out.list.begin(), saved);
		return node;
	}

	static tree_node *codec_new_child_payload(n_tree::Ctree &out, tree_node *parent,
		long long value, const std::string &label, tree_payload &payload)
	{
		tree_node *saved_parent = parent->parent;
		tree_sub_node saved_children;
		tree_node *node;

		(void)value;
		parent->parent = nullptr;
		saved_children.swap(parent->sub_node);
		node = out.new_child(parent, std::move(payload), label);
		parent->parent = saved_parent;
		parent->sub_node.splice(parent->sub_node.begin(), saved_children);
		return node;
	}

	//Encode one v2 document. Payload encode failures (runtime-only payload,
	//missing to_text, oversized text, etc.) clear out and return false.
	static bool codec_encode_roots_v2_impl(const std::vector<const tree_node *> &roots,
		std::string &out)
	{
		std::unordered_set<const tree_node *> seen;
		std::vector<const tree_node *> stack;
		size_t i;
		size_t count = 0;

		if (roots.size() > codec_max_nodes) return false;
		for (i = roots.size(); i > 0; --i)
		{
			if (roots[i - 1] == nullptr) return false;
			stack.push_back(roots[i - 1]);
		}
		out += codec_format_v2_name;
		out += "\nroots ";
		codec_append_size(out, roots.size());
		out.push_back('\n');
		while (!stack.empty())
		{
			const tree_node *node = stack.back();
			tree_sub_node::const_reverse_iterator cit;
			std::string ptag;
			std::string ptext;
			std::string perr;

			stack.pop_back();
			if (node == nullptr || seen.count(node) != 0) return false;
			if (count >= codec_max_nodes) return false;
			++count;
			if (node->label.size() > codec_max_label) return false;
			if (node->sub_node.size() > codec_max_nodes - count) return false;
			if (!tree_payload_codec::encode(node->payload, ptag, ptext, &perr)) return false;
			if (ptag.empty() || ptext.empty() ||
				ptag.find(' ') != std::string::npos || ptext.find(' ') != std::string::npos ||
				ptag.find('\t') != std::string::npos || ptext.find('\t') != std::string::npos)
			{
				return false;
			}
			seen.insert(node);
			out += "node ";
			codec_append_ll(out, node->value);
			out.push_back(' ');
			codec_append_ll(out, (long long)node->type);
			out.push_back(' ');
			codec_append_ll(out, (long long)node->property);
			out.push_back(' ');
			codec_append_size(out, node->sub_node.size());
			out.push_back(' ');
			codec_append_label(out, node->label);
			out.push_back(' ');
			out += ptag;
			out.push_back(' ');
			out += ptext;
			out.push_back('\n');
			for (cit = node->sub_node.rbegin(); cit != node->sub_node.rend(); ++cit)
			{
				const tree_node *child = (const tree_node *)*cit;

				if (child == nullptr) return false;
				stack.push_back(child);
			}
		}
		return true;
	}

	static bool codec_encode_roots_v2(const std::vector<const tree_node *> &roots,
		std::string &out)
	{
		if (codec_encode_roots_v2_impl(roots, out)) return true;
		out.clear();
		return false;
	}

	static bool codec_fail_v2(std::string *err, const std::string &reason, size_t line)
	{
		return codec_fail(err, reason.c_str(), line);
	}

	//Parse a v2 document into out. Same iterative construction/validation rules
	//as v1 plus strict 8-field node lines and payload decode via registry.
	static bool codec_decode_v2_impl(const std::string &text, n_tree::Ctree &out,
		std::string *err, size_t max_nodes, const tree_payload_registry *registry)
	{
		enum Codec_state
		{
			codec_expect_header = 0,
			codec_expect_roots = 1,
			codec_expect_nodes = 2,
		};
		std::vector<Codec_frame> stack;
		std::string label;
		size_t roots = 0;
		size_t roots_created = 0;
		size_t created = 0;
		size_t pos = 0;
		size_t line_no = 0;
		int state = codec_expect_header;

		while (pos < text.size())
		{
			size_t end = pos;
			size_t len;
			size_t next;
			const char *line;
			size_t nfields;
			Codec_field fields[9];

			while (end < text.size() && text[end] != '\n') ++end;
			len = end - pos;
			if (len > 0 && text[pos + len - 1] == '\r') --len;
			line = text.data() + pos;
			next = (end < text.size()) ? end + 1 : end;
			pos = next;
			++line_no;
			if (len == 0) continue;
			if (line[0] == ' ' || line[0] == '\t' || line[len - 1] == ' ' || line[len - 1] == '\t')
			{
				if (state == codec_expect_header) return codec_fail(err, "bad header", line_no);
				if (state == codec_expect_roots) return codec_fail(err, "bad roots", line_no);
				return codec_fail(err, "bad node line", line_no);
			}
			if (state == codec_expect_header)
			{
				if (len != sizeof(codec_format_v2_name) - 1 ||
					std::memcmp(line, codec_format_v2_name, len) != 0)
				{
					return codec_fail(err, "bad header", line_no);
				}
				state = codec_expect_roots;
				continue;
			}
			if (state == codec_expect_roots)
			{
				nfields = codec_split_fields(line, len, fields, 2);
				if (nfields != 2 || !codec_field_equals(fields[0], "roots") ||
					!codec_parse_size(fields[1], roots, max_nodes))
				{
					return codec_fail(err, "bad roots", line_no);
				}
				state = codec_expect_nodes;
				continue;
			}
			nfields = codec_split_fields(line, len, fields, 8);
			if (nfields != 8 || !codec_field_equals(fields[0], "node"))
			{
				return codec_fail(err, "bad node line", line_no);
			}
			{
				long long value;
				long long type_value;
				long long property_value;
				size_t child_count;
				std::string tag(fields[6].ptr, fields[6].len);
				std::string ptext(fields[7].ptr, fields[7].len);
				std::string perr;
				tree_payload payload;
				tree_node *node;

				if (!codec_parse_ll(fields[1], value)) return codec_fail(err, "invalid value", line_no);
				if (!codec_parse_ll(fields[2], type_value) ||
					type_value < INT_MIN || type_value > INT_MAX)
				{
					return codec_fail(err, "invalid type", line_no);
				}
				if (!codec_parse_ll(fields[3], property_value) ||
					property_value < INT_MIN || property_value > INT_MAX)
				{
					return codec_fail(err, "invalid property", line_no);
				}
				if (!codec_parse_size(fields[4], child_count, max_nodes))
				{
					return codec_fail(err, "invalid child count", line_no);
				}
				if (!codec_parse_label(fields[5], label)) return codec_fail(err, "invalid label", line_no);
				if (!tree_payload_codec::decode(tag, ptext, payload, registry, &perr))
				{
					std::string reason = "invalid payload";

					if (!perr.empty())
					{
						reason += ": ";
						reason += perr;
					}
					return codec_fail_v2(err, reason, line_no);
				}
				while (!stack.empty() && stack.back().remaining == 0) stack.pop_back();
				if (created >= max_nodes) return codec_fail(err, "too many nodes", line_no);
				if (stack.empty())
				{
					if (roots_created >= roots)
					{
						return codec_fail(err, "unexpected extra node", line_no);
					}
					node = codec_new_root_payload(out, value, label, payload);
					if (node == nullptr) return codec_fail(err, "cannot create root", line_no);
					++roots_created;
				}
				else
				{
					node = codec_new_child_payload(out, stack.back().node, value, label, payload);
					if (node == nullptr) return codec_fail(err, "cannot create child", line_no);
					--stack.back().remaining;
				}
				node->value = value;
				node->type = (int)type_value;
				node->property = (int)property_value;
				++created;
				{
					Codec_frame frame;

					frame.node = node;
					frame.remaining = child_count;
					stack.push_back(frame);
				}
			}
		}
		if (state == codec_expect_header) return codec_fail(err, "bad header", 0);
		if (state == codec_expect_roots) return codec_fail(err, "bad roots", 0);
		while (!stack.empty() && stack.back().remaining == 0) stack.pop_back();
		if (!stack.empty()) return codec_fail(err, "missing children", line_no);
		if (roots_created != roots) return codec_fail(err, "missing nodes", line_no);
		return true;
	}

	//First non-empty line (without trailing CR) for decode_auto header detection.
	static std::string codec_peek_header(const std::string &text)
	{
		size_t pos = 0;

		while (pos < text.size())
		{
			size_t end = pos;
			size_t len;

			while (end < text.size() && text[end] != '\n') ++end;
			len = end - pos;
			if (len > 0 && text[pos + len - 1] == '\r') --len;
			if (len != 0) return std::string(text.data() + pos, len);
			pos = (end < text.size()) ? end + 1 : end;
		}
		return std::string();
	}

	//Parse one document into out. The caller has already cleared out and will
	//clear it again on failure. Parsing and construction are iterative: a deep
	//chain never recurses, and claimed root/child counts never preallocate.
	static bool codec_decode_impl(const std::string &text, n_tree::Ctree &out,
		std::string *err, size_t max_nodes)
	{
		enum Codec_state
		{
			codec_expect_header = 0,
			codec_expect_roots = 1,
			codec_expect_nodes = 2,
		};
		std::vector<Codec_frame> stack;
		std::string label;
		size_t roots = 0;
		size_t roots_created = 0;
		size_t created = 0;
		size_t pos = 0;
		size_t line_no = 0;
		int state = codec_expect_header;

		while (pos < text.size())
		{
			size_t end = pos;
			size_t len;
			size_t next;
			const char *line;
			size_t nfields;
			Codec_field fields[7];

			while (end < text.size() && text[end] != '\n') ++end;
			len = end - pos;
			if (len > 0 && text[pos + len - 1] == '\r') --len;
			line = text.data() + pos;
			next = (end < text.size()) ? end + 1 : end;
			pos = next;
			++line_no;
			if (len == 0) continue;
			//Only a trailing CR is ignored (CRLF). Space/tab are separators
			//between fields, so a line may neither start nor end with one; this
			//keeps the format strict and rejects whitespace-only filler lines.
			if (line[0] == ' ' || line[0] == '\t' || line[len - 1] == ' ' || line[len - 1] == '\t')
			{
				if (state == codec_expect_header) return codec_fail(err, "bad header", line_no);
				if (state == codec_expect_roots) return codec_fail(err, "bad roots", line_no);
				return codec_fail(err, "bad node line", line_no);
			}
			if (state == codec_expect_header)
			{
				if (len != sizeof(codec_format_name) - 1 ||
					std::memcmp(line, codec_format_name, len) != 0)
				{
					return codec_fail(err, "bad header", line_no);
				}
				state = codec_expect_roots;
				continue;
			}
			if (state == codec_expect_roots)
			{
				nfields = codec_split_fields(line, len, fields, 2);
				if (nfields != 2 || !codec_field_equals(fields[0], "roots") ||
					!codec_parse_size(fields[1], roots, max_nodes))
				{
					return codec_fail(err, "bad roots", line_no);
				}
				state = codec_expect_nodes;
				continue;
			}
			nfields = codec_split_fields(line, len, fields, 6);
			if (nfields != 6 || !codec_field_equals(fields[0], "node"))
			{
				return codec_fail(err, "bad node line", line_no);
			}
			{
				long long value;
				long long type_value;
				long long property_value;
				size_t child_count;
				tree_node *node;

				if (!codec_parse_ll(fields[1], value)) return codec_fail(err, "invalid value", line_no);
				if (!codec_parse_ll(fields[2], type_value) ||
					type_value < INT_MIN || type_value > INT_MAX)
				{
					return codec_fail(err, "invalid type", line_no);
				}
				if (!codec_parse_ll(fields[3], property_value) ||
					property_value < INT_MIN || property_value > INT_MAX)
				{
					return codec_fail(err, "invalid property", line_no);
				}
				if (!codec_parse_size(fields[4], child_count, max_nodes))
				{
					return codec_fail(err, "invalid child count", line_no);
				}
				if (!codec_parse_label(fields[5], label)) return codec_fail(err, "invalid label", line_no);
				while (!stack.empty() && stack.back().remaining == 0) stack.pop_back();
				if (created >= max_nodes) return codec_fail(err, "too many nodes", line_no);
				if (stack.empty())
				{
					if (roots_created >= roots)
					{
						return codec_fail(err, "unexpected extra node", line_no);
					}
					node = codec_new_root(out, value, label);
					if (node == nullptr) return codec_fail(err, "cannot create root", line_no);
					++roots_created;
				}
				else
				{
					node = codec_new_child(out, stack.back().node, value, label);
					if (node == nullptr) return codec_fail(err, "cannot create child", line_no);
					--stack.back().remaining;
				}
				node->type = (int)type_value;
				node->property = (int)property_value;
				++created;
				{
					Codec_frame frame;

					frame.node = node;
					frame.remaining = child_count;
					stack.push_back(frame);
				}
			}
		}
		if (state == codec_expect_header) return codec_fail(err, "bad header", 0);
		if (state == codec_expect_roots) return codec_fail(err, "bad roots", 0);
		while (!stack.empty() && stack.back().remaining == 0) stack.pop_back();
		if (!stack.empty()) return codec_fail(err, "missing children", line_no);
		if (roots_created != roots) return codec_fail(err, "missing nodes", line_no);
		return true;
	}
}

int Ctree_codec::my_init(void *p)
{
	this->name = "Ctree_codec";
	this->alias = "tree_codec";
	return 0;
}

Ctree_codec::Ctree_codec()
{
	this->my_init();
}

Ctree_codec::~Ctree_codec()
{
}

//Format identifier used by the encoded document header.
const char *Ctree_codec::format()
{
	return codec_format_name;
}

//Encode one root subtree as a single-root forest. A null root or any walk
//failure (cycle, shared node, null child, limit overflow) clears out.
bool Ctree_codec::encode(const tree_node *root, std::string &out)
{
	std::vector<const tree_node *> roots;

	out.clear();
	if (root == nullptr) return false;
	roots.push_back(root);
	return codec_encode_roots(roots, out);
}

//Encode every root of a Ctree forest in list order. An empty forest is valid
//and produces the header plus "roots 0"; null roots and limit overflow fail.
bool Ctree_codec::encode(const n_tree::Ctree &tree, std::string &out)
{
	std::vector<const tree_node *> roots;
	tree_list::const_iterator it;

	out.clear();
	if (tree.list.size() > codec_max_nodes) return false;
	for (it = tree.list.begin(); it != tree.list.end(); ++it)
	{
		if (*it == nullptr) return false;
		roots.push_back(*it);
	}
	return codec_encode_roots(roots, out);
}

//Decode text into out. Existing owned/external roots are detached first; new
//nodes are owned by out. Failure leaves out empty and records a short reason.
bool Ctree_codec::decode(const std::string &text, n_tree::Ctree &out,
	std::string *err, size_t max_nodes)
{
	out.clear();
	if (err != nullptr) err->clear();
	if (max_nodes > codec_max_nodes) max_nodes = codec_max_nodes;
	if (!codec_decode_impl(text, out, err, max_nodes))
	{
		out.clear();
		if (err != nullptr && err->empty()) err->assign("decode failed");
		return false;
	}
	return true;
}


const char *Ctree_codec::format_v2()
{
	return codec_format_v2_name;
}

bool Ctree_codec::encode_v2(const tree_node *root, std::string &out)
{
	std::vector<const tree_node *> roots;

	out.clear();
	if (root == nullptr) return false;
	roots.push_back(root);
	return codec_encode_roots_v2(roots, out);
}

bool Ctree_codec::encode_v2(const n_tree::Ctree &tree, std::string &out)
{
	std::vector<const tree_node *> roots;
	tree_list::const_iterator it;

	out.clear();
	if (tree.list.size() > codec_max_nodes) return false;
	for (it = tree.list.begin(); it != tree.list.end(); ++it)
	{
		if (*it == nullptr) return false;
		roots.push_back(*it);
	}
	return codec_encode_roots_v2(roots, out);
}

bool Ctree_codec::decode_v2(const std::string &text, n_tree::Ctree &out,
	std::string *err, size_t max_nodes, const tree_payload_registry *registry)
{
	out.clear();
	if (err != nullptr) err->clear();
	if (max_nodes > codec_max_nodes) max_nodes = codec_max_nodes;
	if (!codec_decode_v2_impl(text, out, err, max_nodes, registry))
	{
		out.clear();
		if (err != nullptr && err->empty()) err->assign("decode failed");
		return false;
	}
	return true;
}

bool Ctree_codec::decode_auto(const std::string &text, n_tree::Ctree &out,
	std::string *err, size_t max_nodes, const tree_payload_registry *registry)
{
	std::string header = codec_peek_header(text);

	out.clear();
	if (err != nullptr) err->clear();
	if (header == codec_format_name)
	{
		return Ctree_codec::decode(text, out, err, max_nodes);
	}
	if (header == codec_format_v2_name)
	{
		return Ctree_codec::decode_v2(text, out, err, max_nodes, registry);
	}
	if (err != nullptr) err->assign("bad header");
	return false;
}

#ifndef TREE_CODEC_TEST
#define TREE_CODEC_TEST 0//1
#endif

#if TREE_CODEC_TEST
#include <iostream>
int main()
{
	std::cout << "TREE_CODEC_TEST\n\n";

	return 0;
}
#endif
