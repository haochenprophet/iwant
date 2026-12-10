#ifndef VSWSCANF_H
#define VSWSCANF_H

#include "object/object.h"
#include <wchar.h>

namespace n_vswscanf {
	class Cvswscanf :public Object
	{
	public:
		Cvswscanf();
		~Cvswscanf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cvswscanf); }
		static int vswscanf_c(const wchar_t* s, const wchar_t* format, va_list arg);
	};
}

using namespace n_vswscanf;

#endif
