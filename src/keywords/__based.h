#ifndef __BASED_H
#define __BASED_H

#include "keyword.h"

namespace n___based {
	class C__based :public n_keyword::Ckeyword
	{
	public:
		C__based();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___based;

#endif
