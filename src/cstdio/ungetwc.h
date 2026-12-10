#ifndef UNGETWC_H
#define UNGETWC_H

#include "object/object.h"
#include <wchar.h>

namespace n_ungetwc {
	class Cungetwc :public Object
	{
	public:
		Cungetwc();
		~Cungetwc();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cungetwc); }
		static wint_t ungetwc_c(wint_t wc, FILE* stream);
	};
}

using namespace n_ungetwc;

#endif
