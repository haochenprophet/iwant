#ifndef WCSCHR_H
#define WCSCHR_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcschr {
	class Cwcschr :public Object
	{
	public:
		Cwcschr();
		~Cwcschr();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcschr); }
		static wchar_t* wcschr_c(const wchar_t* s, wchar_t c);
	};
}

using namespace n_wcschr;

#endif
