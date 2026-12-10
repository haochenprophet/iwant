#ifndef WCSCSPN_H
#define WCSCSPN_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcscspn {
	class Cwcscspn :public Object
	{
	public:
		Cwcscspn();
		~Cwcscspn();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcscspn); }
		static size_t wcscspn_c(const wchar_t* s, const wchar_t* reject);
	};
}

using namespace n_wcscspn;

#endif
