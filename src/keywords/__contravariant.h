#ifndef __CONTRAVARIANT_H
#define __CONTRAVARIANT_H

#include "keyword.h"

namespace n___contravariant {
	class C__contravariant :public n_keyword::Ckeyword
	{
	public:
		C__contravariant();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___contravariant;

#endif
