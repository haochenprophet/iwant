#ifndef K__FILE_H
#define K__FILE_H

#include "keyword.h"

namespace n_k__file {
	class CK_file :public n_keyword::Ckeyword
	{
	public:
		CK_file();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__file;

#endif
