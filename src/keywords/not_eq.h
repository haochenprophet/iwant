#ifndef NOT_EQ_H
#define NOT_EQ_H

#include "keyword.h"

namespace n_not_eq {
	class Cnot_eq :public n_keyword::Ckeyword
	{
	public:
		Cnot_eq();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_not_eq;

#endif
