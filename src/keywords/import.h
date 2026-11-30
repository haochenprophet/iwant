#ifndef IMPORT_H
#define IMPORT_H

#include "keyword.h"

namespace n_import {
	class Cimport :public n_keyword::Ckeyword
	{
	public:
		Cimport();
		int my_init(void *p=nullptr);
	};
}

using namespace n_import;

#endif
