#ifndef DIRS_H
#define DIRS_H

#include "keyword.h"

namespace n_dirs {
	class Cdirs :public n_keyword::Ckeyword
	{
	public:
		Cdirs();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_dirs;

#endif
