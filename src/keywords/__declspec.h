#ifndef __DECLSPEC_H
#define __DECLSPEC_H

#include "keyword.h"

namespace n___declspec {
	class C__declspec :public n_keyword::Ckeyword
	{
	public:
		C__declspec();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___declspec;

#endif
