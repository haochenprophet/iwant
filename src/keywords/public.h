#ifndef PUBLIC_H
#define PUBLIC_H

#include "keyword.h"

namespace n_public {
	class Cpublic :public n_keyword::Ckeyword
	{
	public:
		Cpublic();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_public;

#endif
