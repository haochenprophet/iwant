#ifndef UNSET_H
#define UNSET_H

#include "keyword.h"

namespace n_unset {
	class Cunset :public n_keyword::Ckeyword
	{
	public:
		Cunset();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unset;

#endif
