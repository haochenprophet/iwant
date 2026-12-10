#ifndef WCSSPN_H
#define WCSSPN_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcsspn {
	class Cwcsspn :public Object
	{
	public:
		Cwcsspn();
		~Cwcsspn();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcsspn); }
		static size_t wcsspn_c(const wchar_t* s, const wchar_t* accept);
	};
}

using namespace n_wcsspn;

#endif
