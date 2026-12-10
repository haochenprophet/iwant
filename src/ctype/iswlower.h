#ifndef ISWLOWER_H
#define ISWLOWER_H

#include "object/object.h"
#include <wctype.h>

namespace n_iswlower {
	class Ciswlower :public Object
	{
	public:
		Ciswlower();
		~Ciswlower();
		int my_init(void *p=nullptr);
		static int iswlower_c(wint_t wc);
	};
}

using namespace n_iswlower;

#endif
