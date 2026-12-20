#ifndef FG_H
#define FG_H

#include "keyword.h"

namespace n_fg {
	class Cfg :public n_keyword::Ckeyword
	{
	public:
		Cfg();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_fg;

#endif
