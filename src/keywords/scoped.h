#ifndef SCOPED_H
#define SCOPED_H

#include "keyword.h"

namespace n_scoped {
	class Cscoped :public n_keyword::Ckeyword
	{
	public:
		Cscoped();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_scoped;

#endif
