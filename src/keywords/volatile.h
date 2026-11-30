#ifndef VOLATILE_H
#define VOLATILE_H

#include "keyword.h"

namespace n_volatile {
	class Cvolatile :public n_keyword::Ckeyword
	{
	public:
		Cvolatile();
		int my_init(void *p=nullptr);
	};
}

using namespace n_volatile;

#endif
