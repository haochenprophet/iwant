#ifndef PATH_H
#define PATH_H

#include "object/object.h"
#include "os/os.h" //DIR_T
#include "path_action.h"

typedef std::list<DIR_T *> NAME_LIST;

namespace n_path {
	class Cpath :public Object
	{
	public:
		NAME_LIST name_list;
	public:
		Cpath();
		Cpath(const Cpath &other);
		~Cpath();

		// Pure path algebra operators (no filesystem side effects):
		//   +  create: join the left (original) path with the right path text
		//   -  delete: strip a matching trailing component sequence from the left path
		//   =  modify: replace the path text (left original -> right modified text)
		Cpath &operator=(const Cpath &other);
		Cpath &operator=(const std::string &path_text);
		Cpath &operator=(const char *path_text);

		Cpath operator+(const Cpath &other) const;
		Cpath operator+(const std::string &other) const;
		Cpath operator+(const char *other) const;
		Cpath &operator+=(const Cpath &other);
		Cpath &operator+=(const std::string &other);
		Cpath &operator+=(const char *other);

		Cpath operator-(const Cpath &other) const;
		Cpath operator-(const std::string &other) const;
		Cpath operator-(const char *other) const;
		Cpath &operator-=(const Cpath &other);
		Cpath &operator-=(const std::string &other);
		Cpath &operator-=(const char *other);

		std::string path_text() const { return this->s_url; }
		int push_back (dir_t * dir_name, file_t * file_name, int display = 0);
		int list(DIR_T *dir_name,DIR_T *term=nullptr,int display=1,int to_list=1,int recursive=0);//get list to name_list
		int list(string *dir_name, string *term = nullptr, int display = 1, int to_list = 1, int recursive = 0);//get list to name_list
		int list(wstring *dir_name, wstring *term = nullptr, int display = 1, int to_list = 1, int recursive = 0);//get list to name_list
#if WINDOWS_OS
		int list(char* dir_name, char* term = nullptr, int display = 1, int to_list = 1, int recursive = 0);//get list to name_list
#endif
		int list_s(int display = 1, int to_list = 1, int recursive = 0);//get list to name_list
		int list_ws(int display, int to_list, int recursive = 0);
		int my_clear(void *p=nullptr);
		int display(void *p) override;
		int display();
		// Round 9: command object surface.
		int set_action_parameter(int argc, char* argv[]) override;
		int do_action(void *a = nullptr) override;
		int deal_cmd(int argc, char *argv[]) override;
		std::string s_arg2;
		std::string s_arg3;
		std::string s_arg4;
		bool force_rules;
		bool win_rules;
		bool posix_rules;
		bool ci_rules;
		int arg_count;
		using Object::execute;//Round 060: unhide base overload
		int execute(Object *o); //execute o->execute() 
	};

}
using namespace n_path;

#endif
