#ifndef UNSIZED_H
#define UNSIZED_H

#include "keyword.h"

namespace n_unsized {
	class Cunsized :public n_keyword::Ckeyword
	{
	public:
		Cunsized();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unsized;

#endif
