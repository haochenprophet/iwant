#ifndef TYPEDEF_H
#define TYPEDEF_H

#include "keyword.h"

namespace n_typedef {
	class Ctypedef :public n_keyword::Ckeyword
	{
	public:
		Ctypedef();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_typedef;

#endif
