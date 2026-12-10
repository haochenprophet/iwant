#ifndef WSCANF_H
#define WSCANF_H

#include "object/object.h"
#include <wchar.h>

namespace n_wscanf {
	class Cwscanf :public Object
	{
	public:
		Cwscanf();
		~Cwscanf();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwscanf); }
		static int wscanf_c(const wchar_t* format, ...);
	};
}

using namespace n_wscanf;

#endif
