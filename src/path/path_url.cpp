#include "path_url.h"
#include "path_parse.h"
#include "uri/uri.h"
#include "uri/uri_codec.h"

#include <string.h>

#ifndef PATH_URL_TEST
#define PATH_URL_TEST 0//1
#endif

namespace n_path {

	static bool path_url_is_alpha(char c)
	{
		return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
	}

	static void path_url_set_error(std::string *err, const char *text)
	{
		if (err != nullptr) *err = text;
	}

	static std::string path_url_backslashes(const std::string &s)
	{
		std::string out = s;

		for (size_t i = 0; i < out.size(); ++i)
		{
			if (out[i] == '/') out[i] = '\\';
		}
		return out;
	}


	static std::string path_url_join_slashes(const std::vector<std::string> &comps)
	{
		std::string out;

		for (size_t i = 0; i < comps.size(); ++i)
		{
			if (i) out.push_back('/');
			out += comps[i];
		}
		return out;
	}

	static std::string path_url_encode_path(const std::string &decoded)
	{
		return CuriCodec::encode(decoded, UriPart::path, false, false);
	}

} // namespace n_path

CpathUrl::CpathUrl()
{
	this->name = "CpathUrl";
	this->alias = "path_url";
}

int CpathUrl::my_init(void *p)
{
	this->name = "CpathUrl";
	this->alias = "path_url";
	return 0;
}

size_t CpathUrl::my_size()
{
	return sizeof(CpathUrl);
}

bool CpathUrl::looks_like_url(const std::string &text)
{
	return CpathParse::is_url(text);
}

std::string CpathUrl::scheme_of(const std::string &url)
{
	Curi u;

	if (u.parse(url) != 0 || !u.valid) return std::string();
	return u.scheme;
}

std::string CpathUrl::authority_of(const std::string &url)
{
	Curi u;

	if (u.parse(url) != 0 || !u.valid) return std::string();
	return u.authority();
}

std::string CpathUrl::path_of(const std::string &url, bool decoded)
{
	Curi u;
	std::string out;

	if (u.parse(url) != 0 || !u.valid) return std::string();
	if (!decoded) return u.path;
	if (CuriCodec::decode(u.path, out, false, nullptr) != 0) return std::string();
	return out;
}

std::string CpathUrl::strip_query_fragment(const std::string &url)
{
	Curi u;
	std::string out;

	if (u.parse(url) != 0 || !u.valid) return url;
	if (u.has_scheme)
	{
		out = u.scheme + ":";
		if (u.has_authority) out += "//" + u.authority();
		out += u.path;
	}
	else
	{
		out = u.path;
	}
	return out;
}

int CpathUrl::url_path_to_fs_path(const std::string &url_path, bool windows,
	std::string &out, std::string *err)
{
	return url_path_to_fs_path_ex(url_path, windows, false, out, err);
}

int CpathUrl::fs_path_to_url_path(const std::string &fs_path, bool windows,
	std::string &out, std::string *err)
{
	CpathParts parts;
	std::string path_part;

	out.clear();
	if (err != nullptr) err->clear();
	if (windows)
	{
		if (!CpathParse::split(fs_path, parts, PathFlavor::windows)) return -1;
		if (!parts.absolute)
		{
			path_url_set_error(err, "filesystem path is not absolute");
			return -1;
		}
		if (parts.unc)
		{
			path_part = "/" + parts.unc_server + "/" + parts.unc_share;
			if (!parts.comps.empty()) path_part += "/" + path_url_join_slashes(parts.comps);
		}
		else if (parts.has_drive)
		{
			path_part = "/" + parts.drive;
			if (!parts.comps.empty()) path_part += "/" + path_url_join_slashes(parts.comps);
		}
		else
		{
			path_part = "/" + path_url_join_slashes(parts.comps);
		}
	}
	else
	{
		if (fs_path.empty() || fs_path[0] != '/')
		{
			path_url_set_error(err, "filesystem path is not absolute");
			return -1;
		}
		path_part = fs_path;
	}
	out = path_url_encode_path(path_part);
	return 0;
}

int CpathUrl::file_url_to_fs_path(const std::string &url, bool windows,
	std::string &out, std::string *err)
{
	Curi u;
	std::string decoded;

	out.clear();
	if (err != nullptr) err->clear();
	if (u.parse(url) != 0 || !u.valid)
	{
		path_url_set_error(err, u.error.empty() ? "invalid URL" : u.error.c_str());
		return -1;
	}
	if (u.scheme != "file")
	{
		path_url_set_error(err, "URL scheme is not file");
		return -1;
	}
	if (!windows) return url_path_to_fs_path(u.path, false, out, err);
	if (!u.host.empty() && u.host != "localhost")
	{
		if (CuriCodec::decode(u.path, decoded, false, err) != 0) return -1;
		{
			std::string rest = decoded;

			if (!rest.empty() && rest[0] == '/') rest = rest.substr(1);
			out = "\\\\" + u.host + "\\" + path_url_backslashes(rest);
		}
		return 0;
	}
	return url_path_to_fs_path(u.path, true, out, err);
}

int CpathUrl::fs_path_to_file_url(const std::string &fs_path, bool windows,
	std::string &out, std::string *err)
{
	CpathParts parts;
	std::string encoded;

	out.clear();
	if (err != nullptr) err->clear();
	if (!windows)
	{
		if (fs_path_to_url_path(fs_path, false, encoded, err) != 0) return -1;
		out = "file://" + encoded;
		return 0;
	}
	if (!CpathParse::split(fs_path, parts, PathFlavor::windows)) return -1;
	if (!parts.absolute)
	{
		path_url_set_error(err, "filesystem path is not absolute");
		return -1;
	}
	if (parts.unc)
	{
		std::string path_part = "/" + parts.unc_share;

		if (!parts.comps.empty()) path_part += "/" + path_url_join_slashes(parts.comps);
		out = "file://" + parts.unc_server + path_url_encode_path(path_part);
		return 0;
	}
	if (fs_path_to_url_path(fs_path, true, encoded, err) != 0) return -1;
	out = "file://" + encoded;
	return 0;
}

int CpathUrl::resolve(const std::string &base, const std::string &ref,
	std::string &out, std::string *err)
{
	Curi b;
	Curi r;
	Curi resolved;

	out.clear();
	if (err != nullptr) err->clear();
	if (b.parse(base) != 0 || !b.valid)
	{
		path_url_set_error(err, "invalid base URL");
		return -1;
	}
	if (r.parse(ref) != 0)
	{
		path_url_set_error(err, "invalid reference URL");
		return -1;
	}
	{
		int ret = b.resolve(b, r, resolved);

		if (ret != 0 || !resolved.valid)
		{
			path_url_set_error(err, "URL resolve failed");
			return -1;
		}
	}
	out = resolved.build();
	return 0;
}


namespace n_path {

	static std::string path_url_collapse_slashes(const std::string &path)
	{
		std::string out;
		size_t i = 0;

		while (i < path.size())
		{
			if (path[i] == '/')
			{
				out.push_back('/');
				while (i < path.size() && path[i] == '/') ++i;
				continue;
			}
			out.push_back(path[i]);
			++i;
		}
		return out;
	}

	static std::string path_url_protect_encoded_slash(const std::string &in)
	{
		std::string out;
		size_t i = 0;

		while (i < in.size())
		{
			if (in[i] == '%' && i + 2 < in.size() &&
				(in[i + 1] == '2' || in[i + 1] == '2') &&
				(in[i + 2] == 'f' || in[i + 2] == 'F'))
			{
				out.push_back('\x01');
				i += 3;
				continue;
			}
			out.push_back(in[i]);
			++i;
		}
		return out;
	}

	static std::string path_url_restore_encoded_slash(const std::string &in)
	{
		std::string out;

		for (size_t i = 0; i < in.size(); ++i)
		{
			if (in[i] == '\x01')
			{
				out += "%2F";
				continue;
			}
			out.push_back(in[i]);
		}
		return out;
	}

} // namespace n_path

std::string CpathUrl::ftp_path_of(const std::string &url)
{
	Curi u;
	std::string path;
	size_t slash;
	size_t semi;

	if (u.parse(url) != 0 || !u.valid) return std::string();
	path = u.path;
	slash = path.rfind('/');
	semi = path.find(';', slash == std::string::npos ? 0 : slash + 1);
	if (semi != std::string::npos && path.compare(semi, 6, ";type=") == 0) path = path.substr(0, semi);
	return path;
}

bool CpathUrl::ftp_is_absolute(const std::string &path)
{
	return !path.empty() && path[0] == '/';
}

std::string CpathUrl::ftp_normalize(const std::string &path)
{
	std::string dotted;
	std::string collapsed;
	bool trailing;

	if (path.empty()) return std::string("/");
	trailing = path[path.size() - 1] == '/';
	dotted = Curi::remove_dot_segments(path);
	collapsed = path_url_collapse_slashes(dotted);
	if (collapsed.empty()) return std::string("/");
	if (trailing && collapsed.size() > 1 && collapsed[collapsed.size() - 1] != '/') collapsed.push_back('/');
	return collapsed;
}

std::string CpathUrl::ftp_parent(const std::string &path)
{
	std::string normalized = ftp_normalize(path);
	size_t pos;

	if (normalized == "/" || normalized.empty()) return std::string("/");
	if (normalized[normalized.size() - 1] == '/') normalized.erase(normalized.size() - 1);
	pos = normalized.rfind('/');
	if (pos == std::string::npos) return std::string();
	if (pos == 0) return std::string("/");
	{
		std::string head = normalized.substr(0, pos);

		if (!head.empty() && head[0] == '/') head.push_back('/');
		return head;
	}
}

std::string CpathUrl::http_path_of(const std::string &url)
{
	Curi u;

	if (u.parse(url) != 0 || !u.valid) return std::string();
	return u.path;
}

std::string CpathUrl::http_normalize_path(const std::string &path)
{
	std::string dotted;

	if (path.empty()) return std::string("/");
	dotted = Curi::remove_dot_segments(path);
	return dotted.empty() ? std::string("/") : dotted;
}

std::string CpathUrl::url_with_query(const std::string &url)
{
	Curi u;
	std::string out;

	if (u.parse(url) != 0 || !u.valid) return std::string();
	out = u.path;
	if (u.has_query) out += "?" + u.query;
	return out;
}

int CpathUrl::url_path_to_fs_path_ex(const std::string &url_path, bool windows,
	bool keep_encoded_slash, std::string &out, std::string *err)
{
	Curi cr;
	std::string work = url_path;
	std::string decoded;

	out.clear();
	if (err != nullptr) err->clear();
	if (keep_encoded_slash) work = path_url_protect_encoded_slash(work);
	if (CuriCodec::decode(work, decoded, false, err) != 0) return -1;
	if (keep_encoded_slash) decoded = path_url_restore_encoded_slash(decoded);
	if (!windows)
	{
		out = decoded;
		return 0;
	}
	if (decoded.compare(0, 2, "//") == 0)
	{
		std::string rest = decoded.substr(2);
		size_t slash = rest.find('/');
		std::string server = slash == std::string::npos ? rest : rest.substr(0, slash);
		std::string tail = slash == std::string::npos ? std::string() : rest.substr(slash + 1);

		if (server.empty()) { path_url_set_error(err, "empty UNC server in URL path"); return -1; }
		out = "\\\\" + server + "\\";
		if (!tail.empty()) out += path_url_backslashes(tail);
		return 0;
	}
	if (decoded.size() >= 3 && decoded[0] == '/' && path_url_is_alpha(decoded[1]) && decoded[2] == ':')
	{
		std::string drive = decoded.substr(1, 2);
		std::string rest = decoded.substr(3);

		if (rest.empty()) out = drive;
		else
		{
			if (rest[0] == '/') rest = rest.substr(1);
			out = drive + "\\" + path_url_backslashes(rest);
		}
		return 0;
	}
	if (!decoded.empty() && decoded[0] == '/')
	{
		out = "\\" + path_url_backslashes(decoded.substr(1));
		return 0;
	}
	path_url_set_error(err, "URL path is not absolute");
	return -1;
}
#if PATH_URL_TEST
#include <iostream>
int main()
{
	std::string path;

	if (CpathUrl::file_url_to_fs_path("file:///C:/a/b.txt", true, path) == 0)
		std::cout << path << std::endl;
	return 0;
}
#endif
