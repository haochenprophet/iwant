#ifndef WCSCPY_H
#define WCSCPY_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcscpy {
	class Cwcscpy :public Object
	{
	public:
		Cwcscpy();
		~Cwcscpy();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcscpy); }
		static wchar_t* wcscpy_c(wchar_t* dest, const wchar_t* src);
	};
}

using namespace n_wcscpy;

#endif
