#ifndef RECEIVER_H
#define RECEIVER_H

#include "keyword.h"

namespace n_receiver {
	class Creceiver :public n_keyword::Ckeyword
	{
	public:
		Creceiver();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_receiver;

#endif
