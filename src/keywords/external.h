#ifndef EXTERNAL_H
#define EXTERNAL_H

#include "keyword.h"

namespace n_external {
	class Cexternal :public n_keyword::Ckeyword
	{
	public:
		Cexternal();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_external;

#endif
