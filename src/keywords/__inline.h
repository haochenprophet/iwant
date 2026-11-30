#ifndef __INLINE_H
#define __INLINE_H

#include "keyword.h"

namespace n___inline {
	class C__inline :public n_keyword::Ckeyword
	{
	public:
		C__inline();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___inline;

#endif
