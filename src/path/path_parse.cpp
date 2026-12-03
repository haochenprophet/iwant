#include "path_parse.h"

#include <string.h>

#ifndef PATH_PARSE_TEST
#define PATH_PARSE_TEST 0//1
#endif

namespace n_path {

	static bool path_is_scheme_char(char c, bool first)
	{
		if (first) return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
		return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
			(c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
	}

	static std::string path_win_sep(const std::string &path)
	{
		std::string out = path;

		for (size_t i = 0; i < out.size(); ++i)
		{
			if (out[i] == '/') out[i] = '\\';
		}
		return out;
	}

	static size_t path_win_prefix(const std::string &s, size_t &drive_len, bool &extended, bool &unc)
	{
		size_t pos = 0;

		drive_len = 0;
		extended = false;
		unc = false;
		if (s.compare(0, 4, "\\\\?\\") == 0) { extended = true; pos = 4; }
		else if (s.compare(0, 4, "\\\\.\\") == 0) { extended = true; pos = 4; }
		if (s.compare(pos, 4, "UNC\\") == 0) { unc = true; return pos; }
		if (s.compare(pos, 2, "\\\\") == 0) { unc = true; return pos; }
		if (s.size() >= pos + 2 && s[pos + 1] == ':' &&
			((s[pos] >= 'A' && s[pos] <= 'Z') || (s[pos] >= 'a' && s[pos] <= 'z')))
		{
			drive_len = 2;
		}
		return pos;
	}

	static void path_split_comps(const std::string &rest, char sep, std::vector<std::string> &comps)
	{
		size_t begin = 0;

		comps.clear();
		while (begin <= rest.size())
		{
			size_t end = rest.find(sep, begin);
			std::string item = rest.substr(begin, end == std::string::npos ? std::string::npos : end - begin);

			if (!item.empty() && item != ".") comps.push_back(item);
			if (end == std::string::npos) break;
			begin = end + 1;
		}
	}

	static std::string path_raw_last(const std::string &s, char sep)
	{
		size_t pos = s.rfind(sep);

		if (pos == std::string::npos) return s;
		return s.substr(pos + 1);
	}

	static std::string path_raw_dir(const std::string &s, char sep)
	{
		std::string t = s;
		size_t pos;

		if (t.empty()) return std::string();
		// keep "C:\" and "/" roots intact, drop a single trailing separator elsewhere
		if (t.size() > 1 && (t[t.size() - 1] == sep))
		{
			// "C:\" / "\\server\share\" keep one; plain "a\" -> "a"
			if (!(t.size() == 3 && t[1] == ':') && !(t.size() >= 2 && t[0] == sep && t[1] == sep))
				t.erase(t.size() - 1);
		}
		pos = t.rfind(sep);
		if (pos == std::string::npos) return std::string();
		if (pos == 0) return std::string(1, sep);
		if (pos == 1 && t.size() >= 2 && t[0] == sep && t[1] == sep) return std::string(2, sep);
		return t.substr(0, pos);
	}

} // namespace n_path

CpathParse::CpathParse()
{
	this->name = "CpathParse";
	this->alias = "path_parse";
}

int CpathParse::my_init(void *p)
{
	this->name = "CpathParse";
	this->alias = "path_parse";
	return 0;
}

size_t CpathParse::my_size()
{
	return sizeof(CpathParse);
}

PathFlavor CpathParse::detect(const std::string &path)
{
	if (path.empty()) return PathFlavor::windows;
	if (path.compare(0, 2, "\\\\") == 0) return PathFlavor::windows;
	if (path.size() >= 2 && path[1] == ':') return PathFlavor::windows;
	if (path.find('\\') != std::string::npos) return PathFlavor::windows;
	return PathFlavor::posix;
}

std::string CpathParse::flavor_name(PathFlavor f)
{
	return f == PathFlavor::windows ? std::string("windows") :
		(f == PathFlavor::posix ? std::string("posix") : std::string("auto"));
}

char CpathParse::separator(PathFlavor f)
{
	return f == PathFlavor::posix ? '/' : '\\';
}

bool CpathParse::is_url(const std::string &path)
{
	size_t i;

	if (path.empty()) return false;
	if (!path_is_scheme_char(path[0], true)) return false;
	for (i = 1; i < path.size(); ++i)
	{
		if (path[i] == ':')
		{
			// single-letter scheme is not a URL: it is a Windows drive ("C:\a").
			return i >= 2 && i + 1 < path.size();
		}
		if (!path_is_scheme_char(path[i], false)) return false;
	}
	return false;
}

bool CpathParse::is_absolute(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (!split(path, parts, f)) return false;
	return parts.absolute;
}

bool CpathParse::is_relative(const std::string &path, PathFlavor f)
{
	return !is_absolute(path, f);
}

bool CpathParse::split(const std::string &path, CpathParts &out, PathFlavor f)
{
	out = CpathParts();
	if (path.empty()) return false;
	if (f == PathFlavor::auto_detect) f = detect(path);

	if (f == PathFlavor::windows)
	{
		std::string s = path_win_sep(path);
		size_t dlen = 0;
		bool extended = false;
		bool unc = false;
		size_t pos = path_win_prefix(s, dlen, extended, unc);
		std::string prefix = s.substr(0, pos);

		out.extended = extended;
		if (unc)
		{
			// "\\?\UNC\server\share\rest" or "\\server\share\rest"
			bool ext_unc = (s.compare(pos, 4, "UNC\\") == 0);
			size_t server_start = ext_unc ? pos + 4 : pos + 2;
			size_t server_end;
			size_t share_end;
			std::string server;
			std::string share;

			server_end = s.find('\\', server_start);
			if (server_end == std::string::npos) return false;
			share_end = s.find('\\', server_end + 1);
			server = s.substr(server_start, server_end - server_start);
			share = s.substr(server_end + 1, share_end == std::string::npos ?
				std::string::npos : share_end - server_end - 1);
			if (server.empty() || share.empty()) return false;
			out.unc = true;
			out.unc_server = server;
			out.unc_share = share;
			out.root = extended ? (prefix + "UNC\\" + server + "\\" + share + "\\")
				: ("\\\\" + server + "\\" + share + "\\");
			out.absolute = true;
			{
				std::string rest = share_end == std::string::npos ? std::string() : s.substr(share_end + 1);

				path_split_comps(rest, '\\', out.comps);
			}
		}
		else if (dlen == 2)
		{
			std::string drive = s.substr(pos, 2);

			out.has_drive = true;
			out.drive = drive;
			if (s.size() > pos + 2 && s[pos + 2] == '\\')
			{
				out.absolute = true;
				out.root = (extended ? prefix : "") + drive + "\\";
				path_split_comps(s.substr(pos + 3), '\\', out.comps);
			}
			else
			{
				out.root = (extended ? prefix : "") + drive;
				path_split_comps(s.substr(pos + 2), '\\', out.comps);
			}
		}
		else if (pos + 1 < s.size() && s[pos] == '\\')
		{
			out.absolute = true;
			out.root = (extended ? prefix : "") + "\\";
			path_split_comps(s.substr(pos + 1), '\\', out.comps);
		}
		else
		{
			path_split_comps(s.substr(pos), '\\', out.comps);
		}
	}
	else
	{
		if (path.compare(0, 2, "//") == 0)
		{
			out.absolute = true;
			if (path.size() > 2 && path[2] == '/') out.root = "/";
			else out.root = "//";
			path_split_comps(path.substr(out.root.size()), '/', out.comps);
		}
		else if (!path.empty() && path[0] == '/')
		{
			out.absolute = true;
			out.root = "/";
			path_split_comps(path.substr(1), '/', out.comps);
		}
		else
		{
			path_split_comps(path, '/', out.comps);
		}
	}

	{
		char sep = separator(f);
		std::string s = f == PathFlavor::windows ? path_win_sep(path) : path;
		std::string last = path_raw_last(s, sep);

		if (!last.empty() && last != ".")
		{
			out.base = last;
			out.dir = path_raw_dir(s, sep);
			{
				size_t dot = last.rfind('.');

				if (dot != std::string::npos && dot > 0)
				{
					out.ext = last.substr(dot);
				}
			}
		}
		else if (f == PathFlavor::posix && !s.empty() && s[s.size() - 1] == '/')
		{
			out.base = std::string();
			out.dir = path_raw_dir(s, sep);
		}
	}
	return true;
}

std::string CpathParse::root(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (!split(path, parts, f)) return std::string();
	return parts.root;
}

std::vector<std::string> CpathParse::components(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (!split(path, parts, f)) return std::vector<std::string>();
	return parts.comps;
}

std::string CpathParse::to_separator(const std::string &path, char sep, PathFlavor f)
{
	std::string out = path;

	if (f == PathFlavor::auto_detect) f = detect(path);
	if (f == PathFlavor::posix) return out;
	for (size_t i = 0; i < out.size(); ++i)
	{
		if (out[i] == '/' || out[i] == '\\') out[i] = sep;
	}
	return out;
}

std::string CpathParse::dirname(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (path.empty()) return std::string();
	if (f == PathFlavor::auto_detect) f = detect(path);
	if (!split(path, parts, f)) return std::string();

	if (f == PathFlavor::posix)
	{
		std::string s = path;

		if (s.size() > parts.root.size() && s[s.size() - 1] == '/')
		{
			return s.substr(0, s.size() - 1);
		}
		{
			size_t pos = s.rfind('/');

			if (pos == std::string::npos) return std::string();
			if (pos == 0) return std::string("/");
			if (pos == 1 && s[0] == '/' && s[1] == '/') return std::string("//");
			return s.substr(0, pos);
		}
	}

	{
		std::string s = path;
		char sep = '\\';

		if (s.size() > parts.root.size() && (s[s.size() - 1] == sep || s[s.size() - 1] == '/'))
		{
			return s.substr(0, s.size() - 1);
		}
		if (parts.unc && parts.comps.empty()) return s;
		{
			size_t last_bs = s.rfind('\\');
			size_t last_fs = s.rfind('/');
			size_t pos = last_bs;
			std::string head;

			if (last_fs != std::string::npos && (pos == std::string::npos || last_fs > pos)) pos = last_fs;
			if (pos == std::string::npos) return std::string();
			head = s.substr(0, pos);
			if (head.size() == 2 && head[1] == ':')
			{
				return parts.absolute ? parts.root : head;
			}
			return head;
		}
	}
}
std::string CpathParse::basename(const std::string &path)
{
	PathFlavor f = detect(path);
	char sep = separator(f);
	std::string s = f == PathFlavor::windows ? path_win_sep(path) : path;

	if (s.empty()) return std::string();
	if (f == PathFlavor::windows)
	{
		CpathParts parts;

		if (split(path, parts, f) && parts.unc && parts.comps.empty() &&
			(s.empty() || s[s.size() - 1] != sep)) return std::string();
	}
	return path_raw_last(s, sep);
}

std::string CpathParse::ext(const std::string &path)
{
	std::string base = basename(path);
	size_t dot = base.rfind('.');

	if (dot == std::string::npos || dot == 0) return std::string();
	return base.substr(dot);
}

std::string CpathParse::stem(const std::string &path)
{
	std::string base = basename(path);
	std::string e = ext(path);

	if (e.empty()) return base;
	return base.substr(0, base.size() - e.size());
}


namespace n_path {

	static void path_resolve_comps(const std::vector<std::string> &raw, bool absolute,
		std::vector<std::string> &out)
	{
		out.clear();
		for (size_t i = 0; i < raw.size(); ++i)
		{
			const std::string &item = raw[i];

			if (item.empty() || item == ".") continue;
			if (item == "..")
			{
				if (!out.empty() && out.back() != "..") out.pop_back();
				else if (!absolute) out.push_back("..");
				continue;
			}
			out.push_back(item);
		}
	}

	static std::string path_join_comps(const std::vector<std::string> &comps, char sep)
	{
		std::string out;

		for (size_t i = 0; i < comps.size(); ++i)
		{
			if (i) out.push_back(sep);
			out += comps[i];
		}
		return out;
	}

} // namespace n_path

std::string CpathParse::normalize(const std::string &path, PathFlavor f, bool keep_trailing)
{
	CpathParts parts;
	std::vector<std::string> raw;
	std::vector<std::string> comps;
	std::string root;
	char sep;
	bool absolute;
	std::string out;

	if (path.empty()) return std::string(".");
	if (f == PathFlavor::auto_detect) f = detect(path);
	sep = separator(f);
	absolute = is_absolute(path, f);
	if (!split(path, parts, f)) return path;

	if (f == PathFlavor::windows)
	{
		std::string s = path_win_sep(path);
		size_t pos = 0;
		bool extended = false;
		bool unc = false;
		size_t dlen = 0;
		std::string prefix;

		pos = path_win_prefix(s, dlen, extended, unc);
		prefix = s.substr(0, pos);
		if (unc)
		{
			size_t server_start;
			size_t server_end;
			size_t share_end;
			std::string base_prefix;

			if (s.compare(pos, 4, "UNC\\") == 0)
			{
				server_start = pos + 4;
				base_prefix = prefix + "UNC\\";
			}
			else
			{
				server_start = pos + 2;
				base_prefix = "\\\\";
			}
			server_end = s.find('\\', server_start);
			if (server_end != std::string::npos)
			{
				share_end = s.find('\\', server_end + 1);
				root = base_prefix + s.substr(server_start, server_end - server_start) + "\\" +
					s.substr(server_end + 1, share_end == std::string::npos ?
						std::string::npos : share_end - server_end - 1) + "\\";
				if (share_end != std::string::npos) path_split_comps(s.substr(share_end + 1), '\\', raw);
			}
		}
		else if (dlen == 2)
		{
			std::string drive = s.substr(pos, 2);

			if (s.size() > pos + 2 && s[pos + 2] == '\\')
			{
				root = (extended ? prefix : "") + drive + "\\";
				path_split_comps(s.substr(pos + 3), '\\', raw);
			}
			else
			{
				std::string rest = s.substr(pos + 2);

				root = (extended ? prefix : "") + drive;
				path_split_comps(rest, '\\', raw);
			}
		}
		else if (pos < s.size() && s[pos] == '\\')
		{
			root = (extended ? prefix : "") + "\\";
			path_split_comps(s.substr(pos + 1), '\\', raw);
		}
		else
		{
			path_split_comps(s.substr(pos), '\\', raw);
		}
	}
	else
	{
		root = parts.root;
		if (root == "//") path_split_comps(path.substr(2), '/', raw);
		else if (root == "/") path_split_comps(path.substr(1), '/', raw);
		else path_split_comps(path, '/', raw);
	}

	path_resolve_comps(raw, absolute, comps);
	out = root + path_join_comps(comps, sep);
	if (out.empty()) return std::string(".");
	if (keep_trailing && !comps.empty() && (out[out.size() - 1] != sep)) out.push_back(sep);
	return out;
}

std::string CpathParse::join(const std::string &base, const std::string &ref, PathFlavor f)
{
	char sep;
	CpathParts ref_parts;
	CpathParts base_parts;
	std::string drive;

	if (f == PathFlavor::auto_detect) f = base.empty() ? detect(ref) : detect(base);
	sep = separator(f);
	if (ref.empty())
	{
		if (base.empty()) return std::string();
		if (base[base.size() - 1] == sep || (f == PathFlavor::windows && base[base.size() - 1] == '/'))
			return base;
		return base + sep;
	}
	if (f == PathFlavor::posix)
	{
		if (ref[0] == '/') return ref;
		if (base.empty()) return ref;
		if (base[base.size() - 1] == '/') return base + ref;
		return base + sep + ref;
	}
	// windows: drive-qualified ref wins; rooted ref keeps the base drive
	split(ref, ref_parts, f);
	if (!ref_parts.root.empty() && ref_parts.has_drive) return ref;
	if (!ref_parts.root.empty() && !ref_parts.has_drive && !base.empty())
	{
		split(base, base_parts, f);
		drive = base_parts.drive;
		return drive + ref;
	}
	if (!ref_parts.root.empty()) return ref;
	if (base.empty()) return ref;
	if (base[base.size() - 1] == sep || base[base.size() - 1] == '/') return base + ref;
	return base + sep + ref;
}

std::string CpathParse::relative(const std::string &target, const std::string &base, PathFlavor f)
{
	CpathParts tp;
	CpathParts bp;
	std::vector<std::string> out;
	char sep;
	size_t common = 0;

	if (target.empty()) return std::string();
	if (f == PathFlavor::auto_detect) f = detect(target);
	sep = separator(f);
	if (!split(target, tp, f) || !split(base, bp, f)) return normalize(target, f);
	if (f == PathFlavor::windows && tp.drive != bp.drive) return normalize(target, f);
	if (tp.unc != bp.unc || tp.unc_server != bp.unc_server || tp.unc_share != bp.unc_share)
		return normalize(target, f);
	while (common < tp.comps.size() && common < bp.comps.size() &&
		tp.comps[common] == bp.comps[common]) ++common;
	for (size_t i = common; i < bp.comps.size(); ++i) out.push_back("..");
	for (size_t i = common; i < tp.comps.size(); ++i) out.push_back(tp.comps[i]);
	if (out.empty()) return std::string(".");
	return path_join_comps(out, sep);
}

bool CpathParse::has_drive(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (f == PathFlavor::auto_detect) f = detect(path);
	if (f != PathFlavor::windows) return false;
	if (!split(path, parts, f)) return false;
	return parts.has_drive || parts.unc; // ntpath.splitdrive: UNC server/share counts as a drive
}

std::string CpathParse::drive(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (f == PathFlavor::auto_detect) f = detect(path);
	if (f != PathFlavor::windows) return std::string();
	if (!split(path, parts, f)) return std::string();
	if (parts.unc) return "\\\\" + parts.unc_server + "\\" + parts.unc_share; // ntpath.splitdrive form
	return parts.drive;
}

bool CpathParse::is_rooted(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (f == PathFlavor::auto_detect) f = detect(path);
	if (f != PathFlavor::windows) return false;
	if (!split(path, parts, f)) return false;
	return parts.absolute && !parts.has_drive && !parts.unc;
}

bool CpathParse::is_unc(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (f == PathFlavor::auto_detect) f = detect(path);
	if (f != PathFlavor::windows) return false;
	if (!split(path, parts, f)) return false;
	return parts.unc;
}

bool CpathParse::is_extended(const std::string &path, PathFlavor f)
{
	if (f == PathFlavor::auto_detect) f = detect(path);
	if (f != PathFlavor::windows) return false;
	return path.compare(0, 4, "\\\\?\\") == 0 || path.compare(0, 4, "//?/") == 0;
}

bool CpathParse::is_device(const std::string &path, PathFlavor f)
{
	if (f == PathFlavor::auto_detect) f = detect(path);
	if (f != PathFlavor::windows) return false;
	if (path.compare(0, 4, "\\\\.\\") == 0) return true;
	if (path.compare(0, 4, "//./") == 0) return true;
	return false;
}

bool CpathParse::is_drive_relative(const std::string &path, PathFlavor f)
{
	CpathParts parts;

	if (f == PathFlavor::auto_detect) f = detect(path);
	if (f != PathFlavor::windows) return false;
	if (!split(path, parts, f)) return false;
	return parts.has_drive && !parts.absolute;
}

std::string CpathParse::win_normcase(const std::string &path)
{
	std::string out = path_win_sep(path);

	for (size_t i = 0; i < out.size(); ++i)
	{
		if (out[i] >= 'A' && out[i] <= 'Z') out[i] = (char)(out[i] - 'A' + 'a');
	}
	return out;
}

bool CpathParse::equal(const std::string &a, const std::string &b, PathFlavor f)
{
	if (f == PathFlavor::auto_detect) f = detect(a);

	if (f == PathFlavor::windows)
	{
		CpathParts pa;
		CpathParts pb;

		if (!split(a, pa, f) || !split(b, pb, f)) return a == b;
		if (pa.unc != pb.unc || pa.unc_server != pb.unc_server ||
			pa.unc_share != pb.unc_share || pa.extended != pb.extended) return false;
		return win_normcase(normalize(a, f)) == win_normcase(normalize(b, f));
	}
	return a == b;
}

std::string CpathParse::win_trim_trailing(const std::string &path)
{
	CpathParts parts;
	std::string root;
	std::string out;

	if (path.empty()) return path;
	if (is_extended(path, PathFlavor::windows)) return path;
	if (is_device(path, PathFlavor::windows)) return path;
	if (!split(path, parts, PathFlavor::windows)) return path;
	root = parts.root;
	for (size_t i = 0; i < parts.comps.size(); ++i)
	{
		std::string comp = parts.comps[i];
		size_t end;

		if (comp == "..") continue;
		end = comp.size();
		while (end > 0 && (comp[end - 1] == ' ' || comp[end - 1] == '.')) --end;
		comp = comp.substr(0, end);
		if (comp.empty()) continue;
		if (!out.empty()) out.push_back('\\');
		out += comp;
	}
	if (out.empty()) return root.empty() ? std::string(".") : root;
	return root + out;
}

int CpathParse::component_count(const std::string &path, PathFlavor f)
{
	return (int)components(path, f).size();
}

std::string CpathParse::component_at(const std::string &path, int index, PathFlavor f)
{
	std::vector<std::string> comps = components(path, f);

	if (index < 0 || (size_t)index >= comps.size()) return std::string();
	return comps[(size_t)index];
}

std::string CpathParse::parent(const std::string &path, PathFlavor f)
{
	if (path.empty()) return std::string();
	if (f == PathFlavor::auto_detect) f = detect(path);
	return dirname(path, f);
}

std::vector<std::string> CpathParse::ancestors(const std::string &path, PathFlavor f)
{
	std::vector<std::string> out;
	std::string current = path;
	std::string next;
	size_t guard = 0;

	if (path.empty()) return out;
	if (f == PathFlavor::auto_detect) f = detect(path);
	while (guard++ < 256)
	{
		next = dirname(current, f);
		if (next.empty() || next == current) break;
		out.push_back(next);
		current = next;
	}
	return out;
}

#if PATH_PARSE_TEST
#include <iostream>
int main()
{
	CpathParts parts;

	CpathParse::split("C:/a/b.txt", parts, PathFlavor::windows);
	std::cout << "root=" << parts.root << " drive=" << parts.drive
		<< " abs=" << parts.absolute << " base=" << parts.base << std::endl;
	return 0;
}
#endif
