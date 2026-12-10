#ifndef STRRCHR_H
#define STRRCHR_H

#include "object/object.h"
#include <string.h>

namespace n_strrchr {
	class Cstrrchr :public Object
	{
	public:
		Cstrrchr();
		~Cstrrchr();
		int my_init(void *p=nullptr);
		static char* strrchr_c(const char* s, int c);
	};
}

using namespace n_strrchr;

#endif
