#ifndef CHAR_H
#define CHAR_H

#include "keyword.h"

namespace n_char {
	class Cchar :public n_keyword::Ckeyword
	{
	public:
		Cchar();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_char;

#endif
