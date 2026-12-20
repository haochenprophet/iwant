#ifndef BY_H
#define BY_H

#include "keyword.h"

namespace n_by {
	class Cby :public n_keyword::Ckeyword
	{
	public:
		Cby();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_by;

#endif
