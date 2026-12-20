#ifndef EXTENSION_H
#define EXTENSION_H

#include "keyword.h"

namespace n_extension {
	class Cextension :public n_keyword::Ckeyword
	{
	public:
		Cextension();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_extension;

#endif
