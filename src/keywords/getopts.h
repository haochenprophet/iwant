#ifndef GETOPTS_H
#define GETOPTS_H

#include "keyword.h"

namespace n_getopts {
	class Cgetopts :public n_keyword::Ckeyword
	{
	public:
		Cgetopts();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_getopts;

#endif
