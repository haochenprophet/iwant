#ifndef AUTORELEASING_H
#define AUTORELEASING_H

#include "keyword.h"

namespace n_autoreleasing {
	class Cautoreleasing :public n_keyword::Ckeyword
	{
	public:
		Cautoreleasing();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_autoreleasing;

#endif
