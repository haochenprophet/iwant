#ifndef WMEMCPY_H
#define WMEMCPY_H

#include "object/object.h"
#include <wchar.h>

namespace n_wmemcpy {
	class Cwmemcpy :public Object
	{
	public:
		Cwmemcpy();
		~Cwmemcpy();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwmemcpy); }
		static wchar_t* wmemcpy_c(wchar_t* dest, const wchar_t* src, size_t n);
	};
}

using namespace n_wmemcpy;

#endif
