#ifndef OUR_H
#define OUR_H

#include "keyword.h"

namespace n_our {
	class Cour :public n_keyword::Ckeyword
	{
	public:
		Cour();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_our;

#endif
