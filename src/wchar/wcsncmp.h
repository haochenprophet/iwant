#ifndef WCSNCMP_H
#define WCSNCMP_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcsncmp {
	class Cwcsncmp :public Object
	{
	public:
		Cwcsncmp();
		~Cwcsncmp();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcsncmp); }
		static int wcsncmp_c(const wchar_t* s1, const wchar_t* s2, size_t n);
	};
}

using namespace n_wcsncmp;

#endif
