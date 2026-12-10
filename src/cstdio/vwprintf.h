#ifndef VWPRINTF_H
#define VWPRINTF_H

#include "object/object.h"
#include <wchar.h>

namespace n_vwprintf {
	class Cvwprintf :public Object
	{
	public:
		Cvwprintf();
		~Cvwprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cvwprintf); }
		static int vwprintf_c(const wchar_t* format, va_list arg);
	};
}

using namespace n_vwprintf;

#endif
