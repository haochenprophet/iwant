#ifndef RETHROWS_H
#define RETHROWS_H

#include "keyword.h"

namespace n_rethrows {
	class Crethrows :public n_keyword::Ckeyword
	{
	public:
		Crethrows();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_rethrows;

#endif
