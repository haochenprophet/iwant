#ifndef TYPEOF_UNQUAL_H
#define TYPEOF_UNQUAL_H

#include "keyword.h"

namespace n_typeof_unqual {
	class Ctypeof_unqual :public n_keyword::Ckeyword
	{
	public:
		Ctypeof_unqual();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_typeof_unqual;

#endif
