#ifndef _PRAGMA_H
#define _PRAGMA_H

#include "keyword.h"

namespace n__pragma {
	class C_pragma :public n_keyword::Ckeyword
	{
	public:
		C_pragma();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__pragma;

#endif
