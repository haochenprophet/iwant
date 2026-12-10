#ifndef WMEMMOVE_H
#define WMEMMOVE_H

#include "object/object.h"
#include <wchar.h>

namespace n_wmemmove {
	class Cwmemmove :public Object
	{
	public:
		Cwmemmove();
		~Cwmemmove();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwmemmove); }
		static wchar_t* wmemmove_c(wchar_t* dest, const wchar_t* src, size_t n);
	};
}

using namespace n_wmemmove;

#endif
