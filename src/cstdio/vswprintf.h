#ifndef VSWPRINTF_H
#define VSWPRINTF_H

#include "object/object.h"
#include <wchar.h>

namespace n_vswprintf {
	class Cvswprintf :public Object
	{
	public:
		Cvswprintf();
		~Cvswprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cvswprintf); }
		static int vswprintf_c(wchar_t* s, size_t n, const wchar_t* format, va_list arg);
	};
}

using namespace n_vswprintf;

#endif
