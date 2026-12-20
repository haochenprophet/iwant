#ifndef UNMANAGED_H
#define UNMANAGED_H

#include "keyword.h"

namespace n_unmanaged {
	class Cunmanaged :public n_keyword::Ckeyword
	{
	public:
		Cunmanaged();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unmanaged;

#endif
