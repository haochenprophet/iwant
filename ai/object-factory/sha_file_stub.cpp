// ai/object-factory/sha_file_stub.cpp
// Round 038: sha.cpp's file-based overloads reference Cfile. The tested paths
// (sha256/sha224 over a memory buffer) never touch Cfile, so only the four
// link symbols are provided here. Do NOT link this together with src/file/file.cpp.
#include "file/file.h"

namespace n_file {
	Cfile::Cfile()
	{
		this->my_init();
	}
	Cfile::~Cfile()
	{
	}
	int Cfile::f_read(char *f_name)
	{
		(void)f_name;
		return -1;//stub: the file-based digest path is not exercised
	}
}
