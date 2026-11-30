#ifndef __METHOD___H
#define __METHOD___H

#include "keyword.h"

namespace n___METHOD__ {
	class C__METHOD__ :public n_keyword::Ckeyword
	{
	public:
		C__METHOD__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___METHOD__;

#endif
