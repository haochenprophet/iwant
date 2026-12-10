#ifndef WPRINTF_H
#define WPRINTF_H

#include "object/object.h"
#include <wchar.h>

namespace n_wprintf {
	class Cwprintf :public Object
	{
	public:
		Cwprintf();
		~Cwprintf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwprintf); }
		static int wprintf_c(const wchar_t* format, ...);
	};
}

using namespace n_wprintf;

#endif
