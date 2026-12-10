#ifndef VDPRINTF_H
#define VDPRINTF_H

#include "object/object.h"
#include <stdio.h>
#include <stdarg.h>

namespace n_vdprintf {
	class Cvdprintf :public Object
	{
	public:
		Cvdprintf();
		~Cvdprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cvdprintf); }
		static int vdprintf_c(int fd, const char* format, va_list ap);
	};
}

using namespace n_vdprintf;

#endif
