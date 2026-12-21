#include "tree_file.h"

#include "tree_code_profile.h"

#include <algorithm>
#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if WINDOWS_OS
#include <windows.h>
#include <io.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif

namespace n_tree {

	namespace {

		struct FileEntry
		{
			std::string name;
			std::string path;
			bool is_dir;
			bool is_symlink;
			bool is_file;
			unsigned long long size;
			long long mtime;
			unsigned int mode;
			bool stat_ok;
		};

		static std::string tf_lower(const std::string &s)
		{
			std::string out = s;
			for (size_t i = 0; i < out.size(); ++i) out[i] = (char)tolower((unsigned char)out[i]);
			return out;
		}

		static std::string tf_basename(const std::string &path)
		{
			size_t p = path.find_last_of("/\\");
			if (p == std::string::npos) return path;
			if (p + 1 >= path.size()) return path;
			return path.substr(p + 1);
		}

		static std::string tf_extension(const std::string &path)
		{
			std::string base = tf_basename(path);
			size_t dot = base.find_last_of('.');
			if (dot == std::string::npos || dot == 0 || dot + 1 >= base.size()) return std::string();
			return tf_lower(base.substr(dot + 1));
		}

		static std::string tf_join(const std::string &dir, const std::string &name)
		{
			if (dir.empty()) return name;
			char last = dir[dir.size() - 1];
			if (last == '/' || last == '\\') return dir + name;
#if WINDOWS_OS
			return dir + "\\" + name;
#else
			return dir + "/" + name;
#endif
		}

		static std::string tf_rel(const std::string &root, const std::string &path)
		{
			if (path.size() > root.size() && path.compare(0, root.size(), root) == 0)
			{
				size_t p = root.size();
				while (p < path.size() && (path[p] == '/' || path[p] == '\\')) ++p;
				return path.substr(p);
			}
			return tf_basename(path);
		}

		static std::string tf_octal(unsigned int mode)
		{
			char buf[32];
			snprintf(buf, sizeof(buf), "%04o", mode & 07777u);
			return buf;
		}

		static bool tf_ignored_source_dir(const std::string &name)
		{
			return name == ".git" || name == ".svn" || name == ".hg" || name == ".vs" || name == ".idea" ||
				name == ".vscode" || name == "node_modules" || name == "__pycache__" || name == "build" ||
				name == "dist" || name == "target" || name == "x64" || name == "Win32" || name == "Debug" ||
				name == "Release" || name == "obj" || name == ".cache" || name == "mysql_connect";
		}

#if WINDOWS_OS
		static bool tf_stat_entry(const std::string &path, FileEntry &e)
		{
			WIN32_FILE_ATTRIBUTE_DATA fad;
			if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &fad))
			{
				e.stat_ok = false;
				e.is_dir = false;
				e.is_symlink = false;
				e.is_file = false;
				return false;
			}
			e.is_dir = (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
			e.is_symlink = (fad.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
			e.is_file = !e.is_dir && !e.is_symlink;
			e.size = ((unsigned long long)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
			{
				ULARGE_INTEGER t;
				t.LowPart = fad.ftLastWriteTime.dwLowDateTime;
				t.HighPart = fad.ftLastWriteTime.dwHighDateTime;
				e.mtime = (long long)((t.QuadPart - 116444736000000000ULL) / 10000000ULL);
			}
			e.mode = e.is_dir ? 0755 : 0644;
			e.stat_ok = true;
			return true;
		}

		static bool tf_list_dir(const std::string &path, std::vector<FileEntry> &out)
		{
			std::string pattern = tf_join(path, "*");
			WIN32_FIND_DATAA fd;
			HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
			if (h == INVALID_HANDLE_VALUE) return false;
			do
			{
				if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0) continue;
				FileEntry e;
				e.name = fd.cFileName;
				e.path = tf_join(path, e.name);
				e.size = 0;
				e.mtime = 0;
				e.mode = 0;
				e.stat_ok = false;
				tf_stat_entry(e.path, e);
				e.name = fd.cFileName;
				out.push_back(e);
			} while (FindNextFileA(h, &fd));
			FindClose(h);
			return true;
		}
#else
		static bool tf_stat_entry(const std::string &path, FileEntry &e)
		{
			struct stat st;
			if (lstat(path.c_str(), &st) != 0)
			{
				e.stat_ok = false;
				e.is_dir = false;
				e.is_symlink = false;
				e.is_file = false;
				return false;
			}
			e.is_symlink = S_ISLNK(st.st_mode);
			if (e.is_symlink)
			{
				struct stat st2;
				if (stat(path.c_str(), &st2) == 0)
				{
					e.is_dir = S_ISDIR(st2.st_mode);
					e.is_file = S_ISREG(st2.st_mode);
					e.size = (unsigned long long)st2.st_size;
					e.mtime = (long long)st2.st_mtime;
					e.mode = (unsigned int)st2.st_mode;
				}
				else
				{
					e.is_dir = false;
					e.is_file = false;
					e.size = 0;
					e.mtime = (long long)st.st_mtime;
					e.mode = (unsigned int)st.st_mode;
				}
			}
			else
			{
				e.is_dir = S_ISDIR(st.st_mode);
				e.is_file = S_ISREG(st.st_mode);
				e.size = (unsigned long long)st.st_size;
				e.mtime = (long long)st.st_mtime;
				e.mode = (unsigned int)st.st_mode;
			}
			e.stat_ok = true;
			return true;
		}

		static bool tf_list_dir(const std::string &path, std::vector<FileEntry> &out)
		{
			DIR *dir = opendir(path.c_str());
			struct dirent *ent;
			if (dir == nullptr) return false;
			while ((ent = readdir(dir)) != nullptr)
			{
				FileEntry e;
				if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
				e.name = ent->d_name;
				e.path = tf_join(path, e.name);
				e.size = 0;
				e.mtime = 0;
				e.mode = 0;
				e.stat_ok = false;
				tf_stat_entry(e.path, e);
				e.name = ent->d_name;
				out.push_back(e);
			}
			closedir(dir);
			return true;
		}
#endif

		static bool tf_entry_less(const FileEntry &a, const FileEntry &b)
		{
			bool ad = a.is_dir && !a.is_symlink;
			bool bd = b.is_dir && !b.is_symlink;
			if (ad != bd) return ad;
			return a.name < b.name;
		}

		struct TreeFileBuilderState
		{
			Ctree &out;
			const CtreeBuildOptions &opt;
			const CtreeCodeProfiles &profiles;
			bool source_only;
			size_t node_count;
			size_t file_count;
			size_t dir_count;
			size_t source_files;
			unsigned long long total_bytes;
			bool limit_hit;
			std::set<std::string> visiting;//dev:ino keys to stop symlink cycles
		};

		static bool tf_is_source(const TreeFileBuilderState &st, const std::string &path, std::string &lang)
		{
			std::string ext = tf_extension(path);
			CtreeCodeProfile p;
			if (!ext.empty() && st.profiles.find_by_extension(ext, p) == 0)
			{
				lang = p.code;
				return true;
			}
			//markup/data/config files are considered source material for a source tree
			static const char *extra[] = { "md", "rst", "txt", "json", "yaml", "yml", "toml", "xml", "html",
				"htm", "css", "scss", "less", "vue", "svelte", "proto", "cmake", "mk", "makefile", "in", nullptr };
			for (int i = 0; extra[i]; ++i)
			{
				if (ext == extra[i]) { lang = "data"; return true; }
			}
			return false;
		}

		static bool tf_at_limit(TreeFileBuilderState &st)
		{
			if (st.opt.max_nodes > 0 && st.node_count >= st.opt.max_nodes)
			{
				st.limit_hit = true;
				return true;
			}
			return false;
		}

		static void tf_add_error_attr(tree_node *n, const std::string &msg)
		{
			if (n != nullptr) n->set_attr("error", msg);
		}

		//Returns the directory node, or nullptr when a source tree has no source below it.
		static tree_node *tf_walk(TreeFileBuilderState &st, tree_node *parent, const std::string &path,
			const std::string &root_path, int depth, const std::string &name, bool is_root)
		{
			FileEntry self;
			self.name = name;
			self.path = path;
			self.is_dir = false;
			self.is_symlink = false;
			self.is_file = false;
			self.size = 0;
			self.mtime = 0;
			self.mode = 0;
			self.stat_ok = false;
			tf_stat_entry(path, self);
			if (!self.stat_ok)
			{
				if (is_root)
				{
					st.limit_hit = false;
					return nullptr;
				}
			}
			if (self.is_symlink && !st.opt.follow_symlinks)
			{
				if (tf_at_limit(st)) return nullptr;
				bool src = false;
				tree_node *n = st.out.create_node(parent, "Symlink", name, path);
				if (n == nullptr) return nullptr;
				st.node_count++;
				n->set_attr("rel_path", tf_rel(root_path, path));
				n->set_attr("path", path);
				n->set_attr("is_symlink", "1");
				n->set_attr("depth", std::to_string((long long)depth));
				if (self.stat_ok) n->set_attr("mtime", std::to_string(self.mtime));
				if (self.stat_ok) n->set_attr("mode", tf_octal(self.mode));
				(void)src;
				return st.source_only ? nullptr : n;
			}
			if (!self.is_dir)
			{
				if (self.is_symlink && st.opt.follow_symlinks)
				{
					//Followed symlink to a file: treat as a normal file leaf.
				}
				if (!self.stat_ok && !is_root && st.source_only) return nullptr;
				if (st.source_only)
				{
					std::string lang;
					if (!tf_is_source(st, path, lang)) return nullptr;
					if (tf_at_limit(st)) return nullptr;
					tree_node *n = st.out.create_node(parent, "File", name, path);
					if (n == nullptr) return nullptr;
					st.node_count++;
					st.file_count++;
					st.source_files++;
					st.total_bytes += self.size;
					n->type_name = lang;
					n->set_attr("rel_path", tf_rel(root_path, path));
					n->set_attr("path", path);
					n->set_attr("ext", tf_extension(path));
					n->set_attr("language", lang);
					n->set_attr("is_source", "1");
					n->set_attr("size", std::to_string(self.size));
					n->set_attr("mtime", std::to_string(self.mtime));
					n->set_attr("mode", tf_octal(self.mode));
					n->set_attr("depth", std::to_string((long long)depth));
					n->set_attr("is_symlink", self.is_symlink ? "1" : "0");
					return n;
				}
				if (tf_at_limit(st)) return nullptr;
				tree_node *n = st.out.create_node(parent, self.stat_ok ? "File" : "Unknown", name, path);
				if (n == nullptr) return nullptr;
				st.node_count++;
				st.file_count++;
				st.total_bytes += self.size;
				n->set_attr("rel_path", tf_rel(root_path, path));
				n->set_attr("path", path);
				n->set_attr("ext", tf_extension(path));
				n->set_attr("size", std::to_string(self.size));
				if (self.stat_ok) n->set_attr("mtime", std::to_string(self.mtime));
				if (self.stat_ok) n->set_attr("mode", tf_octal(self.mode));
				n->set_attr("depth", std::to_string((long long)depth));
				n->set_attr("is_symlink", self.is_symlink ? "1" : "0");
				if (!self.stat_ok) tf_add_error_attr(n, "stat failed");
				return n;
			}

			//directory
			if (depth >= st.opt.max_depth)
			{
				if (is_root && !st.source_only)
				{
					tree_node *n = st.out.create_node(parent, "Directory", name, path);
					if (n == nullptr) return nullptr;
					st.node_count++;
					st.dir_count++;
					n->set_attr("rel_path", tf_rel(root_path, path));
					n->set_attr("path", path);
					n->set_attr("depth", std::to_string((long long)depth));
					n->set_attr("truncated", "max_depth");
					return n;
				}
				return nullptr;
			}
			{
				std::string key;
#if WINDOWS_OS
				key = path;
#else
				{
					struct stat stt;
					if (stat(path.c_str(), &stt) == 0) key = std::to_string((long long)stt.st_dev) + ":" + std::to_string((long long)stt.st_ino);
					else key = path;
				}
#endif
				if (st.visiting.count(key) != 0)
				{
					if (st.source_only || tf_at_limit(st)) return nullptr;
					tree_node *n = st.out.create_node(parent, "Symlink", name, path);
					if (n == nullptr) return nullptr;
					st.node_count++;
					n->set_attr("cycle", "1");
					n->set_attr("rel_path", tf_rel(root_path, path));
					n->set_attr("path", path);
					return n;
				}
				st.visiting.insert(key);
			}
			if (st.source_only)
			{
				std::vector<FileEntry> entries;
				if (!tf_list_dir(path, entries))
				{
					return nullptr;
				}
				std::sort(entries.begin(), entries.end(), tf_entry_less);
				//Collect children first; only create the directory node when it has source descendants.
				std::vector<tree_node *> kids;
				for (size_t i = 0; i < entries.size(); ++i)
				{
					FileEntry &e = entries[i];
					if (e.is_dir && !e.is_symlink && tf_ignored_source_dir(e.name)) continue;
					tree_node *child = tf_walk(st, nullptr, e.path, root_path, depth + 1, e.name, false);
					if (child != nullptr) kids.push_back(child);
					if (st.limit_hit) break;
				}
				{
					std::string key;
#if WINDOWS_OS
					key = path;
#else
					struct stat stt;
					if (stat(path.c_str(), &stt) == 0) key = std::to_string((long long)stt.st_dev) + ":" + std::to_string((long long)stt.st_ino);
					else key = path;
#endif
					st.visiting.erase(key);
				}
				if (kids.empty() && !is_root) return nullptr;
				if (tf_at_limit(st)) return nullptr;
				tree_node *dir = st.out.create_node(parent, "Directory", name, path);
				if (dir == nullptr) return nullptr;
				st.node_count++;
				st.dir_count++;
				dir->set_attr("rel_path", tf_rel(root_path, path));
				dir->set_attr("path", path);
				dir->set_attr("depth", std::to_string((long long)depth));
				for (size_t i = 0; i < kids.size(); ++i)
				{
					st.out.unlink_root(kids[i]);
					kids[i]->detach();
					dir->add_sub_node(kids[i]);
				}
				return dir;
			}
			//normal file tree
			if (tf_at_limit(st)) return nullptr;
			{
				tree_node *dir = st.out.create_node(parent, "Directory", name, path);
				if (dir == nullptr) return nullptr;
				st.node_count++;
				st.dir_count++;
				dir->set_attr("rel_path", tf_rel(root_path, path));
				dir->set_attr("path", path);
				dir->set_attr("depth", std::to_string((long long)depth));
				dir->set_attr("mode", tf_octal(self.mode));
				dir->set_attr("mtime", std::to_string(self.mtime));
				{
					std::vector<FileEntry> entries;
					if (!tf_list_dir(path, entries))
					{
						dir->set_attr("error", "cannot read directory");
					}
					else
					{
						std::sort(entries.begin(), entries.end(), tf_entry_less);
						for (size_t i = 0; i < entries.size(); ++i)
						{
							FileEntry &e = entries[i];
							if (st.limit_hit) break;
							if (e.is_dir && !e.is_symlink && depth + 1 >= st.opt.max_depth) continue;
							tf_walk(st, dir, e.path, root_path, depth + 1, e.name, false);
						}
					}
				}
				{
					std::string key;
#if WINDOWS_OS
					key = path;
#else
					struct stat stt;
					if (stat(path.c_str(), &stt) == 0) key = std::to_string((long long)stt.st_dev) + ":" + std::to_string((long long)stt.st_ino);
					else key = path;
#endif
					st.visiting.erase(key);
				}
				return dir;
			}
		}

	}

	Ctree_file_builder::Ctree_file_builder()
	{
		this->my_init();
		this->profiles.load_default();
	}

	Ctree_file_builder::~Ctree_file_builder()
	{
	}

	int Ctree_file_builder::my_init(void *p)
	{
		(void)p;
		this->name = "Ctree_file_builder";
		this->alias = "tree_file";
		return 0;
	}

	bool Ctree_file_builder::is_source_extension(const std::string &extension) const
	{
		CtreeCodeProfile p;
		return this->profiles.find_by_extension(tf_lower(extension), p) == 0;
	}

	std::string Ctree_file_builder::language_for_extension(const std::string &extension) const
	{
		CtreeCodeProfile p;
		if (this->profiles.find_by_extension(tf_lower(extension), p) == 0) return p.code;
		return std::string();
	}

	std::vector<std::string> Ctree_file_builder::source_extensions() const
	{
		std::vector<std::string> out;
		for (size_t i = 0; i < this->profiles.list.size(); ++i)
		{
			for (size_t j = 0; j < this->profiles.list[i].extensions.size(); ++j)
				out.push_back(this->profiles.list[i].extensions[j]);
		}
		return out;
	}

	int Ctree_file_builder::build(Ctree &out, const std::string &root_path, bool source_only,
		const CtreeBuildOptions &opt)
	{
		FileEntry root_entry;
		TreeFileBuilderState st = { out, opt, this->profiles, source_only, 0, 0, 0, 0, 0, false, std::set<std::string>() };
		std::string root_name;
		std::string root_path_norm = root_path;
		tree_node *root;

		this->last_error.clear();
		if (root_path.empty())
		{
			this->last_error = "empty root path";
			return -1;
		}
		while (root_path_norm.size() > 1 && (root_path_norm[root_path_norm.size() - 1] == '/' ||
			root_path_norm[root_path_norm.size() - 1] == '\\'))
		{
			root_path_norm.erase(root_path_norm.size() - 1);
		}
		root_entry.name = tf_basename(root_path_norm);
		root_entry.path = root_path_norm;
		root_entry.is_dir = false;
		root_entry.is_symlink = false;
		root_entry.is_file = false;
		root_entry.size = 0;
		root_entry.mtime = 0;
		root_entry.mode = 0;
		root_entry.stat_ok = false;
		if (!tf_stat_entry(root_path_norm, root_entry))
		{
			this->last_error = "cannot stat path: " + root_path_norm;
			return -1;
		}
		if (!this->profiles.loaded && opt.knowledge_dir.empty()) this->profiles.load_default();

		out.clear();
		out.kind = source_only ? "SourceTree" : "FileTree";
		out.name = opt.root_name.empty() ? tf_basename(root_path_norm) : opt.root_name;
		out.alias = source_only ? "source_tree" : "file_tree";
		out.source_path = root_path_norm;
		out.attrs["root_path"] = root_path_norm;

		if (!root_entry.is_dir)
		{
			//A single file root: tree root with one File/Symlink child.
			root = out.create_root(out.kind, out.name, root_path_norm);
			if (root == nullptr) return -1;
			st.node_count = 1;
			root->set_attr("root_path", root_path_norm);
			root->set_attr("single_file", "1");
			{
				std::string lang;
				bool src = tf_is_source(st, root_path_norm, lang);
				if (source_only && !src)
				{
					root->set_attr("source_files", "0");
					this->last_error = "not a recognized source file";
					return 0;
				}
				tree_node *f = out.create_node(root, source_only ? "File" : (root_entry.is_symlink ? "Symlink" : "File"),
					root_entry.name, root_path_norm);
				if (f == nullptr) return -1;
				st.node_count++;
				st.file_count++;
				if (src) st.source_files++;
				f->type_name = lang;
				f->set_attr("path", root_path_norm);
				f->set_attr("ext", tf_extension(root_path_norm));
				if (!lang.empty()) f->set_attr("language", lang);
				f->set_attr("size", std::to_string(root_entry.size));
				f->set_attr("mtime", std::to_string(root_entry.mtime));
				f->set_attr("mode", tf_octal(root_entry.mode));
				f->set_attr("depth", "0");
				if (root_entry.is_symlink) f->set_attr("is_symlink", "1");
			}
		}
		else
		{
			root = tf_walk(st, nullptr, root_path_norm, root_path_norm, 0, out.name, true);
			if (root == nullptr)
			{
				this->last_error = "cannot read root directory: " + root_path_norm;
				return -1;
			}
			//tf_walk built root as a childless temporary node when parent==nullptr via create_node;
			//it already added it to out.list as a root.
		}

		root->set_attr("root_path", root_path_norm);
		out.attrs["file_count"] = std::to_string((unsigned long long)st.file_count);
		out.attrs["dir_count"] = std::to_string((unsigned long long)st.dir_count);
		out.attrs["source_files"] = std::to_string((unsigned long long)st.source_files);
		out.attrs["bytes"] = std::to_string(st.total_bytes);
		if (st.limit_hit) out.attrs["truncated"] = "max_nodes";
		root->set_attr("file_count", out.attrs["file_count"]);
		root->set_attr("dir_count", out.attrs["dir_count"]);
		if (source_only) root->set_attr("source_files", out.attrs["source_files"]);
		return 0;
	}

	int Ctree_file_builder::build_file_tree(Ctree &out, const std::string &root_path,
		const CtreeBuildOptions &opt)
	{
		return this->build(out, root_path, false, opt);
	}

	int Ctree_file_builder::build_source_tree(Ctree &out, const std::string &root_path,
		const CtreeBuildOptions &opt)
	{
		return this->build(out, root_path, true, opt);
	}

}

using namespace n_tree;

#ifndef TREE_FILE_TEST
#define TREE_FILE_TEST 0//1
#endif

#if TREE_FILE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	Ctree_file_builder builder;
	Ctree tree;
	if (argc > 1 && builder.build_file_tree(tree, argv[1], CtreeBuildOptions()) == 0)
		std::cout << tree.to_text();
	return 0;
}
#endif
