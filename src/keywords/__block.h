#ifndef __BLOCK_H
#define __BLOCK_H

#include "keyword.h"

namespace n___block {
	class C__block :public n_keyword::Ckeyword
	{
	public:
		C__block();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___block;

#endif
