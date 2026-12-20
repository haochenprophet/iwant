#ifndef __UNSAFE_UNRETAINED_H
#define __UNSAFE_UNRETAINED_H

#include "keyword.h"

namespace n___unsafe_unretained {
	class C__unsafe_unretained :public n_keyword::Ckeyword
	{
	public:
		C__unsafe_unretained();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___unsafe_unretained;

#endif
