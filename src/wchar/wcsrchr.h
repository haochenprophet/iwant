#ifndef WCSRCHR_H
#define WCSRCHR_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcsrchr {
	class Cwcsrchr :public Object
	{
	public:
		Cwcsrchr();
		~Cwcsrchr();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcsrchr); }
		static wchar_t* wcsrchr_c(const wchar_t* s, wchar_t c);
	};
}

using namespace n_wcsrchr;

#endif
