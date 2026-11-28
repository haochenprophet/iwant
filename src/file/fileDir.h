#ifndef FILEDIR_H
#define FILEDIR_H

#include "object/object.h"

namespace n_fileDir {

	class CfileDir :public Object
	{
	public:
		CfileDir();
		~CfileDir();
		int my_init(void *p=nullptr);
		int mkdir(char *dir, int recursive=0);//make directory
		int rmdir(char *dir);//remove empty directory
		int walk(char *dir);//recursive path list
		int tree(char *dir);//tree view
		int glob(char *dir, char *pattern);//wildcard list of one directory
		static int match(char *name, char *pattern);//* and ? wildcard
	private:
		int walk_one(char *dir, int depth, int tree_mode);
	};

}

using namespace n_fileDir;

#endif
