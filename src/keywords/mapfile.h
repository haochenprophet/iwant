#ifndef MAPFILE_H
#define MAPFILE_H

#include "keyword.h"

namespace n_mapfile {
	class Cmapfile :public n_keyword::Ckeyword
	{
	public:
		Cmapfile();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_mapfile;

#endif
