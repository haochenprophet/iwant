#ifndef STRONG_H
#define STRONG_H

#include "keyword.h"

namespace n_strong {
	class Cstrong :public n_keyword::Ckeyword
	{
	public:
		Cstrong();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_strong;

#endif
