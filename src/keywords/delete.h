#ifndef DELETE_H
#define DELETE_H

#include "keyword.h"

namespace n_delete {
	class Cdelete :public n_keyword::Ckeyword
	{
	public:
		Cdelete();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_delete;

#endif
