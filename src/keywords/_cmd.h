#ifndef _CMD_H
#define _CMD_H

#include "keyword.h"

namespace n__cmd {
	class C_cmd :public n_keyword::Ckeyword
	{
	public:
		C_cmd();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__cmd;

#endif
