#ifndef LOGOUT_H
#define LOGOUT_H

#include "keyword.h"

namespace n_logout {
	class Clogout :public n_keyword::Ckeyword
	{
	public:
		Clogout();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_logout;

#endif
