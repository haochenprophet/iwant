#ifndef __IDENTIFIER_H
#define __IDENTIFIER_H

#include "keyword.h"

namespace n___identifier {
	class C__identifier :public n_keyword::Ckeyword
	{
	public:
		C__identifier();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___identifier;

#endif
