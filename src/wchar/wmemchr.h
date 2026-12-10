#ifndef WMEMCHR_H
#define WMEMCHR_H

#include "object/object.h"
#include <wchar.h>

namespace n_wmemchr {
	class Cwmemchr :public Object
	{
	public:
		Cwmemchr();
		~Cwmemchr();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwmemchr); }
		static wchar_t* wmemchr_c(const wchar_t* s, wchar_t c, size_t n);
	};
}

using namespace n_wmemchr;

#endif
