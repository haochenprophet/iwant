#ifndef PUTWCHAR_H
#define PUTWCHAR_H

#include "object/object.h"
#include <wchar.h>

namespace n_putwchar {
	class Cputwchar :public Object
	{
	public:
		Cputwchar();
		~Cputwchar();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cputwchar); }
		static wint_t putwchar_c(wchar_t wc);
	};
}

using namespace n_putwchar;

#endif
