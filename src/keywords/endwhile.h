#ifndef ENDWHILE_H
#define ENDWHILE_H

#include "keyword.h"

namespace n_endwhile {
	class Cendwhile :public n_keyword::Ckeyword
	{
	public:
		Cendwhile();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_endwhile;

#endif
