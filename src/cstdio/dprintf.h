#ifndef DPRINTF_H
#define DPRINTF_H

#include "object/object.h"
#include <stdio.h>
#include <stdarg.h>

namespace n_dprintf {
	class Cdprintf :public Object
	{
	public:
		Cdprintf();
		~Cdprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cdprintf); }
		static int dprintf_c(int fd, const char* format, ...);
	};
}

using namespace n_dprintf;

#endif
