#ifndef FPUTWS_H
#define FPUTWS_H

#include "object/object.h"
#include <wchar.h>

namespace n_fputws {
	class Cfputws :public Object
	{
	public:
		Cfputws();
		~Cfputws();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cfputws); }
		static int fputws_c(const wchar_t* str, FILE* stream);
	};
}

using namespace n_fputws;

#endif
