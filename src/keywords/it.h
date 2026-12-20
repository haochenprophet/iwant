#ifndef IT_H
#define IT_H

#include "keyword.h"

namespace n_it {
	class Cit :public n_keyword::Ckeyword
	{
	public:
		Cit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_it;

#endif
