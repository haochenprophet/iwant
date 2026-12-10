#ifndef TOWLOWER_H
#define TOWLOWER_H

#include "object/object.h"
#include <wctype.h>

namespace n_towlower {
	class Ctowlower :public Object
	{
	public:
		Ctowlower();
		~Ctowlower();
		int my_init(void *p=nullptr);
		static wint_t towlower_c(wint_t wc);
	};
}

using namespace n_towlower;

#endif
