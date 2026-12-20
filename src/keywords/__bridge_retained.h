#ifndef __BRIDGE_RETAINED_H
#define __BRIDGE_RETAINED_H

#include "keyword.h"

namespace n___bridge_retained {
	class C__bridge_retained :public n_keyword::Ckeyword
	{
	public:
		C__bridge_retained();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___bridge_retained;

#endif
