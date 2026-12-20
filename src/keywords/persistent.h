#ifndef PERSISTENT_H
#define PERSISTENT_H

#include "keyword.h"

namespace n_persistent {
	class Cpersistent :public n_keyword::Ckeyword
	{
	public:
		Cpersistent();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_persistent;

#endif
