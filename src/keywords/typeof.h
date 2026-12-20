#ifndef TYPEOF_H
#define TYPEOF_H

#include "keyword.h"

namespace n_typeof {
	class Ctypeof :public n_keyword::Ckeyword
	{
	public:
		Ctypeof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_typeof;

#endif
