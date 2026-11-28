#ifndef FILEHASH_H
#define FILEHASH_H

#include "object/object.h"

namespace n_fileHash {

	class CfileHash :public Object
	{
	public:
		CfileHash();
		~CfileHash();
		int my_init(void *p=nullptr);
		int sha256(char *f_name);//print SHA-256 hex of file
		int verify(char *f_name, char *expect);//compare SHA-256 hex
		static int sha256_hex(char *f_name, char *out, size_t out_size);
	};

}

using namespace n_fileHash;

#endif
