#ifndef WCSPBRK_H
#define WCSPBRK_H

#include "object/object.h"
#include <wchar.h>

namespace n_wcspbrk {
	class Cwcspbrk :public Object
	{
	public:
		Cwcspbrk();
		~Cwcspbrk();
		int my_init(void *p=nullptr);
		size_t my_size() { return sizeof(Cwcspbrk); }
		static wchar_t* wcspbrk_c(const wchar_t* s, const wchar_t* accept);
	};
}

using namespace n_wcspbrk;

#endif
