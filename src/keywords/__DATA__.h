#ifndef __DATA___H
#define __DATA___H

#include "keyword.h"

namespace n___DATA__ {
	class C__DATA__ :public n_keyword::Ckeyword
	{
	public:
		C__DATA__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___DATA__;

#endif
