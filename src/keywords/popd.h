#ifndef POPD_H
#define POPD_H

#include "keyword.h"

namespace n_popd {
	class Cpopd :public n_keyword::Ckeyword
	{
	public:
		Cpopd();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_popd;

#endif
