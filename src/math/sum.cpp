#include "sum.h"
#include <cstdio>
#include <vector>
int Csum::my_init(void *p)
{
	this->name = "Csum";
	this->alias = "sum";
	return 0;
}

Csum::Csum()
{
	this->my_init();
}

Csum::~Csum()
{

}

size_t Csum::byte(void * data, size_t size) //byte + sum
{
	size_t n,result=0;
	for (n = 0; n < size; n++)
	{
		result += ((unsigned char*)data)[n];
	}
	return result;
}
//ret 0 sucess  <0 -1 :do nothing >0 1 error:
int Csum::byte(char* filename, size_t* result)//output check sum to result
{
	FILE *fp;
	std::vector<unsigned char> buf;
	unsigned char chunk[65536];
	size_t n;
	size_t total = 0;

	if (filename == nullptr || result == nullptr) return -1;
	fp = std::fopen(filename, "rb");
	if (fp == nullptr) return -1;
	while ((n = std::fread(chunk, 1, sizeof(chunk), fp)) > 0)
	{
		total += this->byte(chunk, n);
	}
	if (std::ferror(fp))
	{
		std::fclose(fp);
		return -1;
	}
	std::fclose(fp);
	*result = total;
	return 0;
}

#ifndef SUM_TEST
#define SUM_TEST 0//1
#endif

#if SUM_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
