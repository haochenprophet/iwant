#ifndef WCSNCPY_H
#define WCSNCPY_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcsncpy {
	class Cwcsncpy :public Object
	{
	public:
		Cwcsncpy();
		~Cwcsncpy();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcsncpy); }
		static wchar_t* wcsncpy_c(wchar_t* dest, const wchar_t* src, size_t n);
	};
}

using namespace n_wcsncpy;

#endif
