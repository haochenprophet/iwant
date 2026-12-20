#ifndef REF_H
#define REF_H

#include "keyword.h"

namespace n_ref {
	class Cref :public n_keyword::Ckeyword
	{
	public:
		Cref();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_ref;

#endif
