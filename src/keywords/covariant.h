#ifndef COVARIANT_H
#define COVARIANT_H

#include "keyword.h"

namespace n_covariant {
	class Ccovariant :public n_keyword::Ckeyword
	{
	public:
		Ccovariant();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_covariant;

#endif
