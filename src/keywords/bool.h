#ifndef BOOL_H
#define BOOL_H

#include "keyword.h"

namespace n_bool {
	class Cbool :public n_keyword::Ckeyword
	{
	public:
		Cbool();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_bool;

#endif
