#ifndef FPUTWC_H
#define FPUTWC_H

#include "object/object.h"
#include <wchar.h>

namespace n_fputwc {
	class Cfputwc :public Object
	{
	public:
		Cfputwc();
		~Cfputwc();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfputwc); }
		static wint_t fputwc_c(wchar_t wc, FILE* stream);
	};
}

using namespace n_fputwc;

#endif
