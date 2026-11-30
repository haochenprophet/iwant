#ifndef GLOBAL_H
#define GLOBAL_H

#include "keyword.h"

namespace n_global {
	class Cglobal :public n_keyword::Ckeyword
	{
	public:
		Cglobal();
		int my_init(void *p=nullptr);
	};
}

using namespace n_global;

#endif
