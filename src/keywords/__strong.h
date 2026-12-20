#ifndef __STRONG_H
#define __STRONG_H

#include "keyword.h"

namespace n___strong {
	class C__strong :public n_keyword::Ckeyword
	{
	public:
		C__strong();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___strong;

#endif
