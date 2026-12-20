#ifndef K__FILEID_H
#define K__FILEID_H

#include "keyword.h"

namespace n_k__fileID {
	class CK_fileID :public n_keyword::Ckeyword
	{
	public:
		CK_fileID();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__fileID;

#endif
