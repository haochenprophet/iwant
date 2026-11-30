#ifndef __ABSTRACT_H
#define __ABSTRACT_H

#include "keyword.h"

namespace n___abstract {
	class C__abstract :public n_keyword::Ckeyword
	{
	public:
		C__abstract();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___abstract;

#endif
