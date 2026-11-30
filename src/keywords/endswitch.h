#ifndef ENDSWITCH_H
#define ENDSWITCH_H

#include "keyword.h"

namespace n_endswitch {
	class Cendswitch :public n_keyword::Ckeyword
	{
	public:
		Cendswitch();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_endswitch;

#endif
