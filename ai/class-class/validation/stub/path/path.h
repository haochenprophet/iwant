#ifndef PATH_H
#define PATH_H

#include "object/object.h"

namespace n_path {

	class Cpath :public Object
	{
	public:
		int list(char* dir_name, char* term=nullptr, int display=1, int to_list=1, int recursive=0);
		int display();
		int display(void *p);
		int execute(Object *o);
	};

}

using namespace n_path;

#endif
