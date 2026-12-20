#ifndef K_COMMAND_H
#define K_COMMAND_H

#include "keyword.h"

namespace n_k_command {
	class CKcommand :public n_keyword::Ckeyword
	{
	public:
		CKcommand();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_command;

#endif
