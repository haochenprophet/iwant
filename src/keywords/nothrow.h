#ifndef NOTHROW_H
#define NOTHROW_H

#include "keyword.h"

namespace n_nothrow {
	class Cnothrow :public n_keyword::Ckeyword
	{
	public:
		Cnothrow();
		int my_init(void *p=nullptr);
	};
}

using namespace n_nothrow;

#endif
