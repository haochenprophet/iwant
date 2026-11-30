#ifndef LONG_H
#define LONG_H

#include "keyword.h"

namespace n_long {
	class Clong :public n_keyword::Ckeyword
	{
	public:
		Clong();
		int my_init(void *p=nullptr);
	};
}

using namespace n_long;

#endif
