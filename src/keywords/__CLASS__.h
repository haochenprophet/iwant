#ifndef __CLASS___H
#define __CLASS___H

#include "keyword.h"

namespace n___CLASS__ {
	class C__CLASS__ :public n_keyword::Ckeyword
	{
	public:
		C__CLASS__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___CLASS__;

#endif
