#ifndef STRUCT_H
#define STRUCT_H

#include "keyword.h"

namespace n_struct {
	class Cstruct :public n_keyword::Ckeyword
	{
	public:
		Cstruct();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_struct;

#endif
