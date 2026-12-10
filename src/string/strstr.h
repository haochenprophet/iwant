#ifndef STRSTR_H
#define STRSTR_H

#include "object/object.h"
#include <string.h>

namespace n_strstr {
	class Cstrstr :public Object
	{
	public:
		Cstrstr();
		~Cstrstr();
		int my_init(void *p=nullptr);
		static char* strstr_c(const char* haystack, const char* needle);
	};
}

using namespace n_strstr;

#endif
