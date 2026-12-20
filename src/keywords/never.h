#ifndef NEVER_H
#define NEVER_H

#include "keyword.h"

namespace n_never {
	class Cnever :public n_keyword::Ckeyword
	{
	public:
		Cnever();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_never;

#endif
