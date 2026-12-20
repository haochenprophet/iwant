#ifndef LIBRARY_H
#define LIBRARY_H

#include "keyword.h"

namespace n_library {
	class Clibrary :public n_keyword::Ckeyword
	{
	public:
		Clibrary();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_library;

#endif
