#ifndef ESAC_H
#define ESAC_H

#include "keyword.h"

namespace n_esac {
	class Cesac :public n_keyword::Ckeyword
	{
	public:
		Cesac();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_esac;

#endif
