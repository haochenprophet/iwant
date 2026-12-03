#include "code_vcs_transport.h"
#include "code_vcs_remote.h"
#include "code_vcs.h"

#include "http/http_client.h"
#include "http/http_message.h"
#include "ftp/ftp_client.h"
#include "socket/socket_util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

#if WINDOWS_OS
#include <direct.h>
#define CODE_VCS_TRANSPORT_RMDIR(path) _rmdir(path)
#else
#include <unistd.h>
#define CODE_VCS_TRANSPORT_RMDIR(path) rmdir(path)
#endif

//Ccode_vcs_transport (P166): export-bundle + http(s)/ftp clone.
//The protocol is manifest based: the served directory holds MANIFEST (one repo relative path
//per line) plus the exact files a local clone needs. The download lands in a temporary
//repository and the existing local clone protocol finishes the job, so pack decoding, refs,
//HEAD selection and work tree materialization are not duplicated here. All failures print
//"vcs_error: ..." and exit 1, and every partial temporary directory is removed.

namespace n_code_vcs {

	struct code_vcs_transport_url
	{
		std::string scheme;
		std::string user;
		std::string pass;
		std::string host;
		std::string port;
		std::string path;
	};

	static bool transport_is_digit(char c)
	{
		return c >= '0' && c <= '9';
	}

	static int transport_hex_value(char c)
	{
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return c - 'a' + 10;
		if (c >= 'A' && c <= 'F') return c - 'A' + 10;
		return -1;
	}

	static std::string transport_percent_decode(const std::string &text)
	{
		std::string out;
		size_t i;

		out.reserve(text.size());
		for (i = 0; i < text.size(); ++i)
		{
			if (text[i] == '%' && i + 2 < text.size())
			{
				int hi = transport_hex_value(text[i + 1]);
				int lo = transport_hex_value(text[i + 2]);
				if (hi >= 0 && lo >= 0)
				{
					out.push_back((char)((hi << 4) | lo));
					i += 2;
					continue;
				}
			}
			out.push_back(text[i]);
		}
		return out;
	}

	static bool transport_parse_url(const std::string &text, code_vcs_transport_url &url)
	{
		size_t scheme_end = text.find("://");
		std::string rest;
		std::string authority;
		size_t slash;
		size_t at;
		size_t colon;

		url.scheme.clear();
		url.user.clear();
		url.pass.clear();
		url.host.clear();
		url.port.clear();
		url.path.clear();
		if (scheme_end == std::string::npos || scheme_end == 0) return false;
		url.scheme = code_vcs_lower(text.substr(0, scheme_end));
		if (url.scheme != "http" && url.scheme != "https" && url.scheme != "ftp") return false;
		rest = text.substr(scheme_end + 3);
		slash = rest.find('/');
		authority = slash == std::string::npos ? rest : rest.substr(0, slash);
		url.path = slash == std::string::npos ? std::string() : rest.substr(slash);
		while (url.path.size() > 1 && url.path[url.path.size() - 1] == '/') url.path.erase(url.path.size() - 1);
		at = authority.rfind('@');
		if (at != std::string::npos)
		{
			std::string userinfo = authority.substr(0, at);

			authority = authority.substr(at + 1);
			colon = userinfo.find(':');
			if (colon == std::string::npos)
			{
				url.user = transport_percent_decode(userinfo);
			}
			else
			{
				url.user = transport_percent_decode(userinfo.substr(0, colon));
				url.pass = transport_percent_decode(userinfo.substr(colon + 1));
			}
		}
		if (authority.empty()) return false;
		if (authority[0] == '[')
		{
			size_t close = authority.find(']');

			if (close == std::string::npos) return false;
			url.host = authority.substr(1, close - 1);
			if (close + 1 < authority.size() && authority[close + 1] == ':') url.port = authority.substr(close + 2);
		}
		else
		{
			colon = authority.rfind(':');
			if (colon != std::string::npos)
			{
				std::string tail = authority.substr(colon + 1);
				bool digits = !tail.empty();
				size_t i;

				for (i = 0; i < tail.size(); ++i)
				{
					if (!transport_is_digit(tail[i])) { digits = false; break; }
				}
				if (digits)
				{
					url.host = authority.substr(0, colon);
					url.port = tail;
				}
				else
				{
					url.host = authority;
				}
			}
			else
			{
				url.host = authority;
			}
		}
		if (url.host.empty()) return false;
		if (!url.port.empty() && url.port.size() > 5) return false;
		return true;
	}

	static std::string transport_base_url(const code_vcs_transport_url &url)
	{
		std::string host = url.host;
		std::string out;

		if (host.find(':') != std::string::npos) host = "[" + host + "]";
		out = url.scheme + "://" + host;
		if (!url.port.empty()) out += ":" + url.port;
		if (!url.path.empty()) out += (url.path[0] == '/' ? url.path : "/" + url.path);
		return out;
	}

	//ftp paths are relative to the login directory: the url path is a prefix of every RETR arg
	static std::string transport_ftp_path(const code_vcs_transport_url &url, const std::string &rel)
	{
		std::string root = url.path;

		while (!root.empty() && root[0] == '/') root = root.substr(1);
		if (root.empty()) return rel;
		return root + "/" + rel;
	}

	static bool transport_read_file(const std::string &path, std::string &data)
	{
		std::vector<char> buf(4096);
		size_t got;
		FILE *fp;

		data.clear();
		fp = fopen(path.c_str(), "rb");
		if (!fp) return false;
		while ((got = fread(&buf[0], 1, buf.size(), fp)) > 0) data.append(&buf[0], got);
		fclose(fp);
		return true;
	}

	static void transport_remove_tree(const std::string &path)
	{
		std::vector<std::string> names;
		std::vector<int> is_dir;
		size_t i;

		if (!code_vcs_dir_exists(path))
		{
			if (code_vcs_file_exists(path) || code_vcs_link_exists(path)) std::remove(path.c_str());
			return;
		}
		if (code_vcs_list_dir(path, names, is_dir) == 0)
		{
			for (i = 0; i < names.size(); ++i) transport_remove_tree(code_vcs_join(path, names[i]));
		}
		CODE_VCS_TRANSPORT_RMDIR(path.c_str());
	}

	//manifest entries are repository relative paths: no drive letter, no backslash, no "." or
	//".." component and no empty component, so a hostile manifest can not escape the temp dir
	static bool transport_manifest_path_ok(const std::string &rel)
	{
		size_t begin = 0;

		if (rel.empty() || rel.size() > 512) return false;
		if (rel[0] == '/' || rel[0] == '\\') return false;
		if (rel.size() >= 2 && rel[1] == ':') return false;
		if (rel.find('\\') != std::string::npos) return false;
		for (;;)
		{
			size_t end = rel.find('/', begin);
			std::string part = rel.substr(begin, end == std::string::npos ? std::string::npos : end - begin);

			if (part.empty() || part == "." || part == "..") return false;
			if (end == std::string::npos) break;
			begin = end + 1;
		}
		return true;
	}

	//the static bundle holds only what the clone protocol reads: HEAD/config/packed-refs,
	//refs/**, loose objects/** and the pack pair; logs, index, merge/rebase/cherry-pick state
	//and lock files stay out
	static bool transport_export_include(const std::string &rel)
	{
		if (rel == "HEAD" || rel == "config" || rel == "packed-refs") return true;
		if (rel == "objects.pack" || rel == "objects.idx") return true;
		if (rel.compare(0, 5, "refs/") == 0) return true;
		if (rel.compare(0, 8, "objects/") == 0) return true;
		return false;
	}

	static int transport_collect_bundle(const std::string &dir, const std::string &rel, int depth,
		std::vector<std::string> &files)
	{
		std::vector<std::string> names;
		std::vector<int> is_dir;
		size_t i;

		if (depth > CODE_VCS_TRANSPORT_MAX_DEPTH) return 1;
		if (code_vcs_list_dir(dir, names, is_dir) != 0) return 1;
		for (i = 0; i < names.size(); ++i)
		{
			std::string child = rel.empty() ? names[i] : rel + "/" + names[i];
			std::string full = code_vcs_join(dir, names[i]);

			if (is_dir[i])
			{
				if (transport_collect_bundle(full, child, depth + 1, files) != 0) return 1;
			}
			else if (transport_export_include(child))
			{
				files.push_back(child);
			}
		}
		return 0;
	}

	static int transport_http_get(const std::string &url, const code_vcs_transport_options &opt,
		std::string &body, std::string &err)
	{
		ChttpClient client;
		ChttpMessage response;
		std::vector<std::pair<std::string, std::string> > headers;
		std::string why;

		client.timeout_ms = CODE_VCS_TRANSPORT_TIMEOUT_MS;
		client.max_redirects = 5;
		client.insecure = opt.insecure;
		if (!opt.user.empty())
		{
			headers.push_back(std::make_pair("Authorization",
				"Basic " + CnetUtil::base64_encode(opt.user + ":" + opt.pass)));
		}
		if (client.fetch("GET", url, "", headers, response, &why) != 0)
		{
			err = why.empty() ? "request failed" : why;
			return 1;
		}
		if (response.status != 200)
		{
			char code[32];

			snprintf(code, sizeof(code), "%d", response.status);
			err = std::string("http status ") + code;
			return 1;
		}
		body = response.body;
		return 0;
	}

	static int transport_ftp_get(const code_vcs_transport_url &url,
		const code_vcs_transport_options &opt, const std::string &remote_path,
		const std::string &tmp_file, std::string &body, std::string &err)
	{
		CftpClient ftp;
		std::string why;
		std::string user = url.user.empty() ? "anonymous" : url.user;
		std::string pass = url.pass.empty() ? "anonymous@" : url.pass;
		int port = url.port.empty() ? 21 : atoi(url.port.c_str());

		if (!opt.user.empty())
		{
			user = opt.user;
			pass = opt.pass;
		}
		else if (!opt.pass.empty())
		{
			pass = opt.pass;
		}
		if (port <= 0 || port > 65535)
		{
			err = "invalid ftp port";
			return 1;
		}
		if (ftp.connect(url.host, port, CODE_VCS_TRANSPORT_TIMEOUT_MS, false, false, true, &why) != 0)
		{
			err = why.empty() ? "ftp connect failed" : why;
			return 1;
		}
		if (ftp.login(user, pass, &why) != 0)
		{
			ftp.quit(nullptr);
			err = why.empty() ? "ftp login failed" : why;
			return 1;
		}
		if (ftp.retr(remote_path, tmp_file, &why) != 0)
		{
			ftp.quit(nullptr);
			err = why.empty() ? "ftp retr failed: " + remote_path : why;
			return 1;
		}
		ftp.quit(nullptr);
		if (!transport_read_file(tmp_file, body))
		{
			err = "can not read downloaded file: " + remote_path;
			std::remove(tmp_file.c_str());
			return 1;
		}
		std::remove(tmp_file.c_str());
		return 0;
	}

	static void transport_split_manifest(const std::string &text, std::vector<std::string> &lines)
	{
		size_t begin = 0;

		while (begin <= text.size())
		{
			size_t end = text.find('\n', begin);
			std::string line = text.substr(begin, end == std::string::npos ? std::string::npos : end - begin);

			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			if (!line.empty()) lines.push_back(line);
			if (end == std::string::npos) break;
			begin = end + 1;
		}
	}

	Ccode_vcs_transport::Ccode_vcs_transport()
	{
		this->my_init();
	}

	Ccode_vcs_transport::~Ccode_vcs_transport()
	{
	}

	int Ccode_vcs_transport::my_init(void *p)
	{
		(void)p;
		this->name = "Ccode_vcs_transport";
		this->alias = "code_vcs_transport";
		this->cwd.clear();
		this->repo_root.clear();
		this->repo_dir.clear();
		this->odb = nullptr;
		this->refs = nullptr;
		this->tree = nullptr;
		return 0;
	}

	static int transport_http_put(const std::string &url, const code_vcs_transport_options &opt,
	const std::string &data, std::string &err)
{
	ChttpClient client;
	ChttpMessage response;
	std::vector<std::pair<std::string, std::string> > headers;
	std::string why;
	char code[32];

	client.timeout_ms = CODE_VCS_TRANSPORT_TIMEOUT_MS;
	client.max_redirects = 0;
	client.insecure = opt.insecure;
	if (!opt.user.empty())
	{
		headers.push_back(std::make_pair("Authorization",
			"Basic " + CnetUtil::base64_encode(opt.user + ":" + opt.pass)));
	}
	if (client.fetch("PUT", url, data, headers, response, &why) != 0)
	{
		err = why.empty() ? "request failed" : why;
		return 1;
	}
	snprintf(code, sizeof(code), "%d", response.status);
	if (response.status == 401 || response.status == 403)
	{
		err = std::string("unauthorized or forbidden (check --user), http status ") + code;
		return 1;
	}
	if (response.status == 405 || response.status == 501)
	{
		err = std::string("remote is read-only (PUT not allowed), http status ") + code;
		return 1;
	}
	if (response.status != 200 && response.status != 201 && response.status != 204)
	{
		err = std::string("http status ") + code;
		return 1;
	}
	return 0;
}

static int transport_ftp_put(const code_vcs_transport_url &url, const code_vcs_transport_options &opt,
	const std::string &remote_path, const std::string &tmp_file, const std::string &data,
	std::string &err)
{
	CftpClient ftp;
	std::string why;
	std::string user = url.user.empty() ? "anonymous" : url.user;
	std::string pass = url.pass.empty() ? "anonymous@" : url.pass;
	int port = url.port.empty() ? 21 : atoi(url.port.c_str());

	if (!opt.user.empty())
	{
		user = opt.user;
		pass = opt.pass;
	}
	else if (!opt.pass.empty())
	{
		pass = opt.pass;
	}
	if (port <= 0 || port > 65535)
	{
		err = "invalid ftp port";
		return 1;
	}
	if (code_vcs_write_file(tmp_file, data.data(), data.size()) != 0)
	{
		err = "can not create upload temporary file";
		return 1;
	}
	if (ftp.connect(url.host, port, CODE_VCS_TRANSPORT_TIMEOUT_MS, false, false, true, &why) != 0)
	{
		std::remove(tmp_file.c_str());
		err = why.empty() ? "ftp connect failed" : why;
		return 1;
	}
	if (ftp.login(user, pass, &why) != 0)
	{
		ftp.quit(nullptr);
		std::remove(tmp_file.c_str());
		err = why.empty() ? "ftp login failed" : why;
		return 1;
	}
	if (ftp.stor(tmp_file, remote_path, &why) != 0)
	{
		ftp.quit(nullptr);
		std::remove(tmp_file.c_str());
		err = why.empty() ? "ftp stor failed: " + remote_path : why;
		return 1;
	}
	ftp.quit(nullptr);
	std::remove(tmp_file.c_str());
	return 0;
}

static int transport_collect_all(const std::string &dir, const std::string &rel, int depth,
	std::vector<std::string> &files)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_TRANSPORT_MAX_DEPTH) return 1;
	if (code_vcs_list_dir(dir, names, is_dir) != 0) return 1;
	for (i = 0; i < names.size(); ++i)
	{
		std::string child = rel.empty() ? names[i] : rel + "/" + names[i];
		std::string full = code_vcs_join(dir, names[i]);

		if (is_dir[i])
		{
			if (transport_collect_all(full, child, depth + 1, files) != 0) return 1;
		}
		else
		{
			files.push_back(child);
		}
	}
	return 0;
}

int Ccode_vcs_transport::write_bundle(const std::string &repo_code_dir,
	const std::string &out_dir, unsigned long long &files)
{
	std::vector<std::string> bundle_files;
	std::string manifest;
	size_t i;

	files = 0;
	if (transport_collect_bundle(repo_code_dir, "", 0, bundle_files) != 0)
	{
		code_vcs_error("can not walk repository: " + repo_code_dir);
		return 1;
	}
	std::sort(bundle_files.begin(), bundle_files.end());
	for (i = 0; i < bundle_files.size(); ++i)
	{
		std::string source = code_vcs_join(repo_code_dir, bundle_files[i]);
		std::string target = code_vcs_join(out_dir, bundle_files[i]);
		std::string data;

		if (!transport_read_file(source, data))
		{
			code_vcs_error("can not read repository file: " + bundle_files[i]);
			return 1;
		}
		if (code_vcs_make_dirs(code_vcs_parent(target)) != 0 ||
			code_vcs_write_file(target, data.data(), data.size()) != 0)
		{
			code_vcs_error("can not write bundle file: " + bundle_files[i]);
			return 1;
		}
		manifest += bundle_files[i] + "\n";
		++files;
	}
	if (files == 0)
	{
		code_vcs_error("no clone-visible files in repository: " + repo_code_dir);
		return 1;
	}
	{
		std::string manifest_path = code_vcs_join(out_dir, CODE_VCS_TRANSPORT_MANIFEST);

		if (code_vcs_write_file(manifest_path, manifest.data(), manifest.size()) != 0)
		{
			code_vcs_error("can not write bundle manifest: " + manifest_path);
			return 1;
		}
	}
	return 0;
}

int Ccode_vcs_transport::upload_bundle(const std::string &url_text,
	const code_vcs_transport_options &opt, const std::string &bundle_dir,
	const std::string &scheme, unsigned long long &uploaded, std::string &err)
{
	code_vcs_transport_url url;
	std::vector<std::string> files;
	std::string tmp_file;
	size_t i;

	(void)scheme;
	uploaded = 0;
	err.clear();
	if (!transport_parse_url(url_text, url))
	{
		err = "unsupported remote url: " + url_text;
		return 1;
	}
	if (transport_collect_all(bundle_dir, "", 0, files) != 0)
	{
		err = "can not list bundle directory: " + bundle_dir;
		return 1;
	}
	std::sort(files.begin(), files.end());
	tmp_file = bundle_dir + ".upload-tmp";
	for (i = 0; i < files.size() + 1; ++i)
	{
		std::string rel;
		std::string data;
		std::string full;

		if (i < files.size())
		{
			rel = files[i];
			if (rel == CODE_VCS_TRANSPORT_MANIFEST) continue;//the manifest goes last
		}
		else
		{
			rel = CODE_VCS_TRANSPORT_MANIFEST;
		}
		full = code_vcs_join(bundle_dir, rel);
		if (!transport_read_file(full, data))
		{
			err = "can not read bundle file: " + rel;
			return 1;
		}
		if (url.scheme == "ftp")
		{
			if (transport_ftp_put(url, opt, transport_ftp_path(url, rel), tmp_file, data, err) != 0) return 1;
		}
		else
		{
			if (transport_http_put(transport_base_url(url) + "/" + rel, opt, data, err) != 0) return 1;
		}
		++uploaded;
	}
	return 0;
}

int Ccode_vcs_transport::cmd_push_all_url(const std::string &name, bool push_all,
	bool push_tags, const code_vcs_transport_options &opt, const std::string &url, Ccode_vcs &vcs)
{
	std::map<std::string, std::string> refs_map;
	std::map<std::string, std::string>::const_iterator it;
	std::string prefix = push_all ? "refs/heads" : "refs/tags";
	std::string tmp_root;
	std::string bundle_dir;
	std::string remote_code;
	std::string scheme;
	std::string err;
	std::string old_oid;
	std::string new_oid;
	unsigned long long downloaded = 0;
	unsigned long long bundle_files = 0;
	unsigned long long uploaded = 0;
	unsigned int accepted = 0;
	unsigned int failed = 0;
	unsigned int total_objects = 0;
	unsigned int copied = 0;
	int rc;

	tmp_root = code_vcs_join(this->repo_dir, "net-push-tmp");
	bundle_dir = code_vcs_join(this->repo_dir, "net-push-bundle");
	transport_remove_tree(tmp_root);
	transport_remove_tree(bundle_dir);
	if (download_bundle(url, opt, tmp_root, downloaded, scheme) != 0)
	{
		transport_remove_tree(tmp_root);
		return 1;
	}
	remote_code = code_vcs_join(tmp_root, ".code");
	if (this->refs->list_refs(prefix, refs_map) != 0)
	{
		code_vcs_error("can not list local refs: " + prefix);
		transport_remove_tree(tmp_root);
		return 1;
	}
	if (refs_map.empty())
	{
		code_vcs_error("no local refs to push under " + prefix);
		transport_remove_tree(tmp_root);
		return 1;
	}
	for (it = refs_map.begin(); it != refs_map.end(); ++it)
	{
		copied = 0;
		old_oid.clear();
		new_oid.clear();
		if (push_all)
		{
			std::string branch = it->first.substr(strlen("refs/heads/"));

			rc = vcs.remote.push_prepare(name, branch, remote_code, false, copied, old_oid,
				new_oid, err);
			if (rc != 0)
			{
				printf("vcs_push_ref=fail branch=%s reason=%s\n", branch.c_str(), err.c_str());
				++failed;
				continue;
			}
			printf("vcs_push_ref=ok branch=%s from=%s to=%s objects=%u\n", branch.c_str(),
				old_oid.empty() ? "none" : old_oid.c_str(), new_oid.c_str(), copied);
		}
		else
		{
			rc = vcs.remote.push_tag_prepare(remote_code, it->first, copied, old_oid, new_oid, err);
			if (rc != 0)
			{
				printf("vcs_push_ref=fail tag=%s reason=%s\n", it->first.c_str(), err.c_str());
				++failed;
				continue;
			}
			printf("vcs_push_ref=ok tag=%s from=%s to=%s objects=%u\n", it->first.c_str(),
				old_oid.empty() ? "none" : old_oid.c_str(), new_oid.c_str(), copied);
		}
		total_objects += copied;
		++accepted;
	}
	if (accepted > 0)
	{
		if (write_bundle(remote_code, bundle_dir, bundle_files) != 0)
		{
			transport_remove_tree(tmp_root);
			transport_remove_tree(bundle_dir);
			return 1;
		}
		if (upload_bundle(url, opt, bundle_dir, scheme, uploaded, err) != 0)
		{
			code_vcs_error("network push upload failed: " + err);
			transport_remove_tree(tmp_root);
			transport_remove_tree(bundle_dir);
			return 1;
		}
	}
	if (failed > 0)
	{
		printf("vcs_push=fail remote=%s refs=%u failed=%u\n", name.c_str(), accepted, failed);
		transport_remove_tree(tmp_root);
		transport_remove_tree(bundle_dir);
		return 1;
	}
	printf("vcs_push=ok remote=%s refs=%u objects=%u packed=0\n", name.c_str(), accepted,
		total_objects);
	printf("vcs_push_transport=ok remote=%s url=%s scheme=%s refs=%u files=%llu uploaded=%llu\n",
		name.c_str(), url.c_str(), scheme.c_str(), accepted, downloaded, uploaded);
	transport_remove_tree(tmp_root);
	transport_remove_tree(bundle_dir);
	return 0;
}

int Ccode_vcs_transport::cmd_push_url(const std::string &name, const std::string &branch,
	bool force_with_lease, const code_vcs_transport_options &opt, const std::string &url,
	Ccode_vcs &vcs)
{
	std::string tmp_root;
	std::string bundle_dir;
	std::string scheme;
	std::string err;
	std::string old_oid;
	std::string new_oid;
	unsigned int copied = 0;
	unsigned long long files = 0;
	unsigned long long bundle_files = 0;
	unsigned long long uploaded = 0;
	int rc;

	tmp_root = code_vcs_join(this->repo_dir, "net-push-tmp");
	bundle_dir = code_vcs_join(this->repo_dir, "net-push-bundle");
	transport_remove_tree(tmp_root);
	transport_remove_tree(bundle_dir);
	if (download_bundle(url, opt, tmp_root, files, scheme) != 0)
	{
		transport_remove_tree(tmp_root);
		return 1;
	}
	rc = vcs.remote.push_prepare(name, branch, code_vcs_join(tmp_root, ".code"), force_with_lease,
		copied, old_oid, new_oid, err);
	if (rc != 0)
	{
		code_vcs_error(err);
		transport_remove_tree(tmp_root);
		transport_remove_tree(bundle_dir);
		return 1;
	}
	if (write_bundle(code_vcs_join(tmp_root, ".code"), bundle_dir, bundle_files) != 0)
	{
		transport_remove_tree(tmp_root);
		transport_remove_tree(bundle_dir);
		return 1;
	}
	if (upload_bundle(url, opt, bundle_dir, scheme, uploaded, err) != 0)
	{
		code_vcs_error("network push upload failed: " + err);
		transport_remove_tree(tmp_root);
		transport_remove_tree(bundle_dir);
		return 1;
	}
	printf("vcs_push_transport=ok remote=%s url=%s scheme=%s branch=%s from=%s to=%s objects=%u files=%llu uploaded=%llu\n",
		name.c_str(), url.c_str(), scheme.c_str(), branch.c_str(),
		old_oid.empty() ? "none" : old_oid.c_str(), new_oid.c_str(), copied, files, uploaded);
	transport_remove_tree(tmp_root);
	transport_remove_tree(bundle_dir);
	return 0;
}

int Ccode_vcs_transport::cmd_export_bundle(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> files;
		std::string out_dir;
		std::string manifest;
		unsigned long long written = 0;
		size_t i;

		if (args.size() != 2 || args[1].empty())
		{
			code_vcs_error("usage: export-bundle <dir>");
			return 1;
		}
		if (args[1][0] == '-')
		{
			code_vcs_error("unknown option: " + args[1]);
			return 1;
		}
		if (!vcs.find_repo())
		{
			code_vcs_error("not a code repository (no .code directory from " + this->cwd + ")");
			return 1;
		}
		out_dir = args[1];
		if (!code_vcs_is_abs(out_dir)) out_dir = code_vcs_join(this->cwd, out_dir);
		out_dir = code_vcs_normalize(out_dir);
		if (code_vcs_file_exists(out_dir))
		{
			code_vcs_error("destination is a file: " + out_dir);
			return 1;
		}
		if (code_vcs_dir_exists(out_dir))
		{
			std::vector<std::string> names;
			std::vector<int> is_dir;

			if (code_vcs_list_dir(out_dir, names, is_dir) != 0)
			{
				code_vcs_error("can not open destination: " + out_dir);
				return 1;
			}
			if (!names.empty())
			{
				code_vcs_error("destination directory not empty: " + out_dir);
				return 1;
			}
		}
		if (transport_collect_bundle(vcs.repo_dir, "", 0, files) != 0)
		{
			code_vcs_error("can not walk repository: " + vcs.repo_dir);
			return 1;
		}
		std::sort(files.begin(), files.end());
		for (i = 0; i < files.size(); ++i)
		{
			std::string source = code_vcs_join(vcs.repo_dir, files[i]);
			std::string target = code_vcs_join(out_dir, files[i]);
			std::string data;

			if (!transport_read_file(source, data))
			{
				code_vcs_error("can not read repository file: " + files[i]);
				return 1;
			}
			if (code_vcs_make_dirs(code_vcs_parent(target)) != 0)
			{
				code_vcs_error("can not create bundle directory: " + files[i]);
				return 1;
			}
			if (code_vcs_write_file(target, data.data(), data.size()) != 0)
			{
				code_vcs_error("can not write bundle file: " + files[i]);
				return 1;
			}
			manifest += files[i] + "\n";
			++written;
		}
		if (written == 0)
		{
			code_vcs_error("no clone-visible files in repository: " + vcs.repo_dir);
			return 1;
		}
		{
			std::string manifest_path = code_vcs_join(out_dir, CODE_VCS_TRANSPORT_MANIFEST);

			if (code_vcs_write_file(manifest_path, manifest.data(), manifest.size()) != 0)
			{
				code_vcs_error("can not write bundle manifest: " + manifest_path);
				return 1;
			}
		}
		printf("vcs_export_bundle=ok dir=%s files=%llu\n", out_dir.c_str(), written);
		return 0;
	}

	int Ccode_vcs_transport::download_bundle(const std::string &source_url,
	const code_vcs_transport_options &opt, const std::string &tmp_root,
	unsigned long long &files, std::string &scheme)
{
	code_vcs_transport_url url;
	std::vector<std::string> manifest_lines;
	std::string tmp_code;
	std::string tmp_file;
	std::string manifest_url;
	std::string body;
	std::string err;
	size_t i;
	int rc;

	files = 0;
	scheme.clear();
	if (!transport_parse_url(source_url, url))
	{
		code_vcs_error("unsupported remote url: " + source_url);
		return 1;
	}
	scheme = url.scheme;
	transport_remove_tree(tmp_root);
	tmp_code = code_vcs_join(tmp_root, ".code");
	if (code_vcs_make_dirs(tmp_code) != 0)
	{
		code_vcs_error("can not create temporary directory: " + tmp_root);
		return 1;
	}
	tmp_file = code_vcs_join(tmp_root, ".transport-fetch");
	if (url.scheme == "ftp")
	{
		std::string remote_manifest = transport_ftp_path(url, CODE_VCS_TRANSPORT_MANIFEST);

		manifest_url = "ftp://" + url.host + "/" + remote_manifest;
		rc = transport_ftp_get(url, opt, remote_manifest, tmp_file, body, err);
	}
	else
	{
		manifest_url = transport_base_url(url) + "/" + CODE_VCS_TRANSPORT_MANIFEST;
		rc = transport_http_get(manifest_url, opt, body, err);
	}
	if (rc != 0)
	{
		if (err.find("cert") != std::string::npos || err.find("tls") != std::string::npos ||
			err.find("TLS") != std::string::npos || err.find("verify") != std::string::npos)
		{
			code_vcs_error("tls error: " + err + " (use --insecure for a self-signed server)");
		}
		else
		{
			code_vcs_error("remote bundle manifest not found: " + manifest_url + " (" + err + ")");
			code_vcs_error("run vcs export-bundle <dir> on the served repository");
		}
		return 1;
	}
	transport_split_manifest(body, manifest_lines);
	if (manifest_lines.empty() || manifest_lines.size() > CODE_VCS_TRANSPORT_MAX_FILES)
	{
		code_vcs_error("empty or oversized remote bundle manifest: " + manifest_url);
		return 1;
	}
	for (i = 0; i < manifest_lines.size(); ++i)
	{
		std::string rel = manifest_lines[i];
		std::string full;

		if (!transport_manifest_path_ok(rel))
		{
			code_vcs_error("invalid manifest entry: " + rel);
			return 1;
		}
		if (url.scheme == "ftp") rc = transport_ftp_get(url, opt, transport_ftp_path(url, rel), tmp_file, body, err);
		else rc = transport_http_get(transport_base_url(url) + "/" + rel, opt, body, err);
		if (rc != 0)
		{
			code_vcs_error("can not fetch bundle file " + rel + ": " + err);
			return 1;
		}
		full = code_vcs_join(tmp_code, rel);
		if (code_vcs_make_dirs(code_vcs_parent(full)) != 0 || code_vcs_write_file(full, body.data(), body.size()) != 0)
		{
			code_vcs_error("can not write downloaded file: " + rel);
			return 1;
		}
		++files;
	}
	if (files == 0)
	{
		code_vcs_error("remote bundle is empty: " + source_url);
		return 1;
	}
	return 0;
}

int Ccode_vcs_transport::cmd_clone_url(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::vector<std::string> clone_args;
	std::vector<std::string> positional;
	code_vcs_transport_options opt;
	std::string target;
	std::string tmp_root;
	std::string source_url;
	std::string scheme;
	unsigned long long files = 0;
	size_t k;
	int rc;

	for (k = 1; k < args.size(); ++k)
	{
		const std::string &item = args[k];

		if (item == "--insecure")
		{
			opt.insecure = true;
			continue;
		}
		if (item == "--user" || item == "--password")
		{
			if (k + 1 >= args.size() || args[k + 1].empty())
			{
				code_vcs_error("missing value for option: " + item);
				return 1;
			}
			if (item == "--user") opt.user = args[++k];
			else opt.pass = args[++k];
			continue;
		}
		if (!item.empty() && item[0] == '-')
		{
			code_vcs_error("unknown option: " + item);
			return 1;
		}
		positional.push_back(item);
	}
	if (positional.size() != 2 || positional[0].empty() || positional[1].empty())
	{
		code_vcs_error("usage: clone [--insecure] [--user <u[:p]>] <url> <dir>");
		return 1;
	}
	if (!opt.user.empty() && opt.pass.empty())
	{
		size_t colon = opt.user.find(':');

		if (colon != std::string::npos)
		{
			opt.pass = opt.user.substr(colon + 1);
			opt.user = opt.user.substr(0, colon);
		}
	}
	source_url = positional[0];
	target = positional[1];
	if (!code_vcs_is_abs(target)) target = code_vcs_join(this->cwd, target);
	target = code_vcs_normalize(target);
	if (code_vcs_file_exists(target))
	{
		code_vcs_error("destination exists: " + target);
		return 1;
	}
	if (code_vcs_dir_exists(target))
	{
		std::vector<std::string> names;
		std::vector<int> is_dir;

		if (code_vcs_list_dir(target, names, is_dir) != 0)
		{
			code_vcs_error("can not open destination: " + target);
			return 1;
		}
		if (!names.empty())
		{
			code_vcs_error("destination directory not empty: " + target);
			return 1;
		}
	}
	tmp_root = target + ".vcsclone-tmp";
	if (download_bundle(source_url, opt, tmp_root, files, scheme) != 0)
	{
		transport_remove_tree(tmp_root);
		return 1;
	}
	clone_args.push_back("clone");
	clone_args.push_back(tmp_root);
	clone_args.push_back(target);
	rc = vcs.remote.cmd_clone(clone_args, vcs);
	if (rc != 0)
	{
		transport_remove_tree(tmp_root);
		transport_remove_tree(target);
		return 1;
	}
	{
		std::string config = code_vcs_join(vcs.repo_dir, "config");

		if (code_vcs_config_set(config, "remote.origin.url", source_url) != 0)
		{
			code_vcs_warn("can not record remote.origin.url in " + config);
		}
	}
	printf("vcs_clone_transport=ok url=%s files=%llu scheme=%s\n", source_url.c_str(),
		files, scheme.c_str());
	transport_remove_tree(tmp_root);
	return 0;
}

int Ccode_vcs_transport::cmd_fetch_url(const std::string &name, const std::string &url,
	const code_vcs_transport_options &opt, bool sync_tags, bool prune, Ccode_vcs &vcs)
{
	std::string tmp_root;
	std::string scheme;
	unsigned long long files = 0;
	unsigned int heads = 0;
	unsigned int objects = 0;
	unsigned int tags = 0;
	unsigned int pruned = 0;
	int rc;

	tmp_root = code_vcs_join(this->repo_dir, "net-fetch-tmp");
	if (download_bundle(url, opt, tmp_root, files, scheme) != 0)
	{
		transport_remove_tree(tmp_root);
		return 1;
	}
	rc = vcs.remote.fetch_import(name, code_vcs_join(tmp_root, ".code"), sync_tags, prune,
		heads, objects, tags, pruned);
	transport_remove_tree(tmp_root);
	if (rc != 0) return 1;
	printf("vcs_fetch_transport=ok remote=%s url=%s files=%llu scheme=%s heads=%u objects=%u tags=%u pruned=%u\n",
		name.c_str(), url.c_str(), files, scheme.c_str(), heads, objects, tags, pruned);
	return 0;
}

}

#ifndef CODE_VCS_TRANSPORT_TEST
#define CODE_VCS_TRANSPORT_TEST 0//1
#endif

#if CODE_VCS_TRANSPORT_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
