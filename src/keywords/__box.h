#ifndef __BOX_H
#define __BOX_H

#include "keyword.h"

namespace n___box {
	class C__box :public n_keyword::Ckeyword
	{
	public:
		C__box();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___box;

#endif
