#ifndef __TRY__FINALLY_H
#define __TRY__FINALLY_H

#include "keyword.h"

namespace n___try__finally {
	class C__try__finally :public n_keyword::Ckeyword
	{
	public:
		C__try__finally();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___try__finally;

#endif
