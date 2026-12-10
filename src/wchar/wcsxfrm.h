#ifndef WCSXFRM_H
#define WCSXFRM_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcsxfrm {
	class Cwcsxfrm :public Object
	{
	public:
		Cwcsxfrm();
		~Cwcsxfrm();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcsxfrm); }
		static size_t wcsxfrm_c(wchar_t* dest, const wchar_t* src, size_t n);
	};
}

using namespace n_wcsxfrm;

#endif
