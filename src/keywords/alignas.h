#ifndef ALIGNAS_H
#define ALIGNAS_H

#include "keyword.h"

namespace n_alignas {
	class Calignas :public n_keyword::Ckeyword
	{
	public:
		Calignas();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_alignas;

#endif
