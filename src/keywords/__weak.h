#ifndef __WEAK_H
#define __WEAK_H

#include "keyword.h"

namespace n___weak {
	class C__weak :public n_keyword::Ckeyword
	{
	public:
		C__weak();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___weak;

#endif
