#ifndef KEYWORDS_NOT_H
#define KEYWORDS_NOT_H

#include "keyword.h"

namespace n_not {
	class Cnot :public n_keyword::Ckeyword
	{
	public:
		Cnot();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_not;

#endif
