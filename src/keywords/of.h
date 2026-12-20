#ifndef OF_H
#define OF_H

#include "keyword.h"

namespace n_of {
	class Cof :public n_keyword::Ckeyword
	{
	public:
		Cof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_of;

#endif
