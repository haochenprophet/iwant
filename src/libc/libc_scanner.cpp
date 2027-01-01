#include "libc_scanner.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

namespace n_libc {

namespace {

struct AliasInfo
{
	bool callable;
	std::vector<std::string> headers;
	std::vector<std::string> packages;
};

typedef std::map<std::string, AliasInfo> AliasMap;

struct TrieNode
{
	std::map<char, size_t> next;
	std::string alias;
};

static bool ident_start(char c)
{
	return std::isalpha((unsigned char)c) || c == '_';
}

static bool ident_char(char c)
{
	return std::isalnum((unsigned char)c) || c == '_';
}

static bool boundary_char(char c)
{
	return !ident_char(c);
}

static void add_unique(std::vector<std::string> &v, const std::string &s)
{
	if (s.empty()) return;
	if (std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
}

static AliasMap build_aliases(const ClibcRegistry &reg, bool include_descriptors)
{
	AliasMap out;

	for (size_t i = 0; i < reg.all().size(); ++i)
	{
		const LibcSignature &sig = reg.all()[i];
		bool bound = sig.thunk != nullptr;

		if (!bound && !include_descriptors) continue;
		AliasInfo &info = out[sig.alias];

		if (bound) info.callable = true;
		add_unique(info.headers, sig.header);
		add_unique(info.packages, sig.package);
	}
	return out;
}

static void build_positions(const std::string &text, std::vector<size_t> &line_starts)
{
	line_starts.clear();
	line_starts.push_back(0);
	for (size_t i = 0; i < text.size(); ++i)
	{
		if (text[i] == '\n') line_starts.push_back(i + 1);
	}
}

static void position_of(const std::vector<size_t> &line_starts, size_t offset, size_t &line, size_t &column)
{
	std::vector<size_t>::const_iterator it = std::upper_bound(line_starts.begin(), line_starts.end(), offset);

	line = (size_t)(it - line_starts.begin());
	if (line == 0) line = 1;
	column = offset - line_starts[line - 1] + 1;
}

static void fill_match(ClibcScanMatch &m, const std::string &alias, size_t offset,
	size_t length, bool call, const AliasInfo &info, const std::vector<size_t> &line_starts)
{
	m.alias = alias;
	m.offset = offset;
	m.length = length;
	m.call = call;
	m.callable = info.callable;
	m.headers = info.headers;
	m.packages = info.packages;
	position_of(line_starts, offset, m.line, m.column);
}

static void scan_tokens(const std::string &text, const AliasMap &aliases,
	const ClibcScannerOptions &opt, const std::vector<size_t> &line_starts,
	std::vector<ClibcScanMatch> &out)
{
	size_t i = 0;
	bool in_line_comment = false;
	bool in_block_comment = false;

	while (i < text.size() && out.size() < opt.max_matches)
	{
		char c = text[i];

		if (in_line_comment)
		{
			if (c == '\n') in_line_comment = false;
			++i;
			continue;
		}
		if (in_block_comment)
		{
			if (c == '*' && i + 1 < text.size() && text[i + 1] == '/')
			{
				in_block_comment = false;
				i += 2;
			}
			else ++i;
			continue;
		}
		if (opt.mode == libc_scan_code)
		{
			if (c == '/' && i + 1 < text.size() && text[i + 1] == '/')
			{
				in_line_comment = true;
				i += 2;
				continue;
			}
			if (c == '/' && i + 1 < text.size() && text[i + 1] == '*')
			{
				in_block_comment = true;
				i += 2;
				continue;
			}
			if (c == '"' || c == '\'')
			{
				char quote = c;

				++i;
				while (i < text.size())
				{
					if (text[i] == '\\' && i + 1 < text.size()) { i += 2; continue; }
					if (text[i] == quote) { ++i; break; }
					if (text[i] == '\n' && quote == '\'') { ++i; break; }
					++i;
				}
				continue;
			}
		}
		if (!ident_start(c))
		{
			++i;
			continue;
		}
		size_t start = i;

		++i;
		while (i < text.size() && ident_char(text[i])) ++i;
		std::string token = text.substr(start, i - start);
		AliasMap::const_iterator it = aliases.find(token);

		if (it == aliases.end())
		{
			/* A compound token can still contain an alias only in raw mode;
			   raw mode wants identifier tokens, so no substring fallback. */
			continue;
		}
		size_t j = i;
		while (j < text.size() && std::isspace((unsigned char)text[j])) ++j;
		bool call = (j < text.size() && text[j] == '(');
		if (opt.require_call && !call) continue;
		ClibcScanMatch m;

		fill_match(m, token, start, token.size(), call, it->second, line_starts);
		out.push_back(m);
	}
}

static bool decode_escape(const std::string &text, size_t &i, std::string &content, std::vector<size_t> &map)
{
	/* i points at backslash.  Returns false at a hard end (unterminated). */
	if (i + 1 >= text.size()) return false;
	char c = text[++i];
	size_t src = i - 1;
	char out = c;

	switch (c)
	{
	case 'n': out = '\n'; break;
	case 't': out = '\t'; break;
	case 'r': out = '\r'; break;
	case '0': out = '\0'; break;
	case '\\': out = '\\'; break;
	case '"': out = '"'; break;
	case '\'': out = '\''; break;
	case 'x':
	{
		unsigned int v = 0;
		int n = 0;

		++i;
		while (i < text.size() && std::isxdigit((unsigned char)text[i]) && n < 2)
		{
			char h = text[i];
			unsigned int d = (unsigned int)(h >= '0' && h <= '9' ? h - '0' : (h >= 'a' && h <= 'f' ? h - 'a' + 10 : h - 'A' + 10));

			v = v * 16 + d;
			++i;
			++n;
		}
		if (n == 0) return false;
		content.push_back((char)v);
		map.push_back(src);
		return true;
	}
	default: out = c; break;
	}
	++i;
	content.push_back(out);
	map.push_back(src);
	return true;
}

static void scan_strings(const std::string &text, const AliasMap &aliases,
	const ClibcScannerOptions &opt, const std::vector<size_t> &line_starts,
	std::vector<ClibcScanMatch> &out)
{
	std::vector<TrieNode> trie(1);

	for (AliasMap::const_iterator it = aliases.begin(); it != aliases.end(); ++it)
	{
		size_t node = 0;

		for (size_t k = 0; k < it->first.size(); ++k)
		{
			char c = it->first[k];
			std::map<char, size_t>::iterator nx = trie[node].next.find(c);

			if (nx == trie[node].next.end())
			{
				size_t id = trie.size();
				trie.push_back(TrieNode());
				trie[node].next[c] = id;
				node = id;
			}
			else node = nx->second;
		}
		trie[node].alias = it->first;
	}

	size_t i = 0;

	while (i < text.size() && out.size() < opt.max_matches)
	{
		if (text[i] != '"') { ++i; continue; }
		size_t lit_start = i;
		size_t q = i + 1;
		std::string content;
		std::vector<size_t> map;
		bool closed = false;

		while (q < text.size())
		{
			char c = text[q];

			if (c == '\\')
			{
				if (!decode_escape(text, q, content, map)) break;
				continue;
			}
			if (c == '"') { closed = true; ++q; break; }
			if (c == '\n') break;
			content.push_back(c);
			map.push_back(q);
			++q;
		}
		if (!closed)
		{
			i = q > lit_start ? q : lit_start + 1;
			continue;
		}
		for (size_t p = 0; p < content.size() && out.size() < opt.max_matches;)
		{
			bool prev_boundary = (p == 0) || boundary_char(content[p - 1]);
			size_t node = 0;
			std::string best;
			size_t best_end = p;

			if (prev_boundary)
			{
				for (size_t k = p; k < content.size(); ++k)
				{
					std::map<char, size_t>::const_iterator nx = trie[node].next.find(content[k]);

					if (nx == trie[node].next.end()) break;
					node = nx->second;
					if (!trie[node].alias.empty())
					{
						bool next_boundary = (k + 1 == content.size()) || boundary_char(content[k + 1]);

						if (next_boundary)
						{
							best = trie[node].alias;
							best_end = k + 1;
						}
					}
				}
			}
			if (best.empty()) { ++p; continue; }
			AliasMap::const_iterator it = aliases.find(best);
			ClibcScanMatch m;

			if (it != aliases.end())
			{
				fill_match(m, best, map[p], best.size(), false, it->second, line_starts);
				out.push_back(m);
			}
			p = best_end;
		}
		i = q;
	}
}

static std::string json_escape(const std::string &in)
{
	std::ostringstream os;

	for (size_t i = 0; i < in.size(); ++i)
	{
		unsigned char c = (unsigned char)in[i];

		switch (c)
		{
		case '\\': os << "\\\\"; break;
		case '"': os << "\\\""; break;
		case '\n': os << "\\n"; break;
		case '\r': os << "\\r"; break;
		case '\t': os << "\\t"; break;
		default:
			if (c < 0x20)
			{
				char buf[8];

				std::snprintf(buf, sizeof(buf), "\\u%04x", c);
				os << buf;
			}
			else os << (char)c;
			break;
		}
	}
	return os.str();
}

} // namespace

std::vector<ClibcScanMatch> ClibcScanner::scan(const std::string &text,
	const ClibcRegistry &registry, const ClibcScannerOptions &options)
{
	AliasMap aliases = build_aliases(registry, options.include_descriptors);
	std::vector<size_t> line_starts;
	std::vector<ClibcScanMatch> out;

	build_positions(text, line_starts);
	if (options.mode == libc_scan_strings)
	{
		scan_strings(text, aliases, options, line_starts, out);
	}
	else
	{
		ClibcScannerOptions o = options;

		/* Raw mode must not skip comments or literals. */
		scan_tokens(text, aliases, o, line_starts, out);
	}
	return out;
}

std::string ClibcScanner::to_text(const std::vector<ClibcScanMatch> &matches)
{
	std::ostringstream os;

	for (size_t i = 0; i < matches.size(); ++i)
	{
		const ClibcScanMatch &m = matches[i];

		os << m.line << ":" << m.column << " " << m.alias << " " << (m.call ? "call" : "ref")
			<< " " << (m.callable ? "callable" : "descriptor");
		if (!m.headers.empty())
		{
			os << " headers=";
			for (size_t k = 0; k < m.headers.size(); ++k) os << (k ? "," : "") << m.headers[k];
		}
		if (!m.packages.empty())
		{
			os << " packages=";
			for (size_t k = 0; k < m.packages.size(); ++k) os << (k ? "," : "") << m.packages[k];
		}
		os << "\n";
	}
	return os.str();
}

std::string ClibcScanner::to_json(const std::vector<ClibcScanMatch> &matches)
{
	std::ostringstream os;

	os << "{\"matches\":[";
	for (size_t i = 0; i < matches.size(); ++i)
	{
		const ClibcScanMatch &m = matches[i];

		if (i != 0) os << ",";
		os << "{\"alias\":\"" << json_escape(m.alias) << "\",\"offset\":" << m.offset
			<< ",\"length\":" << m.length << ",\"line\":" << m.line
			<< ",\"column\":" << m.column << ",\"call\":" << (m.call ? "true" : "false")
			<< ",\"callable\":" << (m.callable ? "true" : "false") << ",\"headers\":[";
		for (size_t k = 0; k < m.headers.size(); ++k)
		{
			if (k != 0) os << ",";
			os << "\"" << json_escape(m.headers[k]) << "\"";
		}
		os << "],\"packages\":[";
		for (size_t k = 0; k < m.packages.size(); ++k)
		{
			if (k != 0) os << ",";
			os << "\"" << json_escape(m.packages[k]) << "\"";
		}
		os << "]}";
	}
	os << "],\"count\":" << matches.size() << "}";
	return os.str();
}

}
