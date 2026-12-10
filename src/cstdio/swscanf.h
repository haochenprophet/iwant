#ifndef SWSCANF_H
#define SWSCANF_H

#include "object/object.h"
#include <wchar.h>

namespace n_swscanf {
	class Cswscanf :public Object
	{
	public:
		Cswscanf();
		~Cswscanf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cswscanf); }
		static int swscanf_c(const wchar_t* s, const wchar_t* format, ...);
	};
}

using namespace n_swscanf;

#endif
