#ifndef WCSCOLL_H
#define WCSCOLL_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcscoll {
	class Cwcscoll :public Object
	{
	public:
		Cwcscoll();
		~Cwcscoll();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcscoll); }
		static int wcscoll_c(const wchar_t* s1, const wchar_t* s2);
	};
}

using namespace n_wcscoll;

#endif
