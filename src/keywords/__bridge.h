#ifndef __BRIDGE_H
#define __BRIDGE_H

#include "keyword.h"

namespace n___bridge {
	class C__bridge :public n_keyword::Ckeyword
	{
	public:
		C__bridge();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___bridge;

#endif
