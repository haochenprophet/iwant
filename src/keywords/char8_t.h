#ifndef CHAR8_T_H
#define CHAR8_T_H

#include "keyword.h"

namespace n_char8_t {
	class Cchar8_t :public n_keyword::Ckeyword
	{
	public:
		Cchar8_t();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_char8_t;

#endif
