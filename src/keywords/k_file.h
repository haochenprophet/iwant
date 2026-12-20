#ifndef K_FILE_H
#define K_FILE_H

#include "keyword.h"

namespace n_k_file {
	class CKfile :public n_keyword::Ckeyword
	{
	public:
		CKfile();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k_file;

#endif
