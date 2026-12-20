#ifndef CD_H
#define CD_H

#include "keyword.h"

namespace n_cd {
	class Ccd :public n_keyword::Ckeyword
	{
	public:
		Ccd();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_cd;

#endif
