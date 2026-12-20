#ifndef EXPORTS_H
#define EXPORTS_H

#include "keyword.h"

namespace n_exports {
	class Cexports :public n_keyword::Ckeyword
	{
	public:
		Cexports();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_exports;

#endif
