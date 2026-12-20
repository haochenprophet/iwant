#ifndef PUSHD_H
#define PUSHD_H

#include "keyword.h"

namespace n_pushd {
	class Cpushd :public n_keyword::Ckeyword
	{
	public:
		Cpushd();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_pushd;

#endif
