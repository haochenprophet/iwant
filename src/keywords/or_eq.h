#ifndef OR_EQ_H
#define OR_EQ_H

#include "keyword.h"

namespace n_or_eq {
	class Cor_eq :public n_keyword::Ckeyword
	{
	public:
		Cor_eq();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_or_eq;

#endif
