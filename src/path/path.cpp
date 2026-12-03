#include "path.h"

#include <string>

#ifndef PATH_TEST
#define PATH_TEST 0//1
#endif

Cpath::Cpath()
{
	this->name = "Cpath";
	this->alias = "path";
}

Cpath::~Cpath()
{
#if PATH_TEST
	std::cout << "Cpath::~Cpath()\n";
#endif
	this->my_clear();
}

// ---------------------------------------------------------------------------
// POSIX branch
// ---------------------------------------------------------------------------
#if LINUX_OS

int Cpath::push_back(dir_t *dir_name, file_t *file_name, int display)
{
	DIR_T *p_name;
	size_t size;

	if (dir_name == nullptr || file_name == nullptr) return -1;
	size = strlen(dir_name) + 1 + strlen(file_name) + 1;
	if ((size_t)this->allot((int)size, (void **)&p_name) < size) return -1;
	snprintf(p_name, size, "%s/%s", dir_name, file_name);
	this->name_list.push_back(p_name);
	if (display) printf("%s\n", p_name);
	return 0;
}

int Cpath::list(DIR_T *dir_name, DIR_T *term, int display, int to_list, int recursive)
{
	DIR *p_dir;
	struct dirent *p_dirent;

	if (dir_name == nullptr) return -1;
	if ((p_dir = opendir(dir_name)) == nullptr) return -1;

	while ((p_dirent = readdir(p_dir)) != nullptr)
	{
		if (strcmp(p_dirent->d_name, ".") == 0 || strcmp(p_dirent->d_name, "..") == 0) continue;
		if (p_dirent->d_type & DT_DIR)
		{
			if (display) printf(" %s   <DIR>\n", p_dirent->d_name);
			if (recursive)
			{
				std::string sub = std::string(dir_name) + "/" + p_dirent->d_name;

				this->list((DIR_T *)sub.c_str(), term, display, to_list, recursive);
			}
			continue;//directories are traversed, not added to name_list
		}
		if (term != nullptr && term[0] != 0 && strstr(p_dirent->d_name, term) == nullptr) continue;
		if (to_list) this->push_back(dir_name, p_dirent->d_name, display);
	}

	closedir(p_dir);
	return 0;
}

#endif//LINUX_OS

// ---------------------------------------------------------------------------
// Windows branch
// ---------------------------------------------------------------------------
#if WINDOWS_OS

int Cpath::push_back(dir_t *dir_name, file_t *file_name, int display)
{
	DIR_T *p_name;
	size_t chars;

	if (dir_name == nullptr || file_name == nullptr) return -1;
	chars = wcslen(dir_name) + 1 + wcslen(file_name) + 1;
	if ((size_t)this->allot((int)(chars * sizeof(DIR_T)), (void **)&p_name) < chars * sizeof(DIR_T)) return -1;
	wcscpy(p_name, dir_name);
	wcscat(p_name, TEXT("\\"));
	wcscat(p_name, file_name);
	this->name_list.push_back(p_name);
	if (display) _tprintf(TEXT("%s\n"), p_name);
	return 0;
}

int Cpath::list(DIR_T *dir_name, DIR_T *term, int display, int to_list, int recursive)
{
	WIN32_FIND_DATA ffd;
	HANDLE hFind;
	std::wstring dir = (dir_name != nullptr) ? dir_name : L"";
	std::wstring pattern;

	if (dir.empty()) return -1;
	while (dir.size() > 3 && (dir[dir.size() - 1] == L'\\' || dir[dir.size() - 1] == L'/'))
		dir.erase(dir.size() - 1);
	pattern = dir + TEXT("\\*");
	hFind = FindFirstFile(pattern.c_str(), &ffd);
	if (hFind == INVALID_HANDLE_VALUE) return -1;

	do
	{
		if (wcscmp(ffd.cFileName, TEXT(".")) == 0 || wcscmp(ffd.cFileName, TEXT("..")) == 0) continue;
		if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (display) _tprintf(TEXT("  %s/   <DIR>\n"), ffd.cFileName);
			if (recursive)
			{
				std::wstring sub = dir + TEXT("\\") + ffd.cFileName;

				this->list((DIR_T *)sub.c_str(), term, display, to_list, recursive);
			}
			continue;//directories are traversed, not added to name_list
		}
		if (term != nullptr && term[0] != 0 && wcsstr(ffd.cFileName, term) == nullptr) continue;
		if (to_list) this->push_back((dir_t *)dir.c_str(), ffd.cFileName, display);
	} while (FindNextFile(hFind, &ffd) != 0);

	FindClose(hFind);
	return 0;
}

#endif //WINDOWS_OS

int Cpath::list(string *dir_name, string *term, int display, int to_list, int recursive)//get list to name_list
{
	if (dir_name == nullptr || dir_name->empty()) return -1;
#if WINDOWS_OS
	this->ws_url = this->s_ws(dir_name);
	this->ws_term = (term != nullptr) ? this->s_ws(term) : std::wstring();
	return this->list((DIR_T *)this->ws_url.c_str(), (DIR_T *)this->ws_term.c_str(), display, to_list, recursive);
#endif
#if LINUX_OS
	return this->list((DIR_T *)dir_name->c_str(),
		(term != nullptr) ? (DIR_T *)term->c_str() : nullptr, display, to_list, recursive);
#endif
}

int Cpath::list(wstring *dir_name, wstring *term, int display, int to_list, int recursive)//get list to name_list
{
	if (dir_name == nullptr || dir_name->empty()) return -1;
#if WINDOWS_OS
	return this->list((DIR_T *)dir_name->c_str(),
		(term != nullptr) ? (DIR_T *)term->c_str() : nullptr, display, to_list, recursive);
#endif
#if LINUX_OS
	this->s_url = this->ws_s(dir_name);
	this->s_term = (term != nullptr) ? this->ws_s(term) : string();
	return this->list((DIR_T *)this->s_url.c_str(),
		term != nullptr ? (DIR_T *)this->s_term.c_str() : nullptr, display, to_list, recursive);
#endif
}

#if WINDOWS_OS
int Cpath::list(char *dir_name, char *term, int display, int to_list, int recursive)//get list to name_list
{
	if (dir_name == nullptr) return -1;

	this->s_url = dir_name;
	this->s_term = (term != nullptr) ? term : "";
	if (this->s_url.empty()) return -1;
	this->ws_url = this->s_ws(&this->s_url);
	this->ws_term = this->s_ws(&this->s_term);
	return this->list((DIR_T *)this->ws_url.c_str(), (DIR_T *)this->ws_term.c_str(), display, to_list, recursive);
}
#endif

int Cpath::list_s(int display, int to_list, int recursive)//get list to name_list
{
	return this->list((string *)&this->s_url, (string *)&this->s_term, display, to_list, recursive);
}

int Cpath::list_ws(int display, int to_list, int recursive)//get list to name_list
{
	return this->list((std::wstring *)&this->ws_url, (std::wstring *)&this->ws_term, display, to_list, recursive);
}

int Cpath::display(void *p)
{
	if (!p) return -1;
#if WINDOWS_OS
	_tprintf(TEXT("%s\n"), (TCHAR *)p);
#endif
#if LINUX_OS
	std::cout << (DIR_T *)p << endl;
#endif
	return 0;
}

int Cpath::display()
{
	if (this->name_list.empty()) return -1;
	{
		NAME_LIST::iterator it;

		for (it = this->name_list.begin(); it != this->name_list.end(); ++it) this->display((void *)*it);
	}
	return 0;
}

int Cpath::my_clear(void *p)
{
	DIR_T *i;

	while (!name_list.empty())
	{
		i = name_list.back();
		if (PATH_TEST) this->display(i);
		if (i) this->delete_allot((void **)&i);
		name_list.pop_back();
	}
	this->name_list.clear();
	return 0;
}

int Cpath::execute(Object *o) //execute input func
{
	if (this->name_list.empty()) return -1;
	{
		NAME_LIST::iterator it;
		int ret = -1;

		for (it = this->name_list.begin(); it != this->name_list.end(); ++it)
		{
			ret = o->execute((void *)*it);
			if (ret != 0) break;
		}
		return ret;
	}
}

#if PATH_TEST
#include "all_h_include.h"
int main(int argc, char *argv[])
{
	std::cout << "PATH_TEST\n\n";
#if WINDOWS_OS
	DIR_T *dir = L"../../src";
	DIR_T *term = L"";
#endif
#if LINUX_OS
	DIR_T *dir = (DIR_T *)".";
	DIR_T *term = (char *)".cpp";
#endif
	Cpath p;
	p.list(dir, term, 1);
	return 0;
}
#endif
