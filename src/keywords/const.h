#ifndef CONST_H
#define CONST_H

#include "keyword.h"

namespace n_const {
	class Cconst :public n_keyword::Ckeyword
	{
	public:
		Cconst();
		int my_init(void *p=nullptr);
		static bool isHex(char *cp);
		static bool isDec(char *cp);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_const;

#endif
