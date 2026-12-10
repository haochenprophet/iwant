#ifndef WMEMSET_H
#define WMEMSET_H

#include "object/object.h"
#include <wchar.h>

namespace n_wmemset {
	class Cwmemset :public Object
	{
	public:
		Cwmemset();
		~Cwmemset();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwmemset); }
		static wchar_t* wmemset_c(wchar_t* s, wchar_t c, size_t n);
	};
}

using namespace n_wmemset;

#endif
