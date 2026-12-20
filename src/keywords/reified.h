#ifndef REIFIED_H
#define REIFIED_H

#include "keyword.h"

namespace n_reified {
	class Creified :public n_keyword::Ckeyword
	{
	public:
		Creified();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_reified;

#endif
