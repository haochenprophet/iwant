#ifndef REDO_H
#define REDO_H

#include "keyword.h"

namespace n_redo {
	class Credo :public n_keyword::Ckeyword
	{
	public:
		Credo();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_redo;

#endif
