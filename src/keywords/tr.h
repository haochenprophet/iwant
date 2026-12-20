#ifndef TR_H
#define TR_H

#include "keyword.h"

namespace n_tr {
	class Ctr :public n_keyword::Ckeyword
	{
	public:
		Ctr();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_tr;

#endif
