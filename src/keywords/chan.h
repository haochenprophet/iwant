#ifndef CHAN_H
#define CHAN_H

#include "keyword.h"

namespace n_chan {
	class Cchan :public n_keyword::Ckeyword
	{
	public:
		Cchan();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_chan;

#endif
