#ifndef WCSSTR_H
#define WCSSTR_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcsstr {
	class Cwcsstr :public Object
	{
	public:
		Cwcsstr();
		~Cwcsstr();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcsstr); }
		static wchar_t* wcsstr_c(const wchar_t* haystack, const wchar_t* needle);
	};
}

using namespace n_wcsstr;

#endif
