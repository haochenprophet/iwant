#ifndef SIZEOF_H
#define SIZEOF_H

#include "keyword.h"

namespace n_sizeof {
	class Csizeof :public n_keyword::Ckeyword
	{
	public:
		Csizeof();
		int my_init(void *p=nullptr);
	};
}

using namespace n_sizeof;

#endif
