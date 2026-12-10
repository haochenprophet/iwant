#ifndef VFWPRINTF_H
#define VFWPRINTF_H

#include "object/object.h"
#include <wchar.h>

namespace n_vfwprintf {
	class Cvfwprintf :public Object
	{
	public:
		Cvfwprintf();
		~Cvfwprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cvfwprintf); }
		static int vfwprintf_c(FILE* stream, const wchar_t* format, va_list arg);
	};
}

using namespace n_vfwprintf;

#endif
