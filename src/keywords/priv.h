#ifndef PRIV_H
#define PRIV_H

#include "keyword.h"

namespace n_priv {
	class Cpriv :public n_keyword::Ckeyword
	{
	public:
		Cpriv();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_priv;

#endif
