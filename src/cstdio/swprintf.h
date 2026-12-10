#ifndef SWPRINTF_H
#define SWPRINTF_H

#include "object/object.h"
#include <wchar.h>

namespace n_swprintf {
	class Cswprintf :public Object
	{
	public:
		Cswprintf();
		~Cswprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cswprintf); }
		static int swprintf_c(wchar_t* s, size_t n, const wchar_t* format, ...);
	};
}

using namespace n_swprintf;

#endif
