#ifndef UMASK_H
#define UMASK_H

#include "keyword.h"

namespace n_umask {
	class Cumask :public n_keyword::Ckeyword
	{
	public:
		Cumask();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_umask;

#endif
