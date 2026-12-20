#ifndef __AUTORELEASING_H
#define __AUTORELEASING_H

#include "keyword.h"

namespace n___autoreleasing {
	class C__autoreleasing :public n_keyword::Ckeyword
	{
	public:
		C__autoreleasing();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___autoreleasing;

#endif
