#ifndef STRCAT_H
#define STRCAT_H

#include "object/object.h"
#include <string.h>

namespace n_strcat {
	class Cstrcat :public Object
	{
	public:
		Cstrcat();
		~Cstrcat();
		int my_init(void *p=nullptr);
		static char* strcat_c(char* dest, const char* src);
	};
}

using namespace n_strcat;

#endif
