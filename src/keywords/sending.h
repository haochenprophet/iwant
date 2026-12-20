#ifndef SENDING_H
#define SENDING_H

#include "keyword.h"

namespace n_sending {
	class Csending :public n_keyword::Ckeyword
	{
	public:
		Csending();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_sending;

#endif
