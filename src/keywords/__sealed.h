#ifndef __SEALED_H
#define __SEALED_H

#include "keyword.h"

namespace n___sealed {
	class C__sealed :public n_keyword::Ckeyword
	{
	public:
		C__sealed();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___sealed;

#endif
