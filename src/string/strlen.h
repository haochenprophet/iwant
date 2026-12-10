#ifndef STRLEN_H
#define STRLEN_H

#include "object/object.h"
#include <string.h>

namespace n_strlen {
	class Cstrlen :public Object
	{
	public:
		Cstrlen();
		~Cstrlen();
		int my_init(void *p=nullptr);
		static size_t strlen_c(const char* s);
	};
}

using namespace n_strlen;

#endif
