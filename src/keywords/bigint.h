#ifndef BIGINT_H
#define BIGINT_H

#include "keyword.h"

namespace n_bigint {
	class Cbigint :public n_keyword::Ckeyword
	{
	public:
		Cbigint();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_bigint;

#endif
