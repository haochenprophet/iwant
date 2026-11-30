#ifndef __NOGC_H
#define __NOGC_H

#include "keyword.h"

namespace n___nogc {
	class C__nogc :public n_keyword::Ckeyword
	{
	public:
		C__nogc();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___nogc;

#endif
