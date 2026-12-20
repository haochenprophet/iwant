#ifndef __COVARIANT_H
#define __COVARIANT_H

#include "keyword.h"

namespace n___covariant {
	class C__covariant :public n_keyword::Ckeyword
	{
	public:
		C__covariant();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___covariant;

#endif
