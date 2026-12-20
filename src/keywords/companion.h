#ifndef COMPANION_H
#define COMPANION_H

#include "keyword.h"

namespace n_companion {
	class Ccompanion :public n_keyword::Ckeyword
	{
	public:
		Ccompanion();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_companion;

#endif
