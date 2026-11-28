#ifndef FILETEXT_H
#define FILETEXT_H

#include <stdio.h>
#include <stddef.h>
#include <vector>

#include "object/object.h"

namespace n_fileText {

	class CfileText :public Object
	{
	public:
		CfileText();
		~CfileText();
		int my_init(void *p=nullptr);
		int head(char *f_name, size_t lines=10);//first lines
		int tail(char *f_name, size_t lines=10);//last lines
		int wc(char *f_name);//lines words bytes
		int od(char *f_name, size_t offset=0, size_t length=(size_t)-1, size_t width=16);//hex dump
		int grep(char *f_name, char *pattern);//binary safe pattern search
		int cmp(char *f_name_a, char *f_name_b);//first different byte
		static char * find_bytes(char *buffer, size_t size, char *pattern, size_t pattern_size, size_t start=0);
	private:
		int grep_match(FILE *fp, const char *pattern, size_t pattern_size, std::vector<size_t> *hits);
	};

}

using namespace n_fileText;

#endif
