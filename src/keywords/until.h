#ifndef UNTIL_H
#define UNTIL_H

#include "keyword.h"

namespace n_until {
	class Cuntil :public n_keyword::Ckeyword
	{
	public:
		Cuntil();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_until;

#endif
