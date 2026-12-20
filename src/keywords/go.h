#ifndef GO_H
#define GO_H

#include "keyword.h"

namespace n_go {
	class Cgo :public n_keyword::Ckeyword
	{
	public:
		Cgo();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_go;

#endif
