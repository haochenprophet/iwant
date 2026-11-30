#ifndef FALSE_H
#define FALSE_H

#include "keyword.h"

namespace n_false {
	class Cfalse :public n_keyword::Ckeyword
	{
	public:
		Cfalse();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_false;

#endif
