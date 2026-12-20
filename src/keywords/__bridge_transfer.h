#ifndef __BRIDGE_TRANSFER_H
#define __BRIDGE_TRANSFER_H

#include "keyword.h"

namespace n___bridge_transfer {
	class C__bridge_transfer :public n_keyword::Ckeyword
	{
	public:
		C__bridge_transfer();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___bridge_transfer;

#endif
