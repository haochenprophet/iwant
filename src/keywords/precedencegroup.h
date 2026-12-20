#ifndef PRECEDENCEGROUP_H
#define PRECEDENCEGROUP_H

#include "keyword.h"

namespace n_precedencegroup {
	class Cprecedencegroup :public n_keyword::Ckeyword
	{
	public:
		Cprecedencegroup();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_precedencegroup;

#endif
