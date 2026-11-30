#ifndef __LINE___H
#define __LINE___H

#include "keyword.h"

namespace n___LINE__ {
	class C__LINE__ :public n_keyword::Ckeyword
	{
	public:
		C__LINE__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___LINE__;

#endif
