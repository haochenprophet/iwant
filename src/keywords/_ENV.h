#ifndef _ENV_H
#define _ENV_H

#include "keyword.h"

namespace n__ENV {
	class C_ENV :public n_keyword::Ckeyword
	{
	public:
		C_ENV();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__ENV;

#endif
