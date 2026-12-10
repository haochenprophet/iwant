#ifndef WCSCMP_H
#define WCSCMP_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcscmp {
	class Cwcscmp :public Object
	{
	public:
		Cwcscmp();
		~Cwcscmp();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcscmp); }
		static int wcscmp_c(const wchar_t* s1, const wchar_t* s2);
	};
}

using namespace n_wcscmp;

#endif
