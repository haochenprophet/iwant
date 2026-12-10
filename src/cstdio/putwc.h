#ifndef PUTWC_H
#define PUTWC_H

#include "object/object.h"
#include <wchar.h>

namespace n_putwc {
	class Cputwc :public Object
	{
	public:
		Cputwc();
		~Cputwc();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cputwc); }
		static wint_t putwc_c(wchar_t wc, FILE* stream);
	};
}

using namespace n_putwc;

#endif
