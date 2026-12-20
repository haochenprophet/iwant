#ifndef OPAQUE_H
#define OPAQUE_H

#include "keyword.h"

namespace n_opaque {
	class Copaque :public n_keyword::Ckeyword
	{
	public:
		Copaque();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_opaque;

#endif
