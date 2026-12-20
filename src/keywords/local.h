#ifndef LOCAL_H
#define LOCAL_H

#include "keyword.h"

namespace n_local {
	class Clocal :public n_keyword::Ckeyword
	{
	public:
		Clocal();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_local;

#endif
