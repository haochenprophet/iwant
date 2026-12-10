#ifndef WMEMCMP_H
#define WMEMCMP_H

#include "object/object.h"
#include <wchar.h>

namespace n_wmemcmp {
	class Cwmemcmp :public Object
	{
	public:
		Cwmemcmp();
		~Cwmemcmp();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwmemcmp); }
		static int wmemcmp_c(const wchar_t* s1, const wchar_t* s2, size_t n);
	};
}

using namespace n_wmemcmp;

#endif
