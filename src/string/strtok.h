#ifndef STRTOK_H
#define STRTOK_H

#include "object/object.h"
#include <string.h>

namespace n_strtok {
	class Cstrtok :public Object
	{
	public:
		Cstrtok();
		~Cstrtok();
		int my_init(void *p=nullptr);
		static char* strtok_c(char* str, const char* delim);
	};
}

using namespace n_strtok;

#endif
