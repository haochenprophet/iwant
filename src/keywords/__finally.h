#ifndef __FINALLY_H
#define __FINALLY_H

#include "keyword.h"

namespace n___finally {
	class C__finally :public n_keyword::Ckeyword
	{
	public:
		C__finally();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___finally;

#endif
