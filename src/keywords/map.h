#ifndef MAP_H
#define MAP_H

#include "keyword.h"

namespace n_map {
	class Cmap :public n_keyword::Ckeyword
	{
	public:
		Cmap();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_map;

#endif
