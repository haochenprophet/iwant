#ifndef K_ECHO_H
#define K_ECHO_H

#include "keyword.h"

namespace n_k_echo {
	class CKecho :public n_keyword::Ckeyword
	{
	public:
		CKecho();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_echo;

#endif
