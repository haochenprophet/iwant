#ifndef ELSEIF_H
#define ELSEIF_H

#include "keyword.h"

namespace n_elseif {
	class Celseif :public n_keyword::Ckeyword
	{
	public:
		Celseif();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_elseif;

#endif
